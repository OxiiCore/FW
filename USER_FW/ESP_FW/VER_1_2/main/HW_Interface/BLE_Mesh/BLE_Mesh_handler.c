/**
 ******************************************************************************
 * @file    BLE_Mesh_handler.c
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Global.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "MqttHandler.h"
#include "HTG_Utility.h"
#include "BLE_handler.h"
#include "OutputControl.h"
#include "gateway_config.h"
#include "gateway_flash.h"
#include "Wifi_handler.h"
#include "SMT_Protocol.h"
#include "cfg_srv.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "BLE_Mesh_handler"

#ifndef DISABLE_LOG_ALL
#define BLE_MESH_LOG_INFO_ON
#endif

#ifdef BLE_MESH_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define ADR_MOBILE 0x0001
#define SERVER 0
#define CLIENT 1

#define MAX_ROOT_MODEL 2
#define MAX_EXTEND_MODEL 1
#define MAX_ELEMENT 2

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool g_isMqttConnected;
extern bool ble_inited;
extern bool isHardReset;
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint8_t g_macDevice[BD_ADDR_LEN];
extern mqtt_environment_t envir;
extern infoFactoryDefault_t infoFactoryDefault;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool bleMesh_inited = false;
bool bleMesh_wifiWakeUp = false;
bool progress_provisioning = false;
bool s_mobile_join_mesh = false;
bool s_proxy_conect_direct = false;
char enviroment_default[10] = "";
uint8_t device_uuid[16];
uint16_t primary_unicast_address = 0;

ble_mesh_info_active info_active = {
    .checkBleMesh = false,
    .bleMesh_bufHardReset = false,
    .bleMesh_bufConfigWifi = false,
};
ble_mesh_info_provision info_provision = {
    .state_gateway = false,
    .net_idx = ESP_BLE_MESH_KEY_UNUSED,
    .app_idx = ESP_BLE_MESH_KEY_UNUSED,
    .element = {0, 0},
};
info_gateway_node gateway_node = {
    .stateConnectToServer = true,
    .countVoteGateway = 0,
    .numberNodeInRoom = 0,
};
info_gateway_node gateway_node_old = {
    .stateConnectToServer = true,
    .countVoteGateway = 0,
    .numberNodeInRoom = 0,
};
info_normal_node normal_node = {
    .stateConnectToGateway = true,
    .countPingToGateway = 0,
};

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void BLE_Mesh_proc_on_off_set_unack(uint8_t tid, uint8_t state, uint16_t source);
static void BLE_Mesh_proc_level_set(uint8_t tid, int16_t level, uint16_t src_adr);
static void BLE_Mesh_proc_level_set_unack(uint8_t tid, int16_t level, uint16_t src_adr);
static void BLE_Mesh_proc_user_properties_get(uint8_t *data, uint16_t len, struct bt_mesh_msg_ctx ctx);
static void BLE_Mesh_proc_user_set(char *data, uint16_t len, struct bt_mesh_msg_ctx ctx);
static void BLE_Mesh_proc_user_set_unack(uint8_t *data, uint16_t len, struct bt_mesh_msg_ctx ctx);

static void BLE_Mesh_PublishModeMesh();
static void BLE_Mesh_PublishStateGateway();
static void BLE_Mesh_PublishListNodeInitial();
static void BLE_Mesh_PublishMsgLevel(uint8_t tid, int32_t value, uint16_t node);
static void BLE_Mesh_PublishInfoProperty(char* property, char* info, uint16_t node);
static void BLE_Mesh_PublishWifiWakeUp(uint8_t state, uint16_t node);
static void BLE_Mesh_PublishStateProvisioning(char* netKey, char* appKey, bool state);
static void BLE_Mesh_PublishDataCommon(char* data, char* property);

/*******************************************************************************
 * Declare Properties Ble Mesh
 ******************************************************************************/
/*--------------------------- Config server model ----------------------------*/
static esp_ble_mesh_cfg_srv_t config_server = {
    /* 3 transmissions with 20ms interval */ 
    .net_transmit = ESP_BLE_MESH_TRANSMIT(2, 20),    
    .relay = ESP_BLE_MESH_RELAY_ENABLED,
    .relay_retransmit = ESP_BLE_MESH_TRANSMIT(2, 20),
    .beacon = ESP_BLE_MESH_BEACON_ENABLED,
#if defined(CONFIG_BLE_MESH_GATT_PROXY_SERVER)
    .gatt_proxy = ESP_BLE_MESH_GATT_PROXY_ENABLED,
#else
    .gatt_proxy = ESP_BLE_MESH_GATT_PROXY_NOT_SUPPORTED,
#endif
#if defined(CONFIG_BLE_MESH_FRIEND)
    .friend_state = ESP_BLE_MESH_FRIEND_ENABLED,
#else
    .friend_state = ESP_BLE_MESH_FRIEND_NOT_SUPPORTED,
#endif
    .default_ttl = MSG_SEND_TTL,    
};

/*------------------------- Generic level server model ------------------------*/
ESP_BLE_MESH_MODEL_PUB_DEFINE_SMARTHIZ(level_ser_pub, 5, ROLE_NODE);
static esp_ble_mesh_gen_level_srv_t level_server = {
    .rsp_ctrl.get_auto_rsp = ESP_BLE_MESH_SERVER_RSP_BY_APP,
    .rsp_ctrl.set_auto_rsp = ESP_BLE_MESH_SERVER_RSP_BY_APP,
};

/*------------------------- Generic level client model ------------------------*/
ESP_BLE_MESH_MODEL_PUB_DEFINE_SMARTHIZ(level_cli_pub, 5, ROLE_NODE);
static esp_ble_mesh_client_t level_client;

/*-------------------------- Root model & Extend model ------------------------*/
static esp_ble_mesh_model_t root_models[MAX_ROOT_MODEL] = {
    ESP_BLE_MESH_MODEL_CFG_SRV_SMARTHIZ(&config_server),
    ESP_BLE_MESH_MODEL_GEN_LEVEL_SRV_SMARTHIZ(&level_ser_pub, &level_server),
};
static esp_ble_mesh_model_t extend_model_1[MAX_EXTEND_MODEL] = {
    ESP_BLE_MESH_MODEL_GEN_LEVEL_CLI_SMARTHIZ(&level_cli_pub, &level_client),
};

/*---------------------------------- Element ----------------------------------*/
static esp_ble_mesh_elem_t elements[MAX_ELEMENT] = {
    ESP_BLE_MESH_ELEMENT_SMARTHIZ(0, root_models, ESP_BLE_MESH_MODEL_NONE),
    ESP_BLE_MESH_ELEMENT_SMARTHIZ(0, extend_model_1, ESP_BLE_MESH_MODEL_NONE),
};

/*----------------------- Config Composition & Provision ----------------------*/
static esp_ble_mesh_comp_t composition = {
    .cid = CID_SMARTHIZ,
    .element_count = ARRAY_SIZE(elements),
    .elements = elements,
};
/* Disable OOB security for SILabs Android app */
static esp_ble_mesh_prov_t provision = {
    .uuid = device_uuid,
#if 0
    .output_size = 4,
    .output_actions = ESP_BLE_MESH_DISPLAY_NUMBER,
    .input_actions = ESP_BLE_MESH_PUSH,
    .input_size = 4,
#else
    .output_size = 0,
    .output_actions = 0,
#endif
};

/*******************************************************************************
 * Ble Mesh Process Message Send
 ******************************************************************************/
static void BLE_Mesh_srv_send_on_off_set_unack_to_node(uint8_t tid, uint8_t state, uint16_t node)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2)
    {
        log_error("Address Node Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[4] = {0, 0, 0, 0};
    data[0] = state;
    data[1] = tid;

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET_UNACK, sizeof(data), data);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
}

static void BLE_Mesh_srv_send_level_status_to_mobile(uint8_t tid, int16_t level)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if ((!s_proxy_conect_direct) && (!s_mobile_join_mesh))
    {
        log_error("Wait proxy connect...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = ADR_MOBILE;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[5] = {0, 0, 0, 0, 0};
    data[0] = (level) & 0xff;
    data[1] = (level >> 8) & 0xff;
    data[2] = tid;

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS, sizeof(data), data);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
}

static void BLE_Mesh_srv_send_user_property_status_to_mobile(char *data, uint16_t len)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if ((!s_proxy_conect_direct) && (!s_mobile_join_mesh))
    {
        log_error("Wait proxy connect...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = ADR_MOBILE;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_STATUS, len+1, (uint8_t*)data);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
}

static void BLE_Mesh_srv_send_user_properties_status_to_mobile(uint8_t *data, uint16_t len)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if ((!s_proxy_conect_direct) && (!s_mobile_join_mesh))
    {
        log_error("Wait proxy connect...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = ADR_MOBILE;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_STATUS, len, data);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
}

static void BLE_Mesh_srv_send_user_property_status_to_node(char *data, uint16_t len, uint16_t node)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_STATUS, len+1, (uint8_t*)data);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
    }
}

static void BLE_Mesh_srv_send_user_properties_status_to_node(uint8_t *data, uint16_t len, uint16_t node)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_STATUS, len, data);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
    }
}

static void BLE_Mesh_srv_send_user_properties_get_to_node(uint8_t *data, uint16_t len, uint16_t node)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_GET, len, data);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
    }
}

static void BLE_Mesh_cli_send_level_set_to_node(uint8_t tid, int16_t level, uint16_t node)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2)
    {
        log_error("Address Node Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[5] = {0, 0, 0, 0, 0};
    data[0] = (level) & 0xff;
    data[1] = (level >> 8) & 0xff;
    data[2] = tid;

    err = esp_ble_mesh_client_model_send_msg(level_client.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET, sizeof(data), data, MSG_TIMEOUT, false, ROLE_NODE);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
}

static void BLE_Mesh_cli_send_level_set_unack_to_node(uint8_t tid, int16_t level, uint16_t node)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2)
    {
        log_error("Address Node Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[5] = {0, 0, 0, 0, 0};
    data[0] = (level) & 0xff;
    data[1] = (level >> 8) & 0xff;
    data[2] = tid;

    err = esp_ble_mesh_client_model_send_msg(level_client.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET_UNACK, sizeof(data), data, MSG_TIMEOUT, false, ROLE_NODE);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
}

static void BLE_Mesh_cli_send_user_property_set_to_node(char *data, uint16_t len, uint16_t node)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2)
    {
        log_error("Address Node Invalid");
        return;
    }
    else if (data == NULL)
    {
        log_error("Parameter Invalid");
        return;
    }
    else if (len > MAX_LEN_MSG_USER_SMARTHIZ)
    {
        log_error("Length Message Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_client_model_send_msg(level_client.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET, len+1, (uint8_t*)data, MSG_TIMEOUT, false, ROLE_NODE);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
}

static void BLE_Mesh_cli_send_user_property_set_unack_to_node(uint8_t *data, uint16_t len, uint16_t node)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2)
    {
        log_error("Address Node Invalid");
        return;
    }
    else if (data == NULL)
    {
        log_error("Parameter Invalid");
        return;
    }
    else if (len > MAX_LEN_MSG_USER_SMARTHIZ)
    {
        log_error("Length Message Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_client_model_send_msg(level_client.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK, len, data, MSG_TIMEOUT, false, ROLE_NODE);
    if (err != ESP_OK) {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
}

/*******************************************************************************
 * Ble Mesh Send Message Application
 ******************************************************************************/
void BLE_Mesh_nodeSendCmdToNode(uint16_t adr, uint8_t tid, int16_t level)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send command to node: Tid [%d], Level [%d], Node [0x%04x]", tid, level, adr);
        BLE_Mesh_cli_send_level_set_to_node(tid, level, adr);
    }
}

void BLE_Mesh_gatewaySendCmdToNode(uint16_t adr, uint8_t tid, int16_t level)
{
    if (info_active.checkBleMesh && info_provision.state_gateway)
    {
        // log_warning("Gateway send command to node: Tid [%d], Level [%d], Node [0x%04x]", tid, level, adr);
        BLE_Mesh_cli_send_level_set_to_node(tid, level, adr);
    }
}

void BLE_Mesh_nodeSendCmdToGateway(uint8_t tid, int16_t level)
{
    if (info_active.checkBleMesh && !info_provision.state_gateway)
    {
        // log_warning("Node send command to gateway: Tid [%d], Level [%d]", tid, level);
        BLE_Mesh_cli_send_level_set_to_node(tid, level, info_provision.adr_gateway);
    }
}

void BLE_Mesh_nodeSendStringToNode(char *string, uint16_t str_len, uint16_t adr)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send string to node: String \"%s\", Node [0x%04x]", string, adr);
        BLE_Mesh_cli_send_user_property_set_to_node(string, str_len, adr);
    }
}

void BLE_Mesh_gatewaySendStringToNode(char *string, uint16_t str_len, uint16_t adr)
{
    if (info_active.checkBleMesh && info_provision.state_gateway)
    {
        // log_warning("Gateway send string to node: String \"%s\", Node [0x%04x]", string, adr);
        BLE_Mesh_cli_send_user_property_set_to_node(string, str_len, adr);
    }
}

void BLE_Mesh_nodeSendStringToGateway(char *string, uint16_t str_len)
{
    if (info_active.checkBleMesh && !info_provision.state_gateway)
    {
        // log_warning("Node send string to gateway: String \"%s\"", string);
        BLE_Mesh_cli_send_user_property_set_to_node(string, str_len, info_provision.adr_gateway);
    }
}

void BLE_Mesh_nodeSendArrayToNode(uint8_t *array, uint16_t len, uint16_t adr)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send array to node: Node [0x%04x]", adr);
        // esp_log_buffer_hex("Array: ", array, len);
        BLE_Mesh_cli_send_user_property_set_unack_to_node(array, len, adr);
    }
}

void BLE_Mesh_gatewaySendArrayToNode(uint8_t *array, uint16_t len, uint16_t adr)
{
    if (info_active.checkBleMesh && info_provision.state_gateway)
    {
        // log_warning("Gateway send array to node: Node [0x%04x]", adr);
        // esp_log_buffer_hex("Array: ", array, len);
        BLE_Mesh_cli_send_user_property_set_unack_to_node(array, len, adr);
    }
}

void BLE_Mesh_nodeSendArrayToGateway(uint8_t *array, uint16_t len)
{
    if (info_active.checkBleMesh && !info_provision.state_gateway)
    {
        // log_warning("Node send array to gateway: Node [0x%04x]", adr);
        // esp_log_buffer_hex("Array: ", array, len);
        BLE_Mesh_cli_send_user_property_set_unack_to_node(array, len, info_provision.adr_gateway);
    }
}

void BLE_Mesh_nodeSendCmdToMobile(uint8_t tid, int16_t level)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send command to mobile: Tid [%d], Level [%d]", tid, level);
        BLE_Mesh_srv_send_level_status_to_mobile(tid, level);
    }
}

void BLE_Mesh_nodeSendStringToMobile(char *string, uint16_t str_len)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send string to mobile: String \"%s\"", string);
        BLE_Mesh_srv_send_user_property_status_to_mobile(string, str_len);
    }
}

void BLE_Mesh_nodeSendArrayToMobile(uint8_t *array, uint16_t len)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send array to mobile");
        // esp_log_buffer_hex("Array: ", array, len);
        BLE_Mesh_srv_send_user_properties_status_to_mobile(array, len);
    }
}

void BLE_Mesh_nodeRevArrayFromNode(uint8_t *array, uint16_t len, uint16_t adr)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node receive array from node: Node [0x%04x]", adr);
        // esp_log_buffer_hex("Array: ", array, len);
        BLE_Mesh_srv_send_user_properties_get_to_node(array, len, adr);
    }
}

/*******************************************************************************
 * Ble Mesh Message Application
 ******************************************************************************/
void BLE_Mesh_notificationStatusProxy(uint8_t state)
{
    uint8_t repeat = 3;
    uint8_t data[2] = {TID_UP_STATE_PROXY, state};

    for (uint8_t i = 0; i < repeat; i++)
    {
        BLE_Mesh_nodeSendArrayToNode(data, sizeof(data), ALL_TO_PROXY);
    }
}

/*******************************************************************************
 * Ble Mesh Process Configuration 
 ******************************************************************************/
static bool BLE_Mesh_auto_config_app_key(uint16_t net_index, uint16_t app_index)
{
    const uint8_t app_key_default[16] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};

    uint8_t status = app_key_set_auto(net_index, app_index, app_key_default, false);
    if (status == 0) {
        log_warning("app key add success");

        char buf_app[8] = "";
        for (uint8_t i = 0; i < 16; i++)
        {
            sprintf(buf_app, "%02x", app_key_default[i]);
            strncat(info_provision.appKey_string, buf_app, 2);
        }
        log_warning("App_Key: %s", info_provision.appKey_string);
        return true;
    }
    else {
        log_error("app key add fail, reason %d", status);
        return false;
    }

    return false;
}

static bool BLE_Mesh_auto_config_bind_key(uint16_t app_index)
{
    uint8_t status = 0;
    struct bt_mesh_model *model_1 = NULL, *model_2 = NULL;

    model_1 = (struct bt_mesh_model*) &root_models[1];
    model_2 = (struct bt_mesh_model*) &extend_model_1[0];

    status = mod_bind_auto(model_1, app_index);
    if (status == 0) {
        log_warning("bind key level server success");
    }
    else {
        log_error("bind key level server fail, reason %d", status);
        return false;
    }

    status = mod_bind_auto(model_2, app_index);
    if (status == 0) {
        log_warning("bind key level client success");
    }
    else {
        log_error("bind key level client fail, reason %d", status);
        return false;
    }

    info_provision.app_idx = app_index;
    info_provision.element[SERVER] = primary_unicast_address;
    info_provision.element[CLIENT] = primary_unicast_address + 1;
    BLE_Mesh_saveInfoProvision();

    BLE_Mesh_comMode(false);
    return true;
}

static void BLE_Mesh_prov_complete(uint16_t net_idx, uint16_t addr, uint8_t flags, uint32_t iv_index)
{
    log_info("net_idx: 0x%04x, addr: 0x%04x\n", net_idx, addr);
    log_info("flags: 0x%02x, iv_index: 0x%08x\n", flags, iv_index);
    printf("---------- provisioning complete ----------\n");

    primary_unicast_address = addr;
    info_provision.net_idx = net_idx;

    uint16_t app_index_default = 0;
    
    if (BLE_Mesh_auto_config_app_key(info_provision.net_idx, app_index_default) == true) 
    {
        if (BLE_Mesh_auto_config_bind_key(app_index_default) == true) 
        {
            if (BLE_Mesh_checkNodeProvisioned()) 
            {
                printf("Progress Provisioning Ble Mesh Complete\n");
                BLE_Mesh_reportStateProvisioning(info_provision.netKey_string, info_provision.appKey_string, true);
            }
            else 
            {
                log_error("Progress Provisioning Ble Mesh Failure");
                BLE_Mesh_resetProgressProvisioning();
            }
        }
        else 
        {
            log_error("Progress Provisioning Ble Mesh Failure");
            BLE_Mesh_resetProgressProvisioning();
        }
    }
    else 
    {
        log_error("Progress Provisioning Ble Mesh Failure");
        BLE_Mesh_resetProgressProvisioning();
    }

    vTaskDelay(2000/ portTICK_PERIOD_MS);
    ESP_resetChip();
}

/*******************************************************************************
 * Ble Mesh Event
 ******************************************************************************/
static void BLE_Mesh_provisioning_cb(esp_ble_mesh_prov_cb_event_t event, esp_ble_mesh_prov_cb_param_t *param)
{
    switch (event) 
    {
        case ESP_BLE_MESH_PROV_REGISTER_COMP_EVT:
            log_info("ESP_BLE_MESH_PROV_REGISTER_COMP_EVT, err_code %d", param->prov_register_comp.err_code);
            break;
        case ESP_BLE_MESH_NODE_PROV_ENABLE_COMP_EVT:
            log_info("ESP_BLE_MESH_NODE_PROV_ENABLE_COMP_EVT, err_code %d", param->node_prov_enable_comp.err_code);
            break;
        case ESP_BLE_MESH_NODE_PROV_LINK_OPEN_EVT:
            log_info("ESP_BLE_MESH_NODE_PROV_LINK_OPEN_EVT, bearer %s", param->node_prov_link_open.bearer == ESP_BLE_MESH_PROV_ADV ? "PB-ADV" : "PB-GATT");
            break;
        case ESP_BLE_MESH_NODE_PROV_LINK_CLOSE_EVT:
            log_info("ESP_BLE_MESH_NODE_PROV_LINK_CLOSE_EVT, bearer %s", param->node_prov_link_close.bearer == ESP_BLE_MESH_PROV_ADV ? "PB-ADV" : "PB-GATT");
            break;
        case ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT:
            log_warning("ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT");
            if ((info_provision.element[SERVER] == 0) && (info_provision.element[CLIENT] == 0))
            {
                if (UNICAST_ADDRESS_VALID_SMARTHIZ(param->node_prov_complete.addr))
                {
                    printf("Primary Unicast Address Valid: 0x%04X\n", param->node_prov_complete.addr);
                }
                else 
                {
                    log_error("Primary Unicast Address Invalid: 0x%04X", param->node_prov_complete.addr);
                    return;
                }

                char buf_net[8] = "";
                for (uint8_t i = 0; i < 16; i++)
                {
                    sprintf(buf_net, "%02x", param->node_prov_complete.net_key[i]);
                    strncat(info_provision.netKey_string, buf_net, 2);
                }
                log_warning("Net_Key: %s", info_provision.netKey_string);
                BLE_Mesh_prov_complete(param->node_prov_complete.net_idx, param->node_prov_complete.addr, param->node_prov_complete.flags, param->node_prov_complete.iv_index);
            }
            break;
        case ESP_BLE_MESH_NODE_PROV_RESET_EVT:
            log_info("ESP_BLE_MESH_NODE_PROV_RESET_EVT");
            break;
        case ESP_BLE_MESH_NODE_SET_UNPROV_DEV_NAME_COMP_EVT:
            log_info("ESP_BLE_MESH_NODE_SET_UNPROV_DEV_NAME_COMP_EVT, err_code %d", param->node_set_unprov_dev_name_comp.err_code);
            break;
        default:
            log_warning("Other Event ID %d", event);
            break;
    }
}

static void BLE_Mesh_config_server_cb(esp_ble_mesh_cfg_server_cb_event_t event, esp_ble_mesh_cfg_server_cb_param_t *param)
{
    log_warning("Config server, event 0x%02x, opcode 0x%04x, src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d",
                event, param->ctx.recv_op, param->ctx.addr, param->ctx.recv_dst, param->ctx.recv_ttl, param->ctx.recv_rssi);

    if (event == ESP_BLE_MESH_CFG_SERVER_STATE_CHANGE_EVT) 
    {
        switch (param->ctx.recv_op) 
        {
            case ESP_BLE_MESH_MODEL_OP_APP_KEY_ADD:
                log_info("ESP_BLE_MESH_MODEL_OP_APP_KEY_ADD");
                log_info("net_idx 0x%04x, app_idx 0x%04x", param->value.state_change.appkey_add.net_idx,
                                                                param->value.state_change.appkey_add.app_idx);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND:
                log_info("ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND");
                log_info("elem_addr 0x%04x, app_idx 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_app_bind.element_addr,
                                                                                            param->value.state_change.mod_app_bind.app_idx,
                                                                                            param->value.state_change.mod_app_bind.company_id,
                                                                                            param->value.state_change.mod_app_bind.model_id);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_SUB_ADD:
                log_warning("ESP_BLE_MESH_MODEL_OP_MODEL_SUB_ADD");
                log_warning("elem_addr 0x%04x, sub_addr 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_sub_add.element_addr,
                                                                                            param->value.state_change.mod_sub_add.sub_addr,
                                                                                            param->value.state_change.mod_sub_add.company_id,
                                                                                            param->value.state_change.mod_sub_add.model_id);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_SUB_DELETE:
                log_warning("ESP_BLE_MESH_MODEL_OP_MODEL_SUB_DELETE");
                log_warning("elem_addr 0x%04x, sub_addr 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_sub_delete.element_addr,
                                                                                            param->value.state_change.mod_sub_delete.sub_addr,
                                                                                            param->value.state_change.mod_sub_delete.company_id,
                                                                                            param->value.state_change.mod_sub_delete.model_id);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_PUB_SET:
                log_info("ESP_BLE_MESH_MODEL_OP_MODEL_PUB_SET");
                log_info("elem_addr 0x%04x, pub_addr 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_pub_set.element_addr,
                                                                                            param->value.state_change.mod_pub_set.pub_addr,
                                                                                            param->value.state_change.mod_pub_set.company_id,
                                                                                            param->value.state_change.mod_pub_set.model_id);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_APP_UNBIND:
                log_info("ESP_BLE_MESH_MODEL_OP_MODEL_APP_UNBIND");
                log_info("elem_addr 0x%04x, app_idx 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_app_unbind.element_addr,
                                                                                            param->value.state_change.mod_app_unbind.app_idx,
                                                                                            param->value.state_change.mod_app_unbind.company_id,
                                                                                            param->value.state_change.mod_app_unbind.model_id);
                break;
            default:
                log_warning("Other Opcode: 0x%04x", param->ctx.recv_op);
                break;
        }
    }
}

void BLE_Mesh_generic_on_off_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode)
{
    // log_error("On_Off: src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d", data_rx->ctx.addr, data_rx->ctx.recv_dst, data_rx->ctx.recv_ttl, data_rx->ctx.recv_rssi);

    if ((data_rx->ctx.addr == ADR_MOBILE) && (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.recv_dst)))
    {
        log_error("Command Invalid");
        return;
    }
    else if (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.addr))
    {
        log_error("Address Invalid");
        return;
    }
    else if ((data_rx->ctx.addr == info_provision.element[SERVER]) || (data_rx->ctx.addr == info_provision.element[CLIENT]))
    {
        // log_warning("Receive data from my address, return...");
        return;
    }

    if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_GET)
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET)
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET_UNACK)
    {
        uint8_t tid = *(data_buf->data+1);
        uint8_t state = *(data_buf->data);

        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        // log_error("tid: %d, state: %d", tid, state);
        BLE_Mesh_proc_on_off_set_unack(tid, state, data_rx->ctx.addr);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_STATUS) 
    {
        // chưa xử lý
    }
}

void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode)
{
    // log_error("Level: src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d", data_rx->ctx.addr, data_rx->ctx.recv_dst, data_rx->ctx.recv_ttl, data_rx->ctx.recv_rssi);

    if ((data_rx->ctx.addr == ADR_MOBILE) && (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.recv_dst)))
    {
        log_error("Command Invalid");
        return;
    }
    else if (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.addr))
    {
        log_error("Address Invalid");
        return;
    }
    else if ((data_rx->ctx.addr == info_provision.element[SERVER]) || (data_rx->ctx.addr == info_provision.element[CLIENT]))
    {
        // log_warning("Receive data from my address, return...");
        return;
    }

    if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_GET) 
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET)
    {
        uint8_t tid = *(data_buf->data+2);
        uint16_t level = ((uint16_t)*(data_buf->data+1) << 8) | (uint16_t)(*(data_buf->data));

        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        // log_error("tid: %d, level: %d", tid, level);
        BLE_Mesh_proc_level_set(tid, level, data_rx->ctx.addr);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET_UNACK)
    {
        uint8_t tid = *(data_buf->data+2);
        uint16_t level = ((uint16_t)*(data_buf->data+1) << 8) | (uint16_t)(*(data_buf->data));

        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        // log_error("tid: %d, level: %d", tid, level);
        BLE_Mesh_proc_level_set_unack(tid, level, data_rx->ctx.addr);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS) 
    {
        // chưa xử lý
    }
}

void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode)
{
    // log_error("User: src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d", data_rx->ctx.addr, data_rx->ctx.recv_dst, data_rx->ctx.recv_ttl, data_rx->ctx.recv_rssi);

    if ((data_rx->ctx.addr == ADR_MOBILE) && (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.recv_dst)))
    {
        log_error("Command Invalid");
        return;
    }
    else if (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.addr))
    {
        log_error("Address Invalid");
        return;
    }
    else if ((data_rx->ctx.addr == info_provision.element[SERVER]) || (data_rx->ctx.addr == info_provision.element[CLIENT]))
    {
        // log_warning("Receive data from my address, return...");
        return;
    }

    if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_GET) 
    {
        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        BLE_Mesh_proc_user_properties_get(data_buf->data, data_buf->len, data_rx->ctx);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_STATUS) 
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_GET) 
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET)
    {
        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        // log_error("%s: %s", __func__, data_buf->data);
        BLE_Mesh_proc_user_set((char*)data_buf->data, data_buf->len, data_rx->ctx);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK)
    {
        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        BLE_Mesh_proc_user_set_unack(data_buf->data, data_buf->len, data_rx->ctx);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_STATUS) 
    {
        // chưa xử lý
    }
}

/*******************************************************************************
 * Ble Mesh Init & Deinit
 ******************************************************************************/
void BLE_Mesh_bluetoothInit()
{
    esp_err_t ret;
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret) {
        log_error("%s initialize controller failed", __func__);
        return;
    }
    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret) {
        log_error("%s enable controller failed", __func__);
        return;
    }
    ret = esp_bluedroid_init();
    if (ret) {
        log_error("%s init bluetooth failed", __func__);
        return;
    }
    ret = esp_bluedroid_enable();
    if (ret) {
        log_error("%s enable bluetooth failed", __func__);
        return;
    }
    ret = esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_ADV, ESP_PWR_LVL_P9);
    if (ret) {
        log_error("%s tx power set failed", __func__);
        return;
    }
}

void BLE_Mesh_setDeviceUuid(uint8_t *dev_uuid)
{
    if (dev_uuid == NULL) {
        log_error("%s, Invalid device uuid", __func__);
        return;
    }

    /* Copy device address to the device uuid with offset equals to 2 here.
     * The first two bytes is used for matching device uuid by Provisioner.
     * And using device address here is to avoid using the same device uuid
     * by different unprovisioned devices.
     */

    dev_uuid[0] = g_macDevice[4]; dev_uuid[1] = g_macDevice[5];
    memcpy(dev_uuid + 2, esp_bt_dev_get_address(), BD_ADDR_LEN);
    ESP_LOG_BUFFER_HEX("Device_UUID: ", device_uuid, 16);
}

void BLE_Mesh_initModel()
{
    /* khởi tạo app list và sub group cho root model*/
    for (uint8_t cnt_root = 0; cnt_root < MAX_ROOT_MODEL; cnt_root++)
    {
        for (uint8_t cnt_app_1 = 0; cnt_app_1 < MAX_APPKEY_LIST; cnt_app_1++)
        {
            root_models[cnt_root].keys[cnt_app_1] = ESP_BLE_MESH_KEY_UNUSED;
        }
        for (uint8_t cnt_group_1 = 0; cnt_group_1 < MAX_SUB_GROUP; cnt_group_1++)
        {
            root_models[cnt_root].groups[cnt_group_1] = ESP_BLE_MESH_ADDR_UNASSIGNED;
        }
    }
    /* khởi tạo app list và sub group cho extend model*/
    for (uint8_t cnt_extend = 0; cnt_extend < MAX_EXTEND_MODEL; cnt_extend++)
    {
        for (uint8_t cnt_app_2 = 0; cnt_app_2 < MAX_APPKEY_LIST; cnt_app_2++)
        {
            extend_model_1[cnt_extend].keys[cnt_app_2] = ESP_BLE_MESH_KEY_UNUSED;
        }
        for (uint8_t cnt_group_2 = 0; cnt_group_2 < MAX_SUB_GROUP; cnt_group_2++)
        {
            extend_model_1[cnt_extend].groups[cnt_group_2] = ESP_BLE_MESH_ADDR_UNASSIGNED;
        }
    }
}

void BLE_Mesh_init()
{
    if (ble_inited) 
    {
        printf("Ble Inited, Return...\n");
        return;
    }

    esp_err_t err = ESP_OK;
    esp_ble_mesh_register_prov_callback(BLE_Mesh_provisioning_cb);
    esp_ble_mesh_register_config_server_callback(BLE_Mesh_config_server_cb);

    BLE_Mesh_initModel();
    err = esp_ble_mesh_init(&provision, &composition);
    if (err != ESP_OK) {
        log_error("Failed to initialize mesh stack (err %d)", err);
        return;
    }

    char name[35] = "SMT-";
    strcat(name, g_product_Id);
    strcat(name, "-M2");
    printf("BLE Mesh Node Name: %s\n", name);
    esp_ble_mesh_set_unprovisioned_device_name(name);

    bleMesh_inited = true;
}

void BLE_Mesh_start()
{
    if(!bleMesh_inited)
    {
        BLE_Mesh_init();
    }

    esp_err_t err = ESP_OK;
    err = esp_ble_mesh_node_prov_enable((esp_ble_mesh_prov_bearer_t)(ESP_BLE_MESH_PROV_ADV | ESP_BLE_MESH_PROV_GATT));
    if (err != ESP_OK) {
        log_error("Failed to enable mesh node (err %d)", err);
        return;
    }
    printf("BLE Mesh Node initialized\n");
}

void BLE_Mesh_startControlMode()
{
    BLE_Mesh_bluetoothInit();
    BLE_Mesh_setDeviceUuid(device_uuid);
    BLE_Mesh_init();
    BLE_Mesh_start();
}

void BLE_Mesh_releaseBleMesh()
{
    if (bleMesh_inited) 
    {
        esp_bluedroid_disable();
        esp_bluedroid_deinit();
    }
    esp_bt_controller_disable();
    esp_bt_controller_deinit();
    esp_bt_mem_release(ESP_BT_MODE_BTDM);
    bleMesh_inited = false;
    printf("release ble mesh done\n");
}

/*******************************************************************************
 * Ble Mesh MQTT
 ******************************************************************************/
static void BLE_Mesh_PublishModeMesh()
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"mode_mesh\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                            strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                            info_active.checkBleMesh);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_MODE,pubTopicName);
    MQTT_PublishToDeviceTopic(pubTopicName,pData);
}

static void BLE_Mesh_PublishStateGateway()
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};

    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"adr_gateway\":%d,\"state_gateway\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                                    strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                                                    info_provision.state_gateway == true ? info_provision.element[SERVER] : info_provision.adr_gateway, 
                                                                                                                    info_provision.state_gateway);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_GATEWAY,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

static void BLE_Mesh_PublishListNodeInitial()
{
    char buf[150] = ""; 
    if (info_provision.state_gateway)
    {
        sprintf(buf,"{\"net_key\":\"%s\",\"app_key\":\"%s\",\"total\":1,\"info\":[{\"adr\":[%d]}]}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                        strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none",
                                                                                                        info_provision.element[SERVER]);
    }
    else
    {
        sprintf(buf,"{\"net_key\":\"%s\",\"app_key\":\"%s\",\"total\":0,\"info\":[{\"adr\":[]}]}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                        strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none");
    }
    BLE_Mesh_PublishDataCommon(buf, BLE_MESH_LIST_NODE);
}

static void BLE_Mesh_PublishMsgLevel(uint8_t tid, int32_t value, uint16_t node)
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"tid\":%d,\"val\":%d,\"node\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                            strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                                            tid, value, node);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_CONTROL,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

static void BLE_Mesh_PublishInfoProperty(char* property, char* info, uint16_t node)
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"property\":\"%s\",\"info\":%s,\"node\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                                        strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                                                        property, info, node);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_INFO,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

static void BLE_Mesh_PublishWifiWakeUp(uint8_t state, uint16_t node)
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"wifi_wakeUp\":%d,\"node\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                        strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none",
                                                                                                        state, node);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_WIFI_WAKEUP,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

static void BLE_Mesh_PublishStateProvisioning(char* netKey, char* appKey, bool state)
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"provisioning\":%d}}", strlen(netKey) == 32 ? netKey : "none", 
                                                                                                strlen(appKey) == 32 ? appKey : "none", 
                                                                                                state);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_PROVISIONING,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

static void BLE_Mesh_PublishDataCommon(char* data, char* property)
{
	char* pData = (char*)malloc(strlen(data) + 20);
    char pubTopicName[100] = {0};
	sprintf(pData, "{\"d\":%s}",data);

    pubTopicFromProductId(g_product_Id,"UP","1",property,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData); 
    free(pData);
}

/*******************************************************************************
 * Ble Mesh Application Functions
 ******************************************************************************/
void BLE_Mesh_reportComMode()
{
    BLE_Mesh_PublishModeMesh();
    BLE_Mesh_PublishStateGateway();
    BLE_Mesh_PublishListNodeInitial();
}

void BLE_Mesh_reportStateWakeUp(uint8_t state, uint16_t node)
{
    BLE_Mesh_PublishWifiWakeUp(state, node);
}

void BLE_Mesh_reportStateProvisioning(char* netKey, char* appKey, bool state)
{
    BLE_Mesh_PublishStateProvisioning(netKey, appKey, state);
}

bool BLE_Mesh_wifiWakeUp()
{
    if (getWifiState() == Wifi_State_None) 
    {
        bleMesh_wifiWakeUp = true;
        Wifi_start();
        return true;
    }
    else
    {
        log_warning("Wifi is running -> Don't wake up");
        BLE_Mesh_reportStateWakeUp(1, info_provision.element[SERVER]);
        return false;
    }
}

bool BLE_Mesh_checkNodeProvisioned()
{
    if ((info_provision.element[SERVER] != 0) && (info_provision.element[CLIENT] != 0)      \
        && (strlen(info_provision.netKey_string) == 32)                                     \
        && (strlen(info_provision.appKey_string) == 32)) return true;
    else return false;
}

bool BLE_Mesh_checkConditionStopWifi()
{
    if (strcmp(enviroment_default, "none") == 0) 
    {
        log_warning("Enviroment default is running -> Don't stop wifi");
        return false;
    }
    else if ((info_provision.element[SERVER] == 0) && (info_provision.element[CLIENT] == 0)) 
    {
        log_warning("Node yet bind key -> Don't stop wifi");
        return false;
    }
    else 
    {
        log_warning("Node is normal node -> Stop wifi");
        BLE_Mesh_reportStateWakeUp(0, info_provision.element[SERVER]);
        MQTT_Stop();
        Wifi_stop();
        log_warning("Change Mode -> Only Ble Mesh");
        return true;
    }
}

/*******************************************************************************
 * Ble Mesh Process Messagge On Off Smarthiz
 ******************************************************************************/
void BLE_Mesh_proc_on_off_set_unack(uint8_t tid, uint8_t state, uint16_t source)
{
    if (info_active.checkBleMesh)
    {
        // không xử lý
    }
}

/*******************************************************************************
 * Ble Mesh Process Messagge Level Smarthiz
 ******************************************************************************/
static void BLE_Mesh_proc_level_set(uint8_t tid, int16_t level, uint16_t src_adr)
{
    if (info_active.checkBleMesh)
    {
        // chưa xử lý 
    }
}

static void BLE_Mesh_proc_level_set_unack(uint8_t tid, int16_t level, uint16_t src_adr)
{
    if (info_active.checkBleMesh)
    {
        // chưa xử lý 
    }
}

/*******************************************************************************
 * Ble Mesh Process Messagge User Smarthiz
 ******************************************************************************/
static void BLE_Mesh_proc_user_properties_get(uint8_t *data, uint16_t len, struct bt_mesh_msg_ctx ctx)
{
    if (info_active.checkBleMesh)
    {
        uint8_t tid = oxii_read_uint8_t(data, 0);
        uint16_t src_adr = ctx.addr;
            
        // esp_log_buffer_hex("Value: ", data, len);
        switch (tid)
        {
            case TID_CP_CHECK_ALIVE:
                if (len == 2) 
                {
                    if (info_provision.adr_gateway != src_adr) {
                        printf("Find new gateway: 0x%04x\n", src_adr);
                        info_provision.adr_gateway = src_adr;
                        BLE_Mesh_saveInfoProvision();
                    }
                    normal_node.stateConnectToGateway = true;
                    normal_node.countPingToGateway = 0;

                    uint8_t data_temp[2] = {TID_UP_CHECK_ALIVE, info_provision.state_gateway};
                    BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr);
                }
                break;
            case TID_CP_VOTE_GATEWAY:
                if (len == 2)
                {
                    uint8_t data_temp[2] = {TID_UP_VOTE_GATEWAY, 0};
                    BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr);
                }
                break;
            default:
                break;
        }
    }
}

void BLE_Mesh_proc_user_set(char *data, uint16_t len, struct bt_mesh_msg_ctx ctx)
{
    if (info_active.checkBleMesh)
    {
        cJSON *bleMeshData = cJSON_Parse(data);
        if (bleMeshData == NULL)
        {
            log_error("CJSON_Parse unsuccess!");
            return;
        }

        if (cJSON_HasObjectItem(bleMeshData,"d"))
		{
            cJSON* meshDataDetail = cJSON_GetObjectItem(bleMeshData,"d");
            if (cJSON_HasObjectItem(meshDataDetail,"t") && cJSON_HasObjectItem(meshDataDetail,"u") && cJSON_HasObjectItem(meshDataDetail,"v")) {
                uint8_t tid = cJSON_GetObjectItem(meshDataDetail,"t")->valueint;
                uint16_t unicast = cJSON_GetObjectItem(meshDataDetail,"u")->valueint;
                uint16_t src_adr = ctx.addr;

                // chưa xử lý
            }
		}
        else {
            log_error("Syntax Invalid");
        }
        
        cJSON_Delete(bleMeshData);
    }
}

void BLE_Mesh_proc_user_set_unack(uint8_t *data, uint16_t len, struct bt_mesh_msg_ctx ctx)
{
    if (info_active.checkBleMesh)
    {
        char data_publish[100] = "";
        uint8_t tid = oxii_read_uint8_t(data, 0);
        uint16_t src_adr = ctx.addr;
            
        // esp_log_buffer_hex("Value: ", data, len);
        switch (tid)
        {
            case TID_UP_CHECK_ALIVE:
                if (len == 2) 
                {
                    if (info_provision.state_gateway) {
                        if (gateway_node.numberNodeInRoom < MAX_NODE_IN_ONE_MESH_LOCAL) {
                            printf("Find node check: 0x%04x\n", src_adr-1);
                            gateway_node.addressNode[gateway_node.numberNodeInRoom] = src_adr-1;
                            gateway_node.stateNode[gateway_node.numberNodeInRoom] = oxii_read_uint8_t(data, 1);
                            gateway_node.numberNodeInRoom++;
                        }
                    }
                }
                break;
            case TID_UP_VOTE_GATEWAY:
                if (len == 2) 
                {
                    if (info_provision.state_gateway) 
                    {
                        printf("Find node vote: 0x%04x\n", src_adr-1);
                        if (gateway_node.numberNodeInRoom < MAX_NODE_IN_ONE_MESH_LOCAL) {
                            gateway_node.addressNode[gateway_node.numberNodeInRoom] = src_adr-1;
                            gateway_node.numberNodeInRoom++;
                        }
                    }
                }
                break;
            case TID_CP_SET_GATEWAY:
                if (len == 2) 
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    if (value_rev == 0) {
                        info_provision.state_gateway = false;
                        log_warning("Set node -> normal node success");
                    }
                    else if (value_rev == 1) {
                        info_provision.state_gateway = true;
                        log_warning("Set node -> gateway node success");
                    }
                    BLE_Mesh_saveInfoProvision();
                    ESP_resetChip();
                }
                break;
            case TID_CP_WIFI_WAKE_UP:
                if (len == 2) 
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    if (value_rev == 1) BLE_Mesh_wifiWakeUp();
                }
                break;
            case TID_UP_STATE_PROXY:
                if (len == 2) 
                {
                    s_mobile_join_mesh = oxii_read_uint8_t(data, 1);
                    log_warning("s_mobile_join_mesh: %d", s_mobile_join_mesh);
                }
                break;
            default:
                break;
        }
    }
}

/***********************************************/