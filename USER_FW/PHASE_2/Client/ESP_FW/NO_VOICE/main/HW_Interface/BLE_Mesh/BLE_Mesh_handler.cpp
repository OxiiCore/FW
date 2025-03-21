/**
 ******************************************************************************
 * @file    BLE_Mesh_handler.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "UartVoice.h"
#include "WatchDog.h"
#include "MqttHandler.h"
#include "HTG_Utility.h"
#include "BLE_handler.h"
#include "wifi_repeater.h"
#include "OutputControl.h"
#include "gateway_config.h"
#include "Wifi_handler.h"
#include "SMT_Protocol.h"
#include "remoteControl.h"
#include "irDecode.h"
#include "Global.h"
#include "cfg_srv.h"
#include "scenario.h"
#include "driver/gpio.h"


#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"

#include "gateway_config.h"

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

#define SERVER 0
#define CLIENT 1

#define MAX_ROOT_MODEL 2
#define MAX_EXTEND_MODEL 1
#define MAX_ELEMENT 2

#define MESH_VENDOR 0
#define MESH_POWER 1
#define MESH_MODE 2
#define MESH_TEMP 3
#define MESH_FANSPEED 4
#define MESH_SWING_H 5
#define MESH_SWING_V 6
#define MESH_RESERVES 7

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool g_isMqttConnected;
extern bool ble_inited;
extern bool isHardReset;
extern bool begin_active_device, end_active_device;
extern bool checkStateIrSendCmd;
extern bool needCheckReportToMobile;
// extern bool s_resetScenario[MAX_SETTING_EW];
extern bool state_alive[MAX_SETTING_EW];
extern bool s_setScenario[MAX_SETTING_EW];
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint8_t g_macDevice[BD_ADDR_LEN];
extern mqtt_environment_t envir;
extern dataInfoWifiRepeater_t infoWifiRepeater;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool bleMesh_inited = false;
bool bleMesh_wifiWakeUp = false;
char enviroment_default[10] = "";
uint8_t device_uuid[16];
uint16_t primary_uniAdr = 0;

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
void BLE_Mesh_processMsgLevel(uint8_t tid, int16_t level, uint16_t src_adr);
void BLE_Mesh_processMsgUserSmarthiz(char *data, uint16_t len, bt_mesh_msg_ctx ctx);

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
ESP_BLE_MESH_MODEL_PUB_DEFINE_SMARTHIZ(level_ser_pub, 2 + 2, ROLE_NODE);
static esp_ble_mesh_server_rsp_ctrl_t rsp_ctrl_t = {
    .get_auto_rsp = ESP_BLE_MESH_SERVER_RSP_BY_APP,
    .set_auto_rsp = ESP_BLE_MESH_SERVER_RSP_BY_APP,
};
static esp_ble_mesh_gen_level_srv_t level_server = {
    .rsp_ctrl = rsp_ctrl_t,
};

/*------------------------- Generic level client model ------------------------*/
ESP_BLE_MESH_MODEL_PUB_DEFINE_SMARTHIZ(level_cli_pub, 2 + 2, ROLE_NODE);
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
 * Ble Mesh Process Properties
 ******************************************************************************/
void BLE_Mesh_srv_send_msg_status_lvl_to_mobile(uint8_t tid, int16_t level)
{
    if (!bleMesh_inited)
    {
        printf("Wait Ble Mesh Init...\n");
        return;
    }
    else if (!s_proxy_connect)
    {
        printf("Wait proxy connect...\n");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = 0x0001;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[5] = {0, 0, 0, 0, 0};
    data[0] = (level) & 0xff;
    data[1] = (level >> 8) & 0xff;
    data[2] = tid;
    log_error("Server send msg status level to mobile pass, err_name:%d\n",level);

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS, sizeof(data), data);
    if (err != ESP_OK) 
    {
        log_error("Server send msg status level to mobile Failed, err_name:%s", esp_err_to_name(err));
        return;
    }
}

void BLE_Mesh_srv_send_msg_status_lvl_to_mobile_EW(uint8_t tid, int16_t level)
{
    // if (!bleMesh_inited)
    // {
    //     printf("Wait Ble Mesh Init...\n");
    //     return;
    // }
    // else if (!s_proxy_connect)
    // {
    //     printf("Wait proxy connect...\n");
    //     return;
    // }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = 0x0001;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[5] = {0, 0, 0, 0, 0};
    data[0] = (level) & 0xff;
    data[1] = (level >> 8) & 0xff;
    data[2] = tid;
    // log_error("Server send msg status level to mobile pass, err_name:%d\n",level);

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS, sizeof(data), data);
    if (err != ESP_OK) 
    {
        log_error("Server send msg status level to mobile Failed, err_name:%s", esp_err_to_name(err));
        return;
    }
}

void BLE_Mesh_srv_send_msg_status_user_to_mobile(uint8_t *data, uint16_t len)
{
    if (!bleMesh_inited)
    {
        printf("Wait Ble Mesh Init...\n");
        return;
    }
    else if (!s_proxy_connect)
    {
        printf("Wait proxy connect...\n");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = 0x0001;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_STATUS, len, data);
    if (err != ESP_OK) 
    {
        log_error("Server send msg status user to mobile Failed, err_name:%s", esp_err_to_name(err));
        return;
    }
}

void BLE_Mesh_cli_send_msg_set_level_to_node(uint8_t tid, int16_t level, uint16_t node)
{
    if (!bleMesh_inited)
    {
        printf("Wait Ble Mesh Init...\n");
        return;
    }
    else if (node < 2)
    {
        printf("Address Node Invalid\n");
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
    if (err != ESP_OK) 
    {
        log_error("Client send msg set level to node Failed, err_name:%s", esp_err_to_name(err));
        return;
    }
}

void BLE_Mesh_cli_send_msg_user_data_to_node(uint8_t *data, uint16_t len, uint16_t node)
{
    if (!bleMesh_inited)
    {
        printf("Wait Ble Mesh Init...\n");
        return;
    }
    else if (node < 2)
    {
        printf("Address Node Invalid\n");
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
    if (err != ESP_OK) 
    {
        log_error("Client send msg user data to node Failed, err_name:%s", esp_err_to_name(err));
        return;
    }
}

void BLE_Mesh_prov_complete(uint16_t net_idx, uint16_t addr, uint8_t flags, uint32_t iv_index)
{
    log_info("net_idx: 0x%04x, addr: 0x%04x", net_idx, addr);
    log_info("flags: 0x%02x, iv_index: 0x%08x", flags, iv_index);
    log_info("---------- provisioning complete ----------");
    info_provision.net_idx = net_idx;
    primary_uniAdr = addr;

    Scenario_initialize();
}

bool BLE_Mesh_auto_config_bind_key(uint16_t app_index)
{
    uint8_t status = 0;
    struct bt_mesh_model *model_1 = NULL, *model_2 = NULL;

    model_1 = (bt_mesh_model*) &root_models[1];
    model_2 = (bt_mesh_model*) &extend_model_1[0];

    status = mod_bind(model_1, app_index);
    if (status == 0) {
        log_info("bind key level server success");
    }
    else {
        log_error("bind key level server fail, reason %d", status);
        return false;
    }

    status = mod_bind(model_2, app_index);
    if (status == 0) {
        log_info("bind key level client success");
    }
    else {
        log_error("bind key level client fail, reason %d", status);
        return false;
    }

    info_provision.app_idx = app_index;
    info_provision.element[SERVER] = primary_uniAdr;
    info_provision.element[CLIENT] = primary_uniAdr + 1;
    BLE_Mesh_saveInfoProvision();

    BLE_Mesh_comMode(true);
    return true;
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
            log_info("ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT");
            BLE_Mesh_prov_complete(param->node_prov_complete.net_idx, param->node_prov_complete.addr, param->node_prov_complete.flags, param->node_prov_complete.iv_index);
            if ((info_provision.element[SERVER] == 0) && (info_provision.element[CLIENT] == 0))
            {
                char buf_net[8] = "";
                for (uint8_t i = 0; i < 16; i++)
                {
                    sprintf(buf_net, "%02x", param->node_prov_complete.net_key[i]);
                    strncat(info_provision.netKey_string, buf_net, 2);
                }
                log_warning("Net_Key: %s", info_provision.netKey_string);
            }
            break;
        case ESP_BLE_MESH_NODE_PROV_RESET_EVT:
            log_info("ESP_BLE_MESH_NODE_PROV_RESET_EVT");
            // BLE_Mesh_deleteInfoProvision();
            // printf("Reset Node Success\n");
            // BLE_Mesh_PublishStateProvisioning("", "", false);
            // vTaskDelay(1000/ portTICK_PERIOD_MS);
            // ESP_resetChip();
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
                if ((info_provision.element[SERVER] == 0) && (info_provision.element[CLIENT] == 0))
                {
                    char buf_app[8] = "";
                    for (uint8_t i = 0; i < 16; i++)
                    {
                        sprintf(buf_app, "%02x", param->value.state_change.appkey_add.app_key[i]);
                        strncat(info_provision.appKey_string, buf_app, 2);
                    }
                    log_warning("App_Key: %s", info_provision.appKey_string);
                }
                if (BLE_Mesh_auto_config_bind_key(param->value.state_change.appkey_add.app_idx) == true) 
                {
                    if (BLE_Mesh_checkNodeProvisioned()) {
                        printf("Progress Provisioning Ble Mesh Complete\n");
                        BLE_Mesh_PublishStateProvisioning(info_provision.netKey_string, info_provision.appKey_string, true);
                    }
                    else {
                        printf("Progress Provisioning Ble Mesh Failure\n");
                        BLE_Mesh_PublishStateProvisioning("", "", false);
                    }
                }
                else 
                {
                    printf("Progress Provisioning Ble Mesh Failure\n");
                    BLE_Mesh_PublishStateProvisioning("", "", false);
                }
                vTaskDelay(1000/ portTICK_PERIOD_MS);
                ESP_resetChip();
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND:
                log_info("ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND");
                log_info("elem_addr 0x%04x, app_idx 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_app_bind.element_addr,
                                                                                            param->value.state_change.mod_app_bind.app_idx,
                                                                                            param->value.state_change.mod_app_bind.company_id,
                                                                                            param->value.state_change.mod_app_bind.model_id);
                // if (param->value.state_change.mod_app_bind.element_addr == primary_uniAdr) {
                // info_provision.element[SERVER] = param->value.state_change.mod_app_bind.element_addr;
                // info_provision.app_idx= param->value.state_change.mod_app_bind.app_idx;
                // BLE_Mesh_saveInfoProvision();
                // }
                // else {
                // info_provision.element[CLIENT] = param->value.state_change.mod_app_bind.element_addr;
                // info_provision.app_idx= param->value.state_change.mod_app_bind.app_idx;
                // BLE_Mesh_saveInfoProvision();
                // }
                // if (BLE_Mesh_checkNodeProvisioned()) {
                // log_info("Bind key app complete");
                // info_provision.state_gateway = true;
                // BLE_Mesh_saveInfoProvision();
                // log_warning("Node: 0x%04x -> Set Gateway", info_provision.element[SERVER]);
                // printf("Progress Provisioning Ble Mesh Complete\n");
                // BLE_Mesh_PublishStateProvisioning(info_provision.netKey_string, info_provision.appKey_string, true);
                // vTaskDelay(1000/ portTICK_PERIOD_MS);
                // ESP_resetChip();
                // }
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_SUB_ADD:
                log_info("ESP_BLE_MESH_MODEL_OP_MODEL_SUB_ADD");
                log_info("elem_addr 0x%04x, sub_addr 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_sub_add.element_addr,
                                                                                            param->value.state_change.mod_sub_add.sub_addr,
                                                                                            param->value.state_change.mod_sub_add.company_id,
                                                                                            param->value.state_change.mod_sub_add.model_id);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_SUB_DELETE:
                log_info("ESP_BLE_MESH_MODEL_OP_MODEL_SUB_DELETE");
                log_info("elem_addr 0x%04x, sub_addr 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_sub_delete.element_addr,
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
                // if (param->value.state_change.mod_app_unbind.element_addr == primary_uniAdr) {
                //     info_provision.element[SERVER] = param->value.state_change.mod_app_unbind.element_addr;
                //     info_provision.app_idx= param->value.state_change.mod_app_unbind.app_idx;
                //     BLE_Mesh_saveInfoProvision();
                // }
                // else {
                //     info_provision.element[CLIENT] = param->value.state_change.mod_app_unbind.element_addr;
                //     info_provision.app_idx = param->value.state_change.mod_app_unbind.app_idx;
                //     BLE_Mesh_saveInfoProvision();
                // }
                break;
            default:
                log_warning("Other Opcode: 0x%04x", param->ctx.recv_op);
                break;
        }
    }
}

// static void BLE_Mesh_generic_server_cb(esp_ble_mesh_generic_server_cb_event_t event, esp_ble_mesh_generic_server_cb_param_t *param)
// {
//     if (param->ctx.addr == info_provision.element[CLIENT])
//     {
//         // log_warning("Receive generic level from  my address client, return...");
//         return;
//     }
    
//     log_warning("Generic server, event 0x%02x, opcode 0x%04x, src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d",
//                     event, param->ctx.recv_op, param->ctx.addr, param->ctx.recv_dst, param->ctx.recv_ttl ,param->ctx.recv_rssi);

//     switch (event) 
//     {
//         case ESP_BLE_MESH_GENERIC_SERVER_STATE_CHANGE_EVT:
//             log_info("ESP_BLE_MESH_GENERIC_SERVER_STATE_CHANGE_EVT");
//             if ((param->ctx.recv_op == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET) || (param->ctx.recv_op == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET_UNACK)) 
//             {
//                 log_info("level %d", param->value.state_change.level_set.level);
//             }
//             break;
//         case ESP_BLE_MESH_GENERIC_SERVER_RECV_GET_MSG_EVT:
//             log_info("ESP_BLE_MESH_GENERIC_SERVER_RECV_GET_MSG_EVT");
//             if (param->ctx.recv_op == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_GET) 
//             {
//                 log_info("ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_GET");
//                 // esp_ble_mesh_gen_level_srv_t *srv;
//                 // srv = param->model->user_data;
//                 // log_info("level %d", srv->state.last_level);
//             }
//             break;
//         case ESP_BLE_MESH_GENERIC_SERVER_RECV_SET_MSG_EVT:
//             log_info("ESP_BLE_MESH_GENERIC_SERVER_RECV_SET_MSG_EVT");
//             if ((param->ctx.recv_op == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET) || (param->ctx.recv_op == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET_UNACK)) 
//             {
//                 log_info("level %d, tid %d", param->value.set.level.level, param->value.set.level.tid);
//                 BLE_Mesh_processMsgLevel(param->value.set.level.tid, param->value.set.level.level, param->ctx.addr);
//                 if (param->value.set.level.op_en) 
//                 {
//                     log_info("trans_time %d, delay %d", param->value.set.level.trans_time, param->value.set.level.delay);
//                 }
//             }
//             break;
//         default:
//             log_error("Unknown Generic Server Event 0x%02x", event);
//             break;
//     }
// }

// static void BLE_Mesh_generic_client_cb(esp_ble_mesh_generic_client_cb_event_t event, esp_ble_mesh_generic_client_cb_param_t *param)
// {
//     log_warning("Generic client, event %u, error code %d, opcode is 0x%04x", event, param->error_code, param->params->opcode);

//     switch (event) 
//     {
//         case ESP_BLE_MESH_GENERIC_CLIENT_GET_STATE_EVT:
//             log_info("ESP_BLE_MESH_GENERIC_CLIENT_GET_STATE_EVT");
//             if (param->params->opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_GET) 
//             {
//                 log_info("ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_GET, level %d", param->status_cb.level_status.present_level);
//             }
//             break;
//         case ESP_BLE_MESH_GENERIC_CLIENT_SET_STATE_EVT:
//             log_info("ESP_BLE_MESH_GENERIC_CLIENT_SET_STATE_EVT");
//             if (param->params->opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET) 
//             {
//                 log_info("ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET, level %d", param->status_cb.level_status.present_level);
//             }
//             break;
//         case ESP_BLE_MESH_GENERIC_CLIENT_PUBLISH_EVT:
//             log_info("ESP_BLE_MESH_GENERIC_CLIENT_PUBLISH_EVT");
//             break;
//         case ESP_BLE_MESH_GENERIC_CLIENT_TIMEOUT_EVT:
//             log_info("ESP_BLE_MESH_GENERIC_CLIENT_TIMEOUT_EVT");
//             break;
//         default:
//             log_error("Unknown Generic Client Event 0x%02x", event);
//             break;
//     }
// }

void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf)
{
    if (data_rx->ctx.addr == info_provision.element[CLIENT])
    {
        // log_warning("Receive user data from my address client, return...");
        return;
    }

    log_warning("User: src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d", data_rx->ctx.addr, data_rx->ctx.recv_dst, data_rx->ctx.recv_ttl, data_rx->ctx.recv_rssi);
    log_info("data: %s, len: %d", data_buf->data, data_buf->len);

    BLE_Mesh_processMsgUserSmarthiz((char*)data_buf->data, data_buf->len, data_rx->ctx);
}

void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf)
{
    if (data_rx->ctx.addr == info_provision.element[CLIENT])
    {
        // log_warning("Receive generic server smarthiz from my address client, return...");
        return;
    }
    
    log_warning("Level: src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d", data_rx->ctx.addr, data_rx->ctx.recv_dst, data_rx->ctx.recv_ttl, data_rx->ctx.recv_rssi);
    // log_info("data: %s, len: %d", bt_hex(data_buf->data, data_buf->len), data_buf->len);

    uint8_t tid = *(data_buf->data+2);
    uint16_t level = ((uint16_t)*(data_buf->data+1) << 8) | (uint16_t)(*(data_buf->data));

    log_info("tid: %d, level: %d", tid, level);
    BLE_Mesh_processMsgLevel(tid, level, data_rx->ctx.addr);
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
char SMT_MCTEW0202_M2[50] = "";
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
    // esp_ble_mesh_register_generic_server_callback(BLE_Mesh_generic_server_cb);
    // esp_ble_mesh_register_generic_client_callback(BLE_Mesh_generic_client_cb);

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
void BLE_Mesh_PublishStateGateway()
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};

    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"adr_gateway\":%d,\"state_gateway\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                                    strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                                                    info_provision.state_gateway == true ? info_provision.element[SERVER] : info_provision.adr_gateway, 
                                                                                                                    info_active.checkBleMesh == true ? info_provision.state_gateway : false);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_GATEWAY,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void BLE_Mesh_PublishMsgLevel(uint8_t tid, int32_t value, uint16_t node)
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"tid\":%d,\"val\":%d,\"node\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                            strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                                            tid, value, node);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_CONTROL,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void BLE_Mesh_PublishInfoProperty(char* property, char* info, uint16_t node)
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"property\":\"%s\",\"info\":%s,\"node\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                                        strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                                                        property, info, node);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_INFO,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void BLE_Mesh_PublishWifiWakeUp(uint8_t state, uint16_t node)
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"wifi_wakeUp\":%d,\"node\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                        strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none",
                                                                                                        state, node);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_WIFI_WAKEUP,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void BLE_Mesh_PublishStateProvisioning(char* netKey, char* appKey, bool state)
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"provisioning\":%d}}", strlen(netKey) == 32 ? netKey : "none", 
                                                                                                strlen(appKey) == 32 ? appKey : "none", 
                                                                                                state);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_PROVISIONING,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void BLE_Mesh_PublishDataCommon(char* data, char* property)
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
    char pData[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"mode_mesh\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                            strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                            info_active.checkBleMesh);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)BLE_MESH_MODE,pubTopicName);
    MQTT_PublishToDeviceTopic(pubTopicName,pData);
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
        BLE_Mesh_PublishWifiWakeUp(1, info_provision.element[SERVER]);
        return false;
    }
}

bool BLE_Mesh_checkNodeProvisioned()
{
    if ((info_provision.element[SERVER] != 0) && (info_provision.element[CLIENT] != 0)) return true;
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
        BLE_Mesh_PublishWifiWakeUp(0, info_provision.element[SERVER]);
        MQTT_Stop();
        Wifi_stop();
        log_warning("Change Mode -> Only Ble Mesh");
        return true;
    }
}

void BLE_Mesh_gatewayCheckNodeAlive()
{
    if (info_active.checkBleMesh && info_provision.state_gateway && BLE_Mesh_checkNodeProvisioned())
    {
        // log_warning("Check node alive...");
        BLE_Mesh_cli_send_msg_set_level_to_node(TID_CP_CHECK_ALIVE, 1, ALL_TO_NODE);
    }
}

bool BLE_Mesh_checkListNodeGateway()
{
    bool result = false;

    for (uint8_t i = 0; i < gateway_node.numberNodeInRoom; i++)
    {
        if ((gateway_node.stateNode[i] & BIT1) == BIT1) 
        {
            BLE_Mesh_cli_send_msg_set_level_to_node(TID_CP_VOTE_GATEWAY, 1, gateway_node.addressNode[i]);
            result = true;
        }
    }
    return result;
}

void BLE_Mesh_procListNodeGateway()
{
    char data_temp[MAX_LEN_MSG_USER_SMARTHIZ] = "";
    // uint8_t rssi_current = abs(Wifi_checkRssi());
    int8_t locate = -1;

    // for (uint8_t j = 0; j < gateway_node.numberNodeInRoom; j++)
    // {
    //     if (rssi_current > gateway_node.rssiNode[j]) {
    //         rssi_current = gateway_node.rssiNode[j];
    //         locate = j;
    //     }
    // }

    if (locate != -1) 
    {
        for (uint8_t k = 0; k < gateway_node.numberNodeInRoom; k++)
        {
            if (k == locate) {
                sprintf(data_temp, "{\"d\":[%d,1]}", TID_CP_SET_GATEWAY);
                BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, gateway_node.addressNode[k]);
            }
            else {
                sprintf(data_temp, "{\"d\":[%d,0]}", TID_CP_SET_GATEWAY);
                BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, gateway_node.addressNode[k]);
            }
            vTaskDelay(10/ portTICK_PERIOD_MS);
        }
        info_provision.state_gateway = false;
        BLE_Mesh_saveInfoProvision();
    }
    else
    {
        for (uint8_t t = 0; t < gateway_node.numberNodeInRoom; t++)
        {
            sprintf(data_temp, "{\"d\":[%d,0]}", TID_CP_SET_GATEWAY);
            BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, gateway_node.addressNode[t]);
            vTaskDelay(10/ portTICK_PERIOD_MS);
        }
    }

    vTaskDelay(1000/ portTICK_PERIOD_MS);
    ESP_resetChipWithMcu();
}

void BLE_Mesh_voteGateway()
{
    if (info_active.checkBleMesh && info_provision.state_gateway && BLE_Mesh_checkNodeProvisioned())
    {
        log_warning("Vote gateway when timeout disconnect server...");
        gateway_node.numberNodeInRoom = 0;
        BLE_Mesh_cli_send_msg_set_level_to_node(TID_CP_VOTE_GATEWAY, 1, ALL_TO_NODE);
    }
}

uint8_t BLE_Mesh_processVoteGateway()
{
    uint8_t set_node = 0, rssi_node = 0;
    if (gateway_node.numberNodeInRoom > 0) 
    {
        rssi_node = gateway_node.rssiNode[0];
        for (uint8_t i = 0; i < gateway_node.numberNodeInRoom; i++)
        {
            if ((gateway_node.stateNode[i] & BIT0) == BIT0) {
                if (rssi_node < gateway_node.rssiNode[i]) {
                    rssi_node = gateway_node.rssiNode[i];
                    set_node = i;
                }
            }
        }
        return set_node + 1;
    }
    else return 0;
}

void BLE_Mesh_setGateway(uint8_t set_node)
{
    char data_temp[MAX_LEN_MSG_USER_SMARTHIZ] = "";

    if (set_node <= 0) {
        log_warning("number node equal to or less than zero, return");
        gateway_node.countVoteGateway = 0;
        return;
    }

    for (uint8_t i = 0; i < gateway_node.numberNodeInRoom; i++)
    {
        if (i != (set_node - 1)) {
            sprintf(data_temp, "{\"d\":[%d,0]}", TID_CP_SET_GATEWAY);
            BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, gateway_node.addressNode[i]);
        }
        else {
            sprintf(data_temp, "{\"d\":[%d,1]}", TID_CP_SET_GATEWAY);
            BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, gateway_node.addressNode[i]);
        }
        vTaskDelay(10/ portTICK_PERIOD_MS);
    }

    info_provision.state_gateway = false;
    BLE_Mesh_saveInfoProvision();

    vTaskDelay(1000/ portTICK_PERIOD_MS);
    ESP_resetChipWithMcu();
}

void BLE_Mesh_reportStateGateway()
{
    if (BLE_Mesh_checkNodeProvisioned())
    {
        BLE_Mesh_PublishStateGateway();
    }
}

void BLE_Mesh_writeNewListNode()
{
    gateway_node_old.numberNodeInRoom = gateway_node.numberNodeInRoom;
    for (uint8_t i = 0; i < gateway_node.numberNodeInRoom; i++)
    {
        gateway_node_old.addressNode[i] = gateway_node.addressNode[i];
        gateway_node_old.stateNode[i] = gateway_node.stateNode[i];
    }
}

bool BLE_Mesh_checkListNode()
{   
    if (gateway_node.numberNodeInRoom != gateway_node_old.numberNodeInRoom) {
        log_warning("Number node change: [%d] node", gateway_node.numberNodeInRoom - gateway_node_old.numberNodeInRoom);
        BLE_Mesh_writeNewListNode();
        return false;
    }
    else {
        for (uint8_t j = 0; j < gateway_node.numberNodeInRoom; j++)
        {
            for (uint8_t k = 0; k < gateway_node.numberNodeInRoom; k++)
            {
                if (gateway_node.addressNode[j] == gateway_node_old.addressNode[k]) {
                    if (gateway_node.stateNode[j] != gateway_node_old.stateNode[k]) {
                        log_warning("Address: [0x%04x], State change: Old:[%d] -> New:[%d]", gateway_node.addressNode[j], gateway_node_old.stateNode[k], gateway_node.stateNode[j]);
                        BLE_Mesh_writeNewListNode();
                        return false;
                    }
                    else goto next_loop;
                }
            }
            log_warning("No find address: [0x%04x] in list node", gateway_node.addressNode[j]);
            BLE_Mesh_writeNewListNode();
            return false;
        next_loop:
            continue;
        }
        // log_info("No change status list node");
        return true;
    }
}

void BLE_Mesh_reportListNode()
{
    char bufMain[300] = "";
    
    if (BLE_Mesh_checkListNode()) {
        gateway_node.numberNodeInRoom = 0;
        return;
    }

    if(gateway_node.numberNodeInRoom == 0)
    {
        sprintf(bufMain,"{\"net_key\":\"%s\",\"app_key\":\"%s\",\"total\":1,\"info\":[{\"adr\":[%d]}]}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                        strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none",
                                                                                                        info_provision.element[SERVER]);
    }
    else 
    {
        sprintf(bufMain,"{\"net_key\":\"%s\",\"app_key\":\"%s\",\"total\":%d,\"info\":[{\"adr\":[%d,", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                    strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none",
                                                                                                    gateway_node.numberNodeInRoom + 1, 
                                                                                                    info_provision.element[SERVER]);

        char bufSub[30] = "";
        for (uint8_t i = 0; i < gateway_node.numberNodeInRoom; i++) 
        {
            sprintf(bufSub,"%d,", gateway_node.addressNode[i]);
            strcat(bufMain, bufSub);
        }
        // bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
        // sprintf(bufSub,"],\"s_gw\":[%d,", info_provision.state_gateway);
        // strcat(bufMain, bufSub);
        // for (uint8_t j = 0; j < gateway_node.numberNodeInRoom; j++) 
        // {
        //     sprintf(bufSub,"%d,", (gateway_node.stateNode[j] & BIT1) == BIT1 ? 1 : 0);
        //     strcat(bufMain, bufSub);
        // }
        // bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
        // sprintf(bufSub,"],\"s_mqtt\":[%d,", g_isMqttConnected);
        // strcat(bufMain, bufSub);
        // for (uint8_t k = 0; k < gateway_node.numberNodeInRoom; k++) 
        // {
        //     sprintf(bufSub,"%d,", (gateway_node.stateNode[k] & BIT0) == BIT0 ? 1 :0);
        //     strcat(bufMain, bufSub);
        // }
        bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
        strcat(bufMain, "]}]}");
    }
    BLE_Mesh_PublishDataCommon(bufMain, BLE_MESH_LIST_NODE);
    gateway_node.numberNodeInRoom = 0;
}

void BLE_Mesh_serverSendCmdToNode(uint16_t adr, uint8_t tid, int16_t level)
{
    if (info_active.checkBleMesh && info_provision.state_gateway && BLE_Mesh_checkNodeProvisioned())
    {
        // log_warning("Server send command: Tid [%d], Level [%d], Node [0x%04x]", tid, level, adr);
        BLE_Mesh_cli_send_msg_set_level_to_node(tid, level, adr);
    }
}

void BLE_Mesh_nodeSendCmdToGateway(uint8_t tid, int16_t level, char* property)
{
    if (info_active.checkBleMesh && !info_provision.state_gateway && BLE_Mesh_checkNodeProvisioned())
    {
        if (g_isMqttConnected) {
            log_warning("MQTT is running -> Don't send message via ble mesh");
            return;
        }
        // log_warning("Send to gateway: Tid [%d], Level [%d], Property \"%s\"", tid, level, property);
        BLE_Mesh_cli_send_msg_set_level_to_node(tid, level, info_provision.adr_gateway);
    }
}

void BLE_Mesh_nodeSendStringToGateway(char *string, char* property)
{
    if (info_active.checkBleMesh && !info_provision.state_gateway && BLE_Mesh_checkNodeProvisioned())
    {
        if (g_isMqttConnected) {
            log_warning("MQTT is running -> Don't send message via ble mesh");
            return;
        }
        // log_warning("Send to gateway: String \"%s\", Property \"%s\"", string, property);
        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)string, strlen(string)+1, info_provision.adr_gateway);
    }
}

void BLE_Mesh_serverControlWifiWakeUp(uint16_t adr)
{
    if (info_active.checkBleMesh && info_provision.state_gateway && BLE_Mesh_checkNodeProvisioned())
    {
        char data_temp[MAX_LEN_MSG_USER_SMARTHIZ] = "";

        // log_warning("Server control wifi wake up, Adr [0x%04x]", adr);
        sprintf(data_temp, "{\"d\":[%d,1]}", TID_CP_WIFI_WAKE_UP);
        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, adr);
    }
}

/*******************************************************************************
 * Ble Mesh Process Property From Server
 ******************************************************************************/
void BLE_Mesh_processPropertyFromServer(char* info)
{
    if (info_active.checkBleMesh && info_provision.state_gateway && BLE_Mesh_checkNodeProvisioned())
    {
        cJSON *msgObjectMesh = cJSON_Parse(info);
        if (msgObjectMesh == NULL)
        {
            log_info("CJSON_Parse unsuccess!");
            return;
        }

        if (cJSON_HasObjectItem(msgObjectMesh,"d"))
		{
			cJSON* bleMeshInfo = cJSON_GetObjectItem(msgObjectMesh,"d");
			if (cJSON_HasObjectItem(bleMeshInfo,"adr") && cJSON_HasObjectItem(bleMeshInfo,"property") && cJSON_HasObjectItem(bleMeshInfo,"info"))
			{
                char data_temp[MAX_LEN_MSG_USER_SMARTHIZ] = "";
                uint16_t address_node = cJSON_GetObjectItem(bleMeshInfo,"adr")->valueint;
                cJSON* meshInfoDetail = cJSON_GetObjectItem(bleMeshInfo,"info");

                // log_warning("Server send property: Adr [%d], Property \"%s\"", address_node, cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring);

                if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PROPERTY_CODE_USER_DATA) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"userId") && cJSON_HasObjectItem(meshInfoDetail,"removeDevice")) {
                        sprintf(data_temp, "{\"d\":[%d,%d,%d]}", TID_CP_REMOVE_USER, cJSON_GetObjectItem(meshInfoDetail,"userId")->valueint, cJSON_GetObjectItem(meshInfoDetail,"removeDevice")->valueint);
                        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, address_node);
                    }
                    else {
                        log_error(""PROPERTY_CODE_USER_DATA" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PRO_CODE_F_ICON_ENABLE) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"e") && cJSON_HasObjectItem(meshInfoDetail,"r")) {
                        if(cJSON_GetObjectItem(meshInfoDetail,"e")->valueint) {
                            sprintf(data_temp, "{\"d\":[%d,1,0,23]}", TID_CP_F_ICON_ENABLE);
                            BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, address_node);
                        }
                        else {
                            cJSON* range = cJSON_GetObjectItem(meshInfoDetail,"r");
                            sprintf(data_temp, "{\"d\":[%d,0,%d,%d]}", TID_CP_F_ICON_ENABLE, cJSON_GetArrayItem(range,0)->valueint, cJSON_GetArrayItem(range,1)->valueint);
                            BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, address_node);
                        }
                    }
                    else {
                        log_error(""PRO_CODE_F_ICON_ENABLE" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PROPERTY_CODE_ACTIVE_DEVICE) == 0)
                {
                    uint8_t val_info = cJSON_GetObjectItem(bleMeshInfo,"info")->valueint;
                    if (val_info == 1) {
                        sprintf(data_temp, "{\"d\":[%d,1]}", TID_CP_ACTIVE_DEVICE);
                        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, address_node);
                    }
                    else {
                        log_error(""PROPERTY_CODE_ACTIVE_DEVICE" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PROPERTY_CODE_SETTING_DAILY) == 0)
                {
                    uint8_t val_info = cJSON_GetObjectItem(bleMeshInfo,"info")->valueint;
                    if ((val_info == 0) || (val_info == 1)) {
                        sprintf(data_temp, "{\"d\":[%d,%d]}", TID_CP_SET_DAILY, val_info);
                        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, address_node);
                    }
                    else {
                        log_error(""PROPERTY_CODE_SETTING_DAILY" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PROPERTY_CODE_GET_ENERGY) == 0)
                {
                    uint8_t val_info = cJSON_GetObjectItem(bleMeshInfo,"info")->valueint;
                    if (val_info == 1) {
                        sprintf(data_temp, "{\"d\":[%d,1]}", TID_CP_GET_POWER_SWITCH);
                        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, address_node);
                    }
                    else {
                        log_error(""PROPERTY_CODE_GET_ENERGY" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PRO_CODE_F_IR_SEND) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"Protocol") && cJSON_HasObjectItem(meshInfoDetail,"Bits") 
                        && cJSON_HasObjectItem(meshInfoDetail,"Data") && cJSON_HasObjectItem(meshInfoDetail,"Repeat")) {

                        int16_t protocol = strToDecodeType(cJSON_GetObjectItem(meshInfoDetail,"Protocol")->valuestring);
                        uint8_t bits = cJSON_GetObjectItem(meshInfoDetail,"Bits")->valueint;
                        uint8_t repeat = cJSON_GetObjectItem(meshInfoDetail,"Repeat")->valueint;

                        sprintf(data_temp, "{\"n\":[%d,%d,%d],\"v\":\"%s\"}", protocol, bits, repeat, cJSON_GetObjectItem(meshInfoDetail,"Data")->valuestring);
                        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, address_node);
                    }
                    else {
                        log_error(""PRO_CODE_F_IR_SEND" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PRO_CODE_F_IR_HVAC) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"Vendor")) {
                        
                        int16_t data[8] = {-1, 0, 1, 22, 1, 0, 0, 0};
                        data[MESH_VENDOR] = strToDecodeType(cJSON_GetObjectItem(meshInfoDetail,"Vendor")->valuestring);

                        if (cJSON_HasObjectItem(meshInfoDetail,"Power")) {
                            if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"Power")->valuestring, "On") == 0) {
                                data[MESH_POWER] = 1;
                            }
                            else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"Power")->valuestring, "Off") == 0) {
                                data[MESH_POWER] = 0;
                            }
                            else {
                                data[MESH_POWER] = 0;
                            }
                        }
                        if (cJSON_HasObjectItem(meshInfoDetail,"Mode")) {
                            if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"Mode")->valuestring, "Cool") == 0) {
                                data[MESH_MODE] = 1;
                            }
                            else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"Mode")->valuestring, "Heat") == 0) {
                                data[MESH_MODE] = 2;
                            }
                            else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"Mode")->valuestring, "Dry") == 0) {
                                data[MESH_MODE] = 3;
                            }
                            else {
                                data[MESH_MODE] = 1;
                            }
                        }
                        if (cJSON_HasObjectItem(meshInfoDetail,"Temp")) {
                            data[MESH_TEMP] = atoi(cJSON_GetObjectItem(meshInfoDetail,"Temp")->valuestring);
                        }
                        if (cJSON_HasObjectItem(meshInfoDetail,"FanSpeed")) {
                            if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"FanSpeed")->valuestring, "Low") == 0) {
                                data[MESH_FANSPEED] = 1;
                            }
                            else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"FanSpeed")->valuestring, "Medium") == 0) {
                                data[MESH_FANSPEED] = 2;
                            }
                            else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"FanSpeed")->valuestring, "High") == 0) {
                                data[MESH_FANSPEED] = 3;
                            }
                            else {
                                data[MESH_FANSPEED] = 1;
                            }
                        }
                        if (cJSON_HasObjectItem(meshInfoDetail,"SwingH")) {
                            if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"SwingH")->valuestring, "On") == 0) {
                                data[MESH_SWING_H] = 1;
                            }
                            else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"SwingH")->valuestring, "Off") == 0) {
                                data[MESH_SWING_H] = 0;
                            }
                            else {
                                data[MESH_SWING_H] = 0;
                            }
                        }
                        if (cJSON_HasObjectItem(meshInfoDetail,"SwingV")) {
                            if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"SwingV")->valuestring, "On") == 0) {
                                data[MESH_SWING_V] = 1;
                            }
                            else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"SwingV")->valuestring, "Off") == 0) {
                                data[MESH_SWING_V] = 0;
                            }
                            else {
                                data[MESH_SWING_V] = 0;
                            }
                        }
                        
                        sprintf(data_temp, "{\"a\":[%d,%d,%d,%d,%d,%d,%d,%d]}", data[MESH_VENDOR], data[MESH_POWER], data[MESH_MODE], data[MESH_TEMP],
                                                                                data[MESH_FANSPEED], data[MESH_SWING_H], data[MESH_SWING_V], data[MESH_RESERVES]);
                        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, address_node);
                    }
                    else {
                        log_error(""PRO_CODE_F_IR_HVAC" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PROPERTY_CODE_IR_LOCAL_SETTING) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"ModelName") && cJSON_HasObjectItem(meshInfoDetail,"Status")) {
                        if ((strcmp(cJSON_GetObjectItem(meshInfoDetail,"ModelName")->valuestring, PROPERTY_DELETE_ALL) == 0) 
                            && (cJSON_GetObjectItem(meshInfoDetail,"Status")->valueint == 0)) {

                            sprintf(data_temp, "{\"d\":[%d,1]}", TID_CP_IR_LOCAL_SETTING);
                            BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, address_node);
                        }
                        else {
                            log_error(""PROPERTY_CODE_IR_LOCAL_SETTING" setting invalid");
                        }
                    }
                    else {
                        log_error(""PROPERTY_CODE_IR_LOCAL_SETTING" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PROPERTY_SET_PWR_THRESHOLD) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"active") && cJSON_HasObjectItem(meshInfoDetail,"pwrThreshold")) {
                        sprintf(data_temp, "{\"d\":[%d,%d,%d]}", TID_CP_SET_THRESHOLD, cJSON_GetObjectItem(meshInfoDetail,"active")->valueint, cJSON_GetObjectItem(meshInfoDetail,"pwrThreshold")->valueint);
                        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, address_node);
                    }
                    else {
                        log_error(""PROPERTY_SET_PWR_THRESHOLD" setting invalid");
                    }
                }
                else
                {
                    log_warning("property \"%s\" not exist", cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring);
                }
			}
		}

        cJSON_Delete(msgObjectMesh);
    }
}

/*******************************************************************************
 * Ble Mesh Process Messagge Level
 ******************************************************************************/


// void xu_ly_gpio(gpio_num_t gpio_pin, int16_t level){
//     if(level==0){
//         gpio_set_level(gpio_pin, level);

//     }
//     else if(level==1){
//         gpio_set_level(gpio_pin, level);

//     }
//     else if(level==2){
//         gpio_set_level(gpio_pin, level);

//     }
// }

void BLE_Mesh_processMsgLevel(uint8_t tid, int16_t level, uint16_t src_adr)
{
    if (info_active.checkBleMesh && BLE_Mesh_checkNodeProvisioned())
    {
        switch (tid)
        {
            case TID_CP_BT_ID1:
                if (level == 0 || level == 1) uartVoice_sendSwitchState(TID_CP_BT_ID1, level);
                break;
            case TID_CP_BT_ID2:
                if (level == 0 || level == 1) uartVoice_sendSwitchState(TID_CP_BT_ID2, level);
                break;
            case TID_CP_BT_ID3:
                if (level == 0 || level == 1) uartVoice_sendSwitchState(TID_CP_BT_ID3, level);
                break;
            case TID_CP_BT_ID4:
                if (level == 0 || level == 1) uartVoice_sendSwitchState(TID_CP_BT_ID4, level);
                break;
            case TID_UP_BT_ID1:
                BLE_Mesh_PublishMsgLevel(TID_UP_BT_ID1 - 4, level, src_adr - 1);
                break;
            case TID_UP_BT_ID2:
                BLE_Mesh_PublishMsgLevel(TID_UP_BT_ID2 - 4, level, src_adr - 1);
                break;
            case TID_UP_BT_ID3:
                BLE_Mesh_PublishMsgLevel(TID_UP_BT_ID3 - 4, level, src_adr - 1);
                break;
            case TID_UP_BT_ID4:
                BLE_Mesh_PublishMsgLevel(TID_UP_BT_ID4 - 4, level, src_adr - 1);
                break;
            case TID_CP_BT_TURN_ON_OFF_ALL:
    #if ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_4_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_4_TOUCH_SQUARE_EW))
                if (level == 0 || level == 1)
                {
                    for (uint8_t i = 0; i < 4; i++)
                    {
                        uartVoice_sendSwitchState(i + 1, level);
                        vTaskDelay(20/ portTICK_PERIOD_MS);
                    }
                }
    #elif ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_1_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_1_TOUCH_SQAURE_EW))
                if (level == 0 || level == 1) uartVoice_sendSwitchState(1, level);
    #endif            
                break;
            case TID_CP_LOCK_TOUCH:
                if (level == 0 || level == 1) uartVoice_sendLockTouch(level);
                break;
            case TID_UP_LOCK_TOUCH:
                BLE_Mesh_PublishMsgLevel(TID_UP_LOCK_TOUCH - 1, level, src_adr - 1);
                break;
            case TID_CP_STATE_MODE:
                if (level == 0 || level == 1 || level == 2) uartVoice_sendStateMode(level);
                break;
            case TID_UP_STATE_MODE:
                BLE_Mesh_PublishMsgLevel(TID_UP_STATE_MODE - 1, level, src_adr - 1);
                break;
            case TID_CP_RESET_DEVICE:
                if (level == 1) Restart_Switch(level);
                break;
            // case TID_CP_CALL_SWITCH:
            //     if (!confirmCallSwitch) uartVoice_sendCallSwitch(1, 1);
            //     else log_warning("Call switch is running");
            //     break;
            case TID_CP_WIFI_REPEATER:
                if (level == 0 || level == 1) Wifi_changeModeWifi(level);
                break;
            case TID_UP_WIFI_REPEATER:
                BLE_Mesh_PublishMsgLevel(TID_UP_WIFI_REPEATER - 1, level, src_adr - 1);
                break;
            case TID_CP_SMART_REPEATER:
                if (level == 0 || level == 1) Wifi_changeStateSmartRepeater(level);
                break;
            case TID_UP_SMART_REPEATER:
                BLE_Mesh_PublishMsgLevel(TID_UP_SMART_REPEATER - 1, level, src_adr - 1);
                break;
            // case TID_CP_CHECK_ALIVE:
            //     if (level == 1) 
            //     {
            //         log_warning("Find gateway: 0x%04x", src_adr - 1);
            //         if (info_provision.adr_gateway != src_adr - 1) {
            //             info_provision.adr_gateway = src_adr - 1;
            //             BLE_Mesh_saveInfoProvision();
            //         }
            //         normal_node.stateConnectToGateway = true;
            //         normal_node.countPingToGateway = 0;
            //         uint8_t data_temp = ((uint8_t)info_provision.state_gateway << 1) | ((uint8_t)g_isMqttConnected);
            //         BLE_Mesh_cli_send_msg_set_level_to_node(TID_UP_CHECK_ALIVE, data_temp, info_provision.adr_gateway);
            //     }
            //     break;
            // case TID_UP_CHECK_ALIVE:
            //     if (info_provision.state_gateway) 
            //     {
            //         log_warning("Find node: 0x%04x", src_adr - 1);
            //         if (gateway_node.numberNodeInRoom < MAX_NODE_IN_ONE_MESH_LOCAL) {
            //             gateway_node.addressNode[gateway_node.numberNodeInRoom] = src_adr - 1;
            //             gateway_node.stateNode[gateway_node.numberNodeInRoom] = level;
            //             gateway_node.numberNodeInRoom++;
            //         }
            //     }
            //     break;
            // case TID_CP_VOTE_GATEWAY:
            //     if (level == 1)
            //     {
            //         if (!BLE_Mesh_wifiWakeUp()) {
            //             uint8_t rssi_temp = abs(Wifi_checkRssi());
            //             uint16_t data_temp = ((uint16_t)rssi_temp << 8) | ((uint8_t)info_provision.state_gateway << 1) | ((uint8_t)g_isMqttConnected);
            //             BLE_Mesh_cli_send_msg_set_level_to_node(TID_UP_VOTE_GATEWAY, data_temp, src_adr - 1);
            //         }
            //     }
            //     break;
            // case TID_UP_VOTE_GATEWAY:
            //     if (info_provision.state_gateway) 
            //     {
            //         log_warning("Find node: 0x%04x", src_adr - 1);
            //         if (gateway_node.numberNodeInRoom < MAX_NODE_IN_ONE_MESH_LOCAL) {
            //             gateway_node.addressNode[gateway_node.numberNodeInRoom] = src_adr - 1;
            //             gateway_node.stateNode[gateway_node.numberNodeInRoom] = (uint8_t)((uint16_t)level) & 0xff;
            //             gateway_node.rssiNode[gateway_node.numberNodeInRoom] = (uint8_t)((uint16_t)level >> 8) & 0xff;
            //             gateway_node.numberNodeInRoom++;
            //         }
            //     }
            //     break;
            case TID_UP_SET_STATE_SCENARIO:
                for (uint8_t i = 0; i < MAX_SETTING_EW; i++)
                {
                    if ((src_adr - 1) == (ADR_BEGIN_SW_EW + i*2)) {
                        s_setScenario[i] = true;
                        break;
                    }
                }
                break;
            case TID_UP_CHECK_ALIVE_EW:
                for (uint8_t i = 0; i < MAX_SETTING_EW; i++)
                {
                    if ((src_adr - 1) == (ADR_BEGIN_SW_EW + i*2)) {
                        state_alive[i] = true;
                        break;
                    }
                }
                break;
            case 108:
                
                // gpio_set_level(GPIO_OUTPUT_IO33_SW2, level);
                // xu_ly_gpio(GPIO_OUTPUT_IO27_DC1, level);
                // xu_ly_gpio(GPIO_OUTPUT_IO14_DC2, level);
                // xu_ly_gpio(GPIO_OUTPUT_IO13_DC3, level);
                // xu_ly_gpio(GPIO_OUTPUT_IO18_DC4, level);
                
                
                if(level==0){
                gpio_set_level(GPIO_OUTPUT_IO27_DC1, 1);
                gpio_set_level(GPIO_OUTPUT_IO32_SW1, 1);
                
                vTaskDelay(200/portTICK_PERIOD_MS);
                gpio_set_level(GPIO_OUTPUT_IO32_SW1, 0);
                gpio_set_level(GPIO_OUTPUT_IO27_DC1, 0);
                gpio_set_level(GPIO_OUTPUT_IO4_RLY1, 0);
                printf("dong cua lat\n");
                
                }else if(level==1){
                gpio_set_level(GPIO_OUTPUT_IO14_DC2, 1);
                gpio_set_level(GPIO_OUTPUT_IO33_SW2, 1);
                vTaskDelay(200/portTICK_PERIOD_MS);
                gpio_set_level(GPIO_OUTPUT_IO33_SW2, 0);
                gpio_set_level(GPIO_OUTPUT_IO14_DC2, 0);
                gpio_set_level(GPIO_OUTPUT_IO4_RLY1, 1);
                printf("lat vao trong\n");
                }else if(level==2){
                gpio_set_level(GPIO_OUTPUT_IO25_SW3, 1);
                gpio_set_level(GPIO_OUTPUT_IO13_DC3, 1);
                
                vTaskDelay(200/portTICK_PERIOD_MS);
                gpio_set_level(GPIO_OUTPUT_IO25_SW3, 0);
                gpio_set_level(GPIO_OUTPUT_IO13_DC3, 0);
                
                printf("lat sang ngang\n");
                }
                else if (level==5)
                {
                gpio_set_level(GPIO_OUTPUT_IO4_RLY1, 0);
                }
                else if (level==6)
                {
                gpio_set_level(GPIO_OUTPUT_IO4_RLY1, 1);
                }
                else if(level==11){
                BLE_Mesh_srv_send_msg_status_lvl_to_mobile_EW(108,11);  
                }
            
                break;
            case 201:
                if(level==0){
                    gpio_set_level(GPIO_OUTPUT_IO4_RLY1, 0);
                }
                else if(level==1){
                    gpio_set_level(GPIO_OUTPUT_IO4_RLY1, 1);
                }
                 break;
            case 50:
                BLE_Mesh_srv_send_msg_status_lvl_to_mobile_EW(50, 1);
                printf("send to mobile\n");
                break;
            default:
                break;
        }
    }
}

/*******************************************************************************
 * Ble Mesh Process Messagge User Smarthiz
 ******************************************************************************/
void BLE_Mesh_processMsgUserSmarthiz(char *data, uint16_t len, bt_mesh_msg_ctx ctx)
{
    if (info_active.checkBleMesh && BLE_Mesh_checkNodeProvisioned())
    {
        cJSON *bleMeshData = cJSON_Parse(data);
        if (bleMeshData == NULL)
        {
            log_info("CJSON_Parse unsuccess!");
            return;
        }

        char data_temp[MAX_LEN_MSG_USER_SMARTHIZ] = "";
        char data_publish[100] = "";
        if(cJSON_HasObjectItem(bleMeshData,"d"))
		{
            cJSON* meshDataDetail = cJSON_GetObjectItem(bleMeshData,"d");
            uint8_t size_arr_d = cJSON_GetArraySize(meshDataDetail);
            uint8_t tid = cJSON_GetArrayItem(meshDataDetail,0)->valueint;
            
            // log_info("info: tid [%d], size value [%d]", tid, size_arr_d);
            switch (tid)
            {
                case TID_CP_SET_GATEWAY:
                    if (size_arr_d == 2) 
                    {
                        if (cJSON_GetArrayItem(meshDataDetail,1)->valueint == 0) {
                            info_provision.state_gateway = false;
                            log_warning("Set node -> normal node success");
                        }
                        else if (cJSON_GetArrayItem(meshDataDetail,1)->valueint == 1) {
                            info_provision.state_gateway = true;
                            log_warning("Set node -> gateway node success");
                        }
                        BLE_Mesh_saveInfoProvision();
                        ESP_resetChip();
                    }
                    break;
                case TID_CP_WIFI_WAKE_UP:
                    if (size_arr_d == 2) 
                    {
                        if (cJSON_GetArrayItem(meshDataDetail,1)->valueint == 1) BLE_Mesh_wifiWakeUp();
                    }
                    break;
                case TID_CP_REMOVE_USER:
                    if (size_arr_d == 3) 
                    {
                        if (isHardReset) {
                            log_warning("Hard reset is running");
                        }
                        else if (cJSON_GetArrayItem(meshDataDetail,2)->valueint) {
                            GatewayConfig_removeUser(cJSON_GetArrayItem(meshDataDetail,1)->valueint);
                        }
                    }
                    break;
                case TID_CP_F_ICON_ENABLE:
                    if (size_arr_d == 4) 
                    {
                        if(cJSON_GetArrayItem(meshDataDetail,1)->valueint) Out_setEnableIcon(true, 0, 23);
                        else Out_setEnableIcon(false, cJSON_GetArrayItem(meshDataDetail,2)->valueint, cJSON_GetArrayItem(meshDataDetail,3)->valueint);
                    }
                    break;
                case TID_UP_F_ICON_ENABLE:
                    if (size_arr_d == 4) 
                    {
                        sprintf(data_publish, "{\"e\":%d,\"r\":[%d,%d]}", cJSON_GetArrayItem(meshDataDetail,1)->valueint, 
                                                                        cJSON_GetArrayItem(meshDataDetail,2)->valueint, 
                                                                        cJSON_GetArrayItem(meshDataDetail,3)->valueint);
                        BLE_Mesh_PublishInfoProperty(PRO_CODE_F_ICON_ENABLE, data_publish, ctx.addr - 1);
                    }
                    break;
                case TID_CP_ACTIVE_DEVICE:
                    if (size_arr_d == 2) 
                    {
                        end_active_device = (bool)cJSON_GetArrayItem(meshDataDetail,1)->valueint;
                    }
                    break;
                case TID_UP_ACTIVE_DEVICE:
                    if (size_arr_d == 5) 
                    {
                        sprintf(data_publish,"{\"time\":\"%d:%02d:%02d\",\"confirm\":\"%d\"}", cJSON_GetArrayItem(meshDataDetail,1)->valueint, 
                                                                                            cJSON_GetArrayItem(meshDataDetail,2)->valueint, 
                                                                                            cJSON_GetArrayItem(meshDataDetail,3)->valueint, 
                                                                                            cJSON_GetArrayItem(meshDataDetail,4)->valueint);
                        BLE_Mesh_PublishInfoProperty(PROPERTY_CODE_ACTIVE_DEVICE, data_publish, ctx.addr - 1);
                    }
                    break;
                case TID_UP_POWER_SWITCH:
                    if (size_arr_d == 2) 
                    {
                        sprintf(data_publish,"%d", cJSON_GetArrayItem(meshDataDetail,1)->valueint);
                        BLE_Mesh_PublishInfoProperty(PROPERTY_CODE_ENERGY, data_publish, ctx.addr - 1);
                    }
                    break;
                case TID_CP_SET_DAILY:
    #if ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_4_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_4_TOUCH_SQUARE_EW))
                    log_error("Setting model invalid");
    #elif ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_1_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_1_TOUCH_SQAURE_EW))
                    if (size_arr_d == 2) 
                    {
                        setStatePowerDaily(cJSON_GetArrayItem(meshDataDetail,1)->valueint);
                    }
    #endif
                    break;
                case TID_UP_SET_DAILY:
                    if (size_arr_d == 2) 
                    {
                        sprintf(data_publish,"%d", cJSON_GetArrayItem(meshDataDetail,1)->valueint);
                        BLE_Mesh_PublishInfoProperty(PROPERTY_CODE_SETTING_DAILY, data_publish, ctx.addr - 1);
                    }
                    break;
                case TID_CP_GET_POWER_SWITCH:
    #if ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_4_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_4_TOUCH_SQUARE_EW))
                    log_error("Setting model invalid");
    #elif ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_1_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_1_TOUCH_SQAURE_EW))
                    if (size_arr_d == 2) 
                    {
                        if (cJSON_GetArrayItem(meshDataDetail,1)->valueint == 1) uartVoice_sendGetEnergy();
                    }
    #endif
                    break;
                case TID_UP_IR_SEND_NON_AC:
                    if (size_arr_d == 2) 
                    {
                        sprintf(data_publish,"%d", cJSON_GetArrayItem(meshDataDetail,1)->valueint);
                        BLE_Mesh_PublishInfoProperty(PRO_CODE_F_IR_SEND, data_temp, ctx.addr - 1);
                    }
                    break;
                case TID_UP_IR_SEND_AC:
                    if (size_arr_d == 2) 
                    {
                        sprintf(data_publish,"%d", cJSON_GetArrayItem(meshDataDetail,1)->valueint);
                        BLE_Mesh_PublishInfoProperty(PRO_CODE_F_IR_HVAC, data_temp, ctx.addr - 1);
                    }
                    break;
                case TID_CP_IR_LOCAL_SETTING:
                    if (size_arr_d == 2) 
                    {
                        if (cJSON_GetArrayItem(meshDataDetail,1)->valueint == 1) {
                            sprintf(data_temp,"{\"d\":{\"ModelName\":\"DELETE_ALL\",\"Status\":0}}");
                            remoteControl_processDeleteAllIrLocal(data_temp);
                        }
                    }
                    break;
                case TID_UP_IR_LOCAL_SETTING:
                    if (size_arr_d == 2) 
                    {
                        if (cJSON_GetArrayItem(meshDataDetail,1)->valueint == 1) {
                            sprintf(data_publish,"{\"saveIr\":[{\"totalNonAc\":0,\"irNonAc\":[]},{\"totalAc\":0,\"irAc\":[]}]}");
                            BLE_Mesh_PublishInfoProperty(PROPERTY_CODE_IR_LOCAL_SETTING, data_publish, ctx.addr - 1);
                        }
                    }
                    break;
                case TID_CP_SET_THRESHOLD:
    #if ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_4_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_4_TOUCH_SQUARE_EW))
                    log_error("Setting model invalid");
    #elif ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_1_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_1_TOUCH_SQAURE_EW))
                    if (size_arr_d == 3) 
                    {
                        hlw8012_setPowerThreshold(cJSON_GetArrayItem(meshDataDetail,1)->valueint, cJSON_GetArrayItem(meshDataDetail,2)->valueint);
                    }
    #endif
                    break;
                case TID_UP_SET_THRESHOLD:
                    if (size_arr_d == 4) 
                    {
                        sprintf(data_publish, "{\"active\":%d,\"threshold\":%d,\"powerMultiplier\":%d}", cJSON_GetArrayItem(meshDataDetail,1)->valueint, cJSON_GetArrayItem(meshDataDetail,2)->valueint, cJSON_GetArrayItem(meshDataDetail,3)->valueint);
                        BLE_Mesh_PublishInfoProperty(PROPERTY_SET_PWR_THRESHOLD, data_publish, ctx.addr - 1);
                    }
                    break;
                case TID_UP_INFO_THRESHOLD:
                    if (size_arr_d == 3) 
                    {
                        sprintf(data_publish, "{\"s_det\":%d,\"s_btn01\":%d}", cJSON_GetArrayItem(meshDataDetail,1)->valueint, cJSON_GetArrayItem(meshDataDetail,2)->valueint);
                        BLE_Mesh_PublishInfoProperty(PROPERTY_INFO_PWR_THRESHOLD, data_publish, ctx.addr - 1);
                    }
                    break;
                case TID_CP_SET_SCENARIO:
                    if (size_arr_d == 4) 
                    {
                        Scenario_settingScenarioData(cJSON_GetArrayItem(meshDataDetail,1)->valueint, cJSON_GetArrayItem(meshDataDetail,2)->valueint, cJSON_GetArrayItem(meshDataDetail,3)->valueint);
                    }
                    break;
                case TID_CP_SET_SUB_TASK_SCENARIO:
                    if (size_arr_d == 3) 
                    {
                        Scenario_settingSubScenario(cJSON_GetArrayItem(meshDataDetail,1)->valueint, cJSON_GetArrayItem(meshDataDetail,2)->valueint);
                    }
                    break;
                case TID_CP_START_TASK_SCENARIO:
                    if (size_arr_d == 2) 
                    {
                        Scenario_startPeriol(cJSON_GetArrayItem(meshDataDetail,1)->valueint);
                    }
                    break;
                case TID_CP_SET_NO_NUMBER_SCENARIO:
                    if (size_arr_d == 6) 
                    {
                        Scenario_settingNoNumberScenario(cJSON_GetArrayItem(meshDataDetail,1)->valueint, 
                                                            cJSON_GetArrayItem(meshDataDetail,2)->valueint, 
                                                            cJSON_GetArrayItem(meshDataDetail,3)->valueint, 
                                                            cJSON_GetArrayItem(meshDataDetail,4)->valueint, 
                                                            cJSON_GetArrayItem(meshDataDetail,5)->valueint);
                    }
                    break;
                case TID_CP_CHECK_STATE_EW:
                    if (size_arr_d == 2) 
                    {
                        needCheckReportToMobile = true;
                    }
                    break;
                default:
                    break;
			}
		}
        else if(cJSON_HasObjectItem(bleMeshData,"n") && cJSON_HasObjectItem(bleMeshData,"v"))
        {
            cJSON* meshIrNonAc = cJSON_GetObjectItem(bleMeshData,"n");
            uint8_t size_arr_n = cJSON_GetArraySize(meshIrNonAc);

            // log_info("info: size non-ac [%d], value [%s]", size_arr_n, cJSON_GetObjectItem(bleMeshData,"v")->valuestring);
            if (size_arr_n == 3)
            {
                char data_ir_send[100] = "", data[20] = "";
                const char *protocol = convertDecodeTypeToString(cJSON_GetArrayItem(meshIrNonAc,0)->valueint);
                uint8_t bit = cJSON_GetArrayItem(meshIrNonAc,1)->valueint;
                strcpy(data, cJSON_GetObjectItem(bleMeshData,"v")->valuestring);
                uint8_t repeat = cJSON_GetArrayItem(meshIrNonAc,2)->valueint;

                sprintf(data_ir_send,"{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"%s\",\"Repeat\":%d}", protocol, bit, data, repeat);
                cJSON* ob = cJSON_Parse(data_ir_send);
                if (!checIrSendCommand()) {
                    int error = irRemoteLib_controlIrSend(ob);
                    if(error != 0) {
                        checkStateIrSendCmd = false;
                        sprintf(data_temp, "{\"d\":[%d,%d]}", TID_UP_IR_SEND_NON_AC, error);
                        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, info_provision.adr_gateway);
                    }
                }
                cJSON_Delete(ob);
            }
        }
        else if(cJSON_HasObjectItem(bleMeshData,"a"))
        {
            cJSON* meshIrAc = cJSON_GetObjectItem(bleMeshData,"a");
            uint8_t size_arr_a = cJSON_GetArraySize(meshIrAc);

            // log_info("info: size ac [%d]", size_arr_a);
            if (size_arr_a == 8)
            {
                char data_ir_send[200] = "";
                const char *vendor = convertDecodeTypeToString(cJSON_GetArrayItem(meshIrAc,0)->valueint);
                uint8_t power = cJSON_GetArrayItem(meshIrAc,1)->valueint;
                uint8_t mode = cJSON_GetArrayItem(meshIrAc,2)->valueint;
                uint8_t temp = cJSON_GetArrayItem(meshIrAc,3)->valueint;
                uint8_t fanSpeed = cJSON_GetArrayItem(meshIrAc,4)->valueint;
                uint8_t swingH = cJSON_GetArrayItem(meshIrAc,5)->valueint;
                uint8_t swingV = cJSON_GetArrayItem(meshIrAc,6)->valueint;

                sprintf(data_ir_send,"{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\",\"FanSpeed\":\"%s\",\"SwingH\":\"%s\",\"SwingV\":\"%s\"}", 
                                                                                                        vendor,
                                                                                                        power == 1 ? "On" : "Off", 
                                                                                                        mode == 1 ? "Cool" : (mode == 2 ? "Heat" : "Dry"), 
                                                                                                        temp, 
                                                                                                        fanSpeed == 1 ? "Low" : (fanSpeed == 2 ? "Medium" : "High"), 
                                                                                                        swingH == 1 ? "On" : "Off", 
                                                                                                        swingV == 1 ? "On" : "Off");
                cJSON* ob = cJSON_Parse(data_ir_send);
                if (!checIrSendCommand()) {
                    int error = irRemoteLib_controlIrHvac(ob);
                    if(error != 0) {
                        checkStateIrSendCmd = false;
                        sprintf(data_temp, "{\"d\":[%d,%d]}", TID_UP_IR_SEND_AC, error);
                        BLE_Mesh_cli_send_msg_user_data_to_node((uint8_t*)data_temp, strlen(data_temp)+1, info_provision.adr_gateway);
                    }
                }
                cJSON_Delete(ob);
            }
        }
        else if(cJSON_HasObjectItem(bleMeshData,"j") && cJSON_HasObjectItem(bleMeshData,"l"))
        {
            cJSON* meshListId = cJSON_GetObjectItem(bleMeshData,"l");
            uint8_t size_arr_l = cJSON_GetArraySize(meshListId);
            uint8_t s_act = cJSON_GetArrayItem(meshListId,0)->valueint;

            // log_info("info: size list id [%d], job \"%s\"", size_arr_l, cJSON_GetObjectItem(bleMeshData,"j")->valuestring);
            if (size_arr_l == 3)
            {
                sprintf(data_publish,"{\"e\":%d,\"j\":\"0-1 %s\",\"d\":[{\"lid\":%d,\"d\":%d}]}", s_act, cJSON_GetObjectItem(bleMeshData,"j")->valuestring,
                                                                                                    cJSON_GetArrayItem(meshListId,1)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,2)->valueint);
                BLE_Mesh_PublishInfoProperty(PRO_CODE_F_JOBCURRENT, data_publish, ctx.addr - 1);
            }
            else if (size_arr_l == 5)
            {
                sprintf(data_publish,"{\"e\":%d,\"j\":\"0-1 %s\",\"d\":[{\"lid\":%d,\"d\":%d},{\"lid\":%d,\"d\":%d}]}", 
                                                                                                    s_act, cJSON_GetObjectItem(bleMeshData,"j")->valuestring,
                                                                                                    cJSON_GetArrayItem(meshListId,1)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,2)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,3)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,4)->valueint);
                BLE_Mesh_PublishInfoProperty(PRO_CODE_F_JOBCURRENT, data_publish, ctx.addr - 1);
            }
            else if (size_arr_l == 7)
            {
                sprintf(data_publish,"{\"e\":%d,\"j\":\"0-1 %s\",\"d\":[{\"lid\":%d,\"d\":%d},{\"lid\":%d,\"d\":%d},{\"lid\":%d,\"d\":%d}]}", 
                                                                                                    s_act, cJSON_GetObjectItem(bleMeshData,"j")->valuestring,
                                                                                                    cJSON_GetArrayItem(meshListId,1)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,2)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,3)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,4)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,5)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,6)->valueint);
                BLE_Mesh_PublishInfoProperty(PRO_CODE_F_JOBCURRENT, data_publish, ctx.addr - 1);
            }
            else if (size_arr_l == 9)
            {
                sprintf(data_publish,"{\"e\":%d,\"j\":\"0-1 %s\",\"d\":[{\"lid\":%d,\"d\":%d},{\"lid\":%d,\"d\":%d},{\"lid\":%d,\"d\":%d},{\"lid\":%d,\"d\":%d}]}", 
                                                                                                    s_act, cJSON_GetObjectItem(bleMeshData,"j")->valuestring,
                                                                                                    cJSON_GetArrayItem(meshListId,1)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,2)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,3)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,4)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,5)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,6)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,7)->valueint,
                                                                                                    cJSON_GetArrayItem(meshListId,8)->valueint);
                BLE_Mesh_PublishInfoProperty(PRO_CODE_F_JOBCURRENT, data_publish, ctx.addr - 1);
            }
        }

        cJSON_Delete(bleMeshData);
    }
}

/***********************************************/