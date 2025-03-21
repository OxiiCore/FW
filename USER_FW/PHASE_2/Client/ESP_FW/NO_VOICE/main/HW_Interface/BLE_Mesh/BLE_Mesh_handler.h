/**
 ******************************************************************************
 * @file    BLE_Mesh_handler.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __BLE_MESH_HANDLER_H
#define __BLE_MESH_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "esp_ble_mesh_defs.h"
#include "esp_ble_mesh_common_api.h"
#include "esp_ble_mesh_networking_api.h"
#include "esp_ble_mesh_provisioning_api.h"
#include "esp_ble_mesh_config_model_api.h"
#include "esp_ble_mesh_generic_model_api.h"
#include "esp_ble_mesh_sensor_model_api.h"
#include "esp_ble_mesh_local_data_operation_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported types ------------------------------------------------------------*/
#define MAX_NODE_IN_ONE_MESH_LOCAL  25
#define MAX_LEN_MSG_USER_SMARTHIZ   69

typedef struct
{
    bool checkBleMesh;
    bool bleMesh_bufHardReset;
    bool bleMesh_bufConfigWifi;
} ble_mesh_info_active;

typedef struct
{
    bool state_gateway;         /* State Gateway */
    char netKey_string[34];     /* NetKey Info */
    char appKey_string[34];     /* AppKey Info */
    uint16_t adr_gateway;       /* Address Gateway */
    uint16_t net_idx;           /* NetKey Index */
    uint16_t app_idx;           /* AppKey Index */
    uint16_t element[2];        /* Element Address */
} ble_mesh_info_provision;

typedef struct
{
    bool stateConnectToServer;
    uint8_t countVoteGateway;
    uint8_t rssiNode[MAX_NODE_IN_ONE_MESH_LOCAL];
    uint8_t numberNodeInRoom;
    uint8_t stateNode[MAX_NODE_IN_ONE_MESH_LOCAL];
    uint16_t addressNode[MAX_NODE_IN_ONE_MESH_LOCAL];
} info_gateway_node;

typedef struct
{
    bool stateConnectToGateway;
    uint8_t countPingToGateway;
} info_normal_node;

typedef enum
{
    TID_NONE,                                           /*!< Command don't use */
    TID_CP_BT_ID1 = 1,                                  /*!< Control turn on/off button 1 */
    TID_CP_BT_ID2 = 2,                                  /*!< Control turn on/off button 2 */
    TID_CP_BT_ID3 = 3,                                  /*!< Control turn on/off button 3 */
    TID_CP_BT_ID4 = 4,                                  /*!< Control turn on/off button 4 */
    TID_UP_BT_ID1,                                      /*!< Update state button 1 */
    TID_UP_BT_ID2,                                      /*!< Update state button 2 */
    TID_UP_BT_ID3,                                      /*!< Update state button 3 */
    TID_UP_BT_ID4,                                      /*!< Update state button 4 */
    TID_CP_BT_TURN_ON_OFF_ALL = 9,                      /*!< Control turn on/off all button */
    TID_CP_CHECK_ALIVE = 10,                            /*!< Control check node alive */
    TID_UP_CHECK_ALIVE,                                 /*!< Update check node alive */
    TID_CP_VOTE_GATEWAY = 12,                           /*!< Control vote gateway */
    TID_UP_VOTE_GATEWAY,                                /*!< Update vote gateway */
    TID_CP_SET_GATEWAY = 14,                            /*!< Control set gateway */
    TID_UP_SET_GATEWAY,                                 /*!< Reserves */
    TID_CP_LOCK_TOUCH = 16,                             /*!< Control lock/unlock touch */
    TID_UP_LOCK_TOUCH,                                  /*!< Update lock/unlock touch */
    TID_CP_STATE_MODE = 18,                             /*!< Control set state mode: recover state, alway on, alway off */
    TID_UP_STATE_MODE,                                  /*!< Update state mode: recover state, alway on, alway off */
    TID_CP_RESET_DEVICE = 20,                           /*!< Control reset device */
    TID_UP_RESET_DEVICE,                                /*!< Reserves */
    // TID_CP_CALL_SWITCH = 22,                            /*!< Control call switch */
    // TID_UP_CALL_SWITCH,                                 /*!< Reserves */
    TID_CP_WIFI_REPEATER = 24,                          /*!< Control turn on/off wifi repeater */
    TID_UP_WIFI_REPEATER,                               /*!< Update turn on/off wifi repeater */
    TID_CP_SMART_REPEATER = 26,                         /*!< Control turn on/off smart repeater */
    TID_UP_SMART_REPEATER,                              /*!< Update turn on/off smart repeater */
    TID_CP_REMOVE_USER = 28,                            /*!< Control remove user account */
    TID_UP_REMOVE_USER,                                 /*!< Reserves */
    TID_CP_F_ICON_ENABLE = 30,                          /*!< Control turn on/off led icon */
    TID_UP_F_ICON_ENABLE,                               /*!< Update turn on/off led icon */
    TID_CP_WIFI_WAKE_UP = 32,                           /*!< Control wifi wake up */
    TID_UP_WIFI_WAKE_UP,                                /*!< Reserves */
    TID_CP_ACTIVE_DEVICE = 34,                          /*!< Control set active device */
    TID_UP_ACTIVE_DEVICE,                               /*!< Update state active device */
    TID_CP_POWER_SWITCH = 36,                           /*!< Reserves */
    TID_UP_POWER_SWITCH,                                /*!< Update power switch */
    TID_CP_SET_DAILY = 38,                              /*!< Control set power daily */
    TID_UP_SET_DAILY,                                   /*!< Update state power daily */
    TID_CP_GET_POWER_SWITCH = 40,                       /*!< Control get power switch */
    TID_UP_GET_POWER_SWITCH,                            /*!< Reserves */
    TID_CP_IR_SEND_NON_AC = 42,                         /*!< Reserves */
    TID_UP_IR_SEND_NON_AC,                              /*!< Update state ir non-ac */
    TID_CP_IR_SEND_AC = 44,                             /*!< Reserves */
    TID_UP_IR_SEND_AC,                                  /*!< Update state ir ac */
    TID_CP_IR_LOCAL_SETTING = 46,                       /*!< Control delete ir local setting */
    TID_UP_IR_LOCAL_SETTING,                            /*!< Update state ir local setting */
    TID_CP_SET_THRESHOLD = 48,                          /*!< Control set power threshold */
    TID_UP_SET_THRESHOLD,                               /*!< Update set power threshold */
    TID_CP_INFO_THRESHOLD = 50,                         /*!< Reserves */
    TID_UP_INFO_THRESHOLD,                              /*!< Update info threshold */
    TID_CP_SET_SCENARIO = 100,                          /*!< Control set data scenario */
    TID_UP_SET_SCENARIO,                                /*!< Update state data scenario */
    TID_CP_SET_SUB_TASK_SCENARIO = 102,                 /*!< Control set sub scenario */       
    TID_UP_SET_SUB_TASK_SCENARIO,                       /*!< Update state sub scenario */
    TID_CP_START_TASK_SCENARIO = 104,                   /*!< Control set run scenario */   
    TID_UP_START_TASK_SCENARIO,                         /*!< Update state run scenario */
    TID_CP_SET_NO_NUMBER_SCENARIO = 106,                /*!< Control set no number ew */     
    TID_UP_SET_NO_NUMBER_SCENARIO,                      /*!< Update state no number ew */
    TID_CP_SET_STATE_SCENARIO = 108,                    /*!< Control set data node ew */     
    TID_UP_SET_STATE_SCENARIO,                          /*!< Update state data node ew */
    TID_CP_CHECK_ALIVE_EW = 110,                        /*!< Control set alive node ew */ 
    TID_UP_CHECK_ALIVE_EW,                              /*!< Update state alive node ew */
    TID_CP_CHECK_STATE_EW = 112,                        /*!< Control set update all state setting ew */ 
    TID_UP_STATE_RUN_EW = 113,                          /*!< Update state start run scenario current */
    TID_UP_STATE_SCENARIO_EW = 114,                     /*!< Update state periol final scenario current */
    TID_UP_STATE_NODE_EW = 115,                         /*!< Update state alive node current */
    TID_MAX                                             /*!< Max command */
} stateTransactionId;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define ESP_BLE_MESH_MODEL_PUB_DEFINE_SMARTHIZ(_name, _msg_len, _role)          \
    NET_BUF_SIMPLE_DEFINE_STATIC(bt_mesh_pub_msg_##_name, _msg_len);            \
    static esp_ble_mesh_model_pub_t _name = {                                   \
        .msg = &bt_mesh_pub_msg_##_name,                                        \
        .update = (uint32_t)NULL,                                               \
        .dev_role = _role,                                                      \
    }

#define ESP_BLE_MESH_ELEMENT_SMARTHIZ(_loc, _mods, _vnd_mods)                   \
{                                                                               \
    .location         = (_loc),                                                 \
    .sig_model_count  = ARRAY_SIZE(_mods),                                      \
    .vnd_model_count  = ARRAY_SIZE(_vnd_mods),                                  \
    .sig_models       = (_mods),                                                \
    .vnd_models       = (_vnd_mods),                                            \
}

#define ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(_id, _pub, _op, _user_data)             \
{                                                                               \
    .model_id = (_id),                                                          \
    .pub = _pub,                                                                \
    .op = _op,                                                                  \
    .user_data = _user_data,                                                    \
}

#define ESP_BLE_MESH_MODEL_CFG_SRV_SMARTHIZ(srv_data)                           \
        ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(ESP_BLE_MESH_MODEL_ID_CONFIG_SRV, NULL, NULL, srv_data)

#define ESP_BLE_MESH_MODEL_GEN_LEVEL_SRV_SMARTHIZ(srv_pub, srv_data)            \
        ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(ESP_BLE_MESH_MODEL_ID_GEN_LEVEL_SRV, srv_pub, NULL, srv_data)

#define ESP_BLE_MESH_MODEL_GEN_LEVEL_CLI_SMARTHIZ(cli_pub, cli_data)            \
        ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(ESP_BLE_MESH_MODEL_ID_GEN_LEVEL_CLI, cli_pub, NULL, cli_data)

#define BLE_MESH_GATEWAY        "bleMeshGateway"
#define BLE_MESH_LIST_NODE      "bleMeshListNode"
#define BLE_MESH_CONTROL        "bleMeshControl"
#define BLE_MESH_INFO           "bleMeshInfo"
#define BLE_MESH_WIFI_WAKEUP    "bleMeshWifiWakeUp"
#define BLE_MESH_PROVISIONING   "provisioning_mesh"
#define BLE_MESH_MODE           "mode_mesh"

#define CID_SMARTHIZ    0x6789

#define MSG_SEND_TTL    7
#define MSG_TIMEOUT     500     /* equal to 0 indicates that timeout value from menuconfig will be used, default: 4000ms */
#define MSG_SEND_REL    false

#define ALL_TO_NODE     ESP_BLE_MESH_ADDR_ALL_NODES         /* send to all node */
#define ALL_TO_PROXY    ESP_BLE_MESH_ADDR_PROXIES           /* send to all proxies node */
#define ALL_TO_FRIEND   ESP_BLE_MESH_ADDR_FRIENDS           /* send to all friends node */
#define ALL_TO_RELAY    ESP_BLE_MESH_ADDR_RELAYS            /* send to all relays node */

#define MAX_APPKEY_LIST CONFIG_BLE_MESH_MODEL_KEY_COUNT     /* equal to value from menuconfig will be used, default: 3 */
#define MAX_SUB_GROUP   CONFIG_BLE_MESH_MODEL_GROUP_COUNT   /* equal to value from menuconfig will be used, default: 3 */

#define TIME_CHECK_NODE_ALIVE       60000
#define TIME_CHECK_GATEWAY_ALIVE    60000
#define TIME_REPORT_NODE_ALIVE      1500

/* Exported functions ------------------------------------------------------- */
void BLE_Mesh_srv_send_msg_status_lvl_to_mobile(uint8_t tid, int16_t level);
void BLE_Mesh_srv_send_msg_status_user_to_mobile(uint8_t *data, uint16_t len);
void BLE_Mesh_cli_send_msg_set_level_to_node(uint8_t tid, int16_t level, uint16_t node);
void BLE_Mesh_cli_send_msg_user_data_to_node(uint8_t *data, uint16_t len, uint16_t node);
void BLE_Mesh_startControlMode();
void BLE_Mesh_releaseBleMesh();
void BLE_Mesh_PublishMsgLevel(uint8_t tid, int32_t value, uint16_t node);
void BLE_Mesh_PublishInfoProperty(char* property, char* info, uint16_t node);
void BLE_Mesh_PublishWifiWakeUp(uint8_t state, uint16_t node);
void BLE_Mesh_PublishStateProvisioning(char* netKey, char* appKey, bool state);
void BLE_Mesh_PublishDataCommon(char* data, char* property);
void BLE_Mesh_reportComMode();
bool BLE_Mesh_wifiWakeUp();
bool BLE_Mesh_checkNodeProvisioned();
bool BLE_Mesh_checkConditionStopWifi();
void BLE_Mesh_gatewayCheckNodeAlive();
bool BLE_Mesh_checkListNodeGateway();
void BLE_Mesh_procListNodeGateway();
void BLE_Mesh_voteGateway();
uint8_t BLE_Mesh_processVoteGateway();
void BLE_Mesh_setGateway(uint8_t set_node);
void BLE_Mesh_reportStateGateway();
void BLE_Mesh_reportListNode();
void BLE_Mesh_serverSendCmdToNode(uint16_t adr, uint8_t tid, int16_t level);
void BLE_Mesh_nodeSendCmdToGateway(uint8_t tid, int16_t level, char* property);
void BLE_Mesh_nodeSendStringToGateway(char *string, char* property);
void BLE_Mesh_serverControlWifiWakeUp(uint16_t adr);
void BLE_Mesh_processPropertyFromServer(char* info);

/* Functions callback ------------------------------------------------------- */
void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf);
void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf);
void BLE_Mesh_srv_send_msg_status_lvl_to_mobile_EW(uint8_t tid, int16_t level);

#ifdef __cplusplus
}
#endif

#endif /*__BLE_MESH_HANDLER_H*/
