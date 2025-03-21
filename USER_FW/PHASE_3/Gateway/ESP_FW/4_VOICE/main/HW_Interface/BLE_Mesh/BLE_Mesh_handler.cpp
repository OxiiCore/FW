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

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool g_isMqttConnected;
extern bool ble_inited;
extern bool isHardReset;
extern bool begin_active_device, end_active_device;
extern bool checkStateIrSendCmd;
extern bool needCheckReportToMobile;
extern bool state_alive[MAX_SETTING_EW];
extern bool s_setScenario[MAX_SETTING_EW];
extern bool lockVoice_sensorDetect;
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint8_t g_macDevice[BD_ADDR_LEN];
extern uint8_t check_stateAliveSensorDetect;
extern mqtt_environment_t envir;
extern dataInfoWifiRepeater_t infoWifiRepeater;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool s_mobile_join_mesh = false;
bool s_proxy_conect_direct = false;
bool bleMesh_inited = false;
bool bleMesh_wifiWakeUp = false;
char enviroment_default[10] = "";
uint8_t device_uuid[16];
uint16_t primary_unicast_address = 0;

ble_mesh_info_active info_active = {
    .checkBleMesh = false,
    .bleMesh_bufHardReset = false,
    .bleMesh_bufConfigWifi = false,
};
ble_mesh_info_provision info_provision = {
    .state_gateway = true,
    .adr_gateway = 0,
    .net_idx = ESP_BLE_MESH_KEY_UNUSED,
    .app_idx = ESP_BLE_MESH_KEY_UNUSED,
    .element = {0, 0},
};

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void BLE_Mesh_proc_level_set(uint8_t tid, int16_t level, uint16_t src_adr);
static void BLE_Mesh_proc_user_set(char *data, uint16_t len, bt_mesh_msg_ctx ctx);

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
 * Ble Mesh Process Message Send
 ******************************************************************************/
void BLE_Mesh_srv_send_level_status_to_mobile(uint8_t tid, int16_t level, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    // else if ((!s_proxy_conect_direct) && (!s_mobile_join_mesh))
    // {
    //     log_error("Wait proxy connect...");
    //     return;
    // }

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
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS, sizeof(data), data);
        }
    }
}

void BLE_Mesh_srv_send_level_set_to_node(uint8_t tid, int16_t level, uint16_t node, uint8_t repeat)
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

    err = esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET, sizeof(data), data);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_server_model_send_msg(level_server.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET, sizeof(data), data);
        }
    }
}

/*******************************************************************************
 * Ble Mesh Process Configuration 
 ******************************************************************************/
static bool BLE_Mesh_auto_config_app_key(uint16_t net_index, uint16_t app_index)
{
    const uint8_t app_key_default[16] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};

    uint8_t status = app_key_set_auto(net_index, app_index, app_key_default, false);
    if (status == 0) 
    {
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
    else 
    {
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
    if (status == 0) 
    {
        log_warning("bind key level server success");
    }
    else 
    {
        log_error("bind key level server fail, reason %d", status);
        return false;
    }

    status = mod_bind_auto(model_2, app_index);
    if (status == 0) 
    {
        log_warning("bind key level client success");
    }
    else 
    {
        log_error("bind key level client fail, reason %d", status);
        return false;
    }

    info_provision.app_idx = app_index;
    info_provision.element[SERVER] = primary_unicast_address;
    info_provision.element[CLIENT] = primary_unicast_address + 1;
    BLE_Mesh_saveInfoProvision();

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

    vTaskDelay(1000/ portTICK_PERIOD_MS);
    ESP_resetChipWithMcu();
}

/*******************************************************************************
 * Ble Mesh Event
 ******************************************************************************/
void BLE_Mesh_provisioning_cb(esp_ble_mesh_prov_cb_event_t event, esp_ble_mesh_prov_cb_param_t *param)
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
            else if (BLE_Mesh_checkNodeProvisioned() == true) 
            {
                Scenario_initialize();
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

void BLE_Mesh_config_server_cb(esp_ble_mesh_cfg_server_cb_event_t event, esp_ble_mesh_cfg_server_cb_param_t *param)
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
        return;
    }

    if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_GET)
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET)
    {
        uint8_t tid = *(data_buf->data+1);
        uint8_t state = *(data_buf->data);

        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET_UNACK)
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_STATUS) 
    {
        // chưa xử lý
    }
}

void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode)
{
    if ((data_rx->ctx.addr == info_provision.element[SERVER]) || (data_rx->ctx.addr == info_provision.element[CLIENT]))
    {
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
        printf(" <= rev: tid: %d, lvl: %d, src: %d, dst: %d\n", tid, level, data_rx->ctx.addr, data_rx->ctx.recv_dst);

        BLE_Mesh_proc_level_set(tid, level, data_rx->ctx.addr);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET_UNACK)
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS) 
    {
        // chưa xử lý
    }
}

void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode)
{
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
        return;
    }

    if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_GET) 
    {
        // chưa xử lý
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
        BLE_Mesh_proc_user_set((char*)data_buf->data, data_buf->len, data_rx->ctx);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK)
    {
        // chưa xử lý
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

    char name[35] = "SMT-", sub_name[10] = "";
    strcat(name, g_product_Id);
    if (BLE_Mesh_checkNodeProvisioned() == false) sprintf(sub_name, "-M2");
    else sprintf(sub_name, "-%d", info_provision.element[SERVER]);
    strncat(name, sub_name, strlen(sub_name));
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
bool BLE_Mesh_checkNodeProvisioned()
{
    if ((info_provision.element[SERVER] != 0) && (info_provision.element[CLIENT] != 0)) return true;
    else return false;
}

/*******************************************************************************
 * Ble Mesh Process Messagge Level
 ******************************************************************************/
void BLE_Mesh_proc_level_set(uint8_t tid, int16_t level, uint16_t src_adr)
{
    if (info_active.checkBleMesh && BLE_Mesh_checkNodeProvisioned())
    {
        switch (tid)
        {
            case TID_UP_SENSOR_DETECT:
                if (src_adr == ADR_CAM_BIEN) 
                {
                    if (level == 0) lockVoice_sensorDetect = true;
                    else if (level == 1) lockVoice_sensorDetect = false;
                    log_warning("State Human Detect: %s", level == 1 ? "Yes" : "No");
                    check_stateAliveSensorDetect = 0;
                }
                break;
            case TID_CP_STATE_EW3:
                if ((ADR_MOBILE == ADR_MOBILE) && (level == CMD_MOBILE_CHECK_ALIVE_EW3))
                {
                    BLE_Mesh_srv_send_level_status_to_mobile(TID_CP_STATE_EW3, CMD_MOBILE_CHECK_ALIVE_EW3, 1);
                }
                break;
            default:
                log_error("TID Invalid");
                break;
        }
    }
}

/*******************************************************************************
 * Ble Mesh Process Messagge User Smarthiz
 ******************************************************************************/
void BLE_Mesh_proc_user_set(char *data, uint16_t len, bt_mesh_msg_ctx ctx)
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
		}

        cJSON_Delete(bleMeshData);
    }
}

/***********************************************/