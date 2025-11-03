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

/* Exported Variables --------------------------------------------------------*/
extern bool s_mobile_join_mesh;
extern bool s_proxy_conect_direct;

/* Exported types ------------------------------------------------------------*/
#define MAX_NODE_IN_ONE_MESH_LOCAL  100
#define MAX_LEN_MSG_USER_SMARTHIZ   46

#define MAX_GROUP_ONE_NODE          10
#define MAX_STATE_CONNECT_MULTI     4
#define MAX_STATE_CONNECT_MS        4

#define ADR_MOBILE                  0x0001

typedef enum
{
    NODE_NONE = 0,
    NODE_GATEWAY = 1,
    NODE_SUB_GATEWAY = 2,
    NODE_NORMAL = 3,
    MAX_STATE_NODE,
} ble_mesh_state_node;

typedef enum
{
    ACTION_NONE = 0,
    ACTION_ADD = 1,
    ACTION_EDIT = 2,
    ACTION_DELETE = 3,
    ACTION_MAX,
} ble_mesh_action_config;

typedef enum
{
    CONFIG_GROUP_NONE = 0,
    CONFIG_GROUP_SUCCESS = 1,
    CONFIG_GROUP_VALIDATE = 2,
    CONFIG_GROUP_DUPLICATE = 3,
    CONFIG_GROUP_UNDUPLICATE = 4,
    CONFIG_GROUP_FULL = 5,
    CONFIG_GROUP_OTHER = 6,
    CONFIG_GROUP_MAX,
} ble_mesh_config_group;

typedef enum
{
    CONN_MUL_NONE = 0,
    CONN_MUL_SUCCESS = 1,
    CONN_MUL_VALIDATE = 2,
    CONN_MUL_INVALID = 3,
    CONN_MUL_OTHER = 4,
    CONN_MUL_MAX,
} ble_mesh_config_connect_multi;

typedef enum
{
    CONN_MS_NONE = 0,
    CONN_MS_SUCCESS = 1,
    CONN_MS_VALIDATE = 2,
    CONN_MS_INVALID = 3,
    CONN_MS_OTHER = 4,
    CONN_MS_MAX,
} ble_mesh_config_connect_master_slave;

typedef enum
{
    SCH_NONE = 0,
    SCH_SUCCESS = 1,
    SCH_VALIDATE = 2,
    SCH_INVALID = 3,
    SCH_OTHER = 4,
    SCH_MAX,
} ble_mesh_config_schedule;

typedef enum
{
    SCH_TYPE_NONE = 0,
    SCH_TYPE_NO_REPEAT = 1,
    SCH_TYPE_ALWAY = 2,
    SCH_TYPE_CONDITION = 3,
    SCH_TYPE_MAX,
} ble_mesh_type_schedule;

typedef struct
{
    bool checkBleMesh;
    bool bleMesh_bufHardReset;
    bool bleMesh_bufConfigWifi;
} ble_mesh_info_active;

typedef struct
{
    char netKey_string[34];     /* NetKey Info */
    char appKey_string[34];     /* AppKey Info */
    uint8_t state_gateway;      /* State Gateway */
    uint16_t adr_gateway;       /* Address Gateway */
    uint16_t net_idx;           /* NetKey Index */
    uint16_t app_idx;           /* AppKey Index */
    uint16_t element[2];        /* Element Address */
} ble_mesh_info_provision;

typedef struct
{
    uint8_t count_disconnect;
    uint8_t ttl_node;
    uint8_t rssi_node;
    uint8_t type_node;
    uint8_t mqtt_node;
    uint16_t unicast_node;
} info_gateway_one_node;

typedef struct
{
    bool state_connect;
    uint8_t total_node;
    info_gateway_one_node state_common[MAX_NODE_IN_ONE_MESH_LOCAL];
} info_gateway_node;

typedef struct
{
    bool state_connect;
    uint8_t count_connect;
} info_normal_node;

typedef struct
{
    uint8_t lid[4];
    uint16_t group;
} ble_mesh_info_group;

typedef struct
{
    bool state;
    uint16_t key;
} ble_mesh_connect_multi;

typedef struct
{
    bool state;
    bool master;
    uint16_t key;
} ble_mesh_connect_master_slave;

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
    TID_CP_BT_TOUCH = 12,                               /*!< Control button touch */
    TID_UP_BT_TOUCH,                                    /*!< Update button touch * */
    TID_CP_SET_GATEWAY = 14,                            /*!< Reserves */
    TID_UP_SET_GATEWAY,                                 /*!< Reserves */
    TID_CP_LOCK_TOUCH = 16,                             /*!< Control lock/unlock touch */
    TID_UP_LOCK_TOUCH,                                  /*!< Update lock/unlock touch */
    TID_CP_STATE_MODE = 18,                             /*!< Control set state mode: recover state, alway on, alway off */
    TID_UP_STATE_MODE,                                  /*!< Update state mode: recover state, alway on, alway off */
    TID_CP_RESET_DEVICE = 20,                           /*!< Control reset device */
    TID_UP_RESET_DEVICE,                                /*!< Reserves */
    TID_CP_BT_SUM = 22,                                 /*!< Control turn on/off button sumary */
    TID_UP_BT_SUM,                                      /*!< Update state on/off button sumary */
    TID_CP_WIFI_REPEATER = 24,                          /*!< Reserves */
    TID_UP_WIFI_REPEATER,                               /*!< Reserves */
    TID_CP_SMART_REPEATER = 26,                         /*!< Reserves */
    TID_UP_SMART_REPEATER,                              /*!< Reserves */
    TID_CP_REMOVE_USER = 28,                            /*!< Control remove user account */
    TID_UP_REMOVE_USER,                                 /*!< Reserves */
    TID_CP_F_ICON_ENABLE = 30,                          /*!< Reserves */
    TID_UP_F_ICON_ENABLE,                               /*!< Reserves */
    TID_CP_WIFI_WAKE_UP = 32,                           /*!< Control wifi wake up */
    TID_UP_WIFI_WAKE_UP,                                /*!< Reserves */
    TID_CP_ACTIVE_DEVICE = 34,                          /*!< Control set active device */
    TID_UP_ACTIVE_DEVICE,                               /*!< Update state active device */
    TID_CP_POWER_SWITCH = 36,                           /*!< Reserves */
    TID_UP_POWER_SWITCH,                                /*!< Reserves */
    TID_CP_SET_DAILY = 38,                              /*!< Reserves */
    TID_UP_SET_DAILY,                                   /*!< Reserves */
    TID_CP_GET_POWER_SWITCH = 40,                       /*!< Reserves */
    TID_UP_GET_POWER_SWITCH,                            /*!< Reserves */
    TID_CP_IR_SEND_NON_AC = 42,                         /*!< Control set ir non-ac */
    TID_UP_IR_SEND_NON_AC,                              /*!< Update state ir non-ac */
    TID_CP_IR_SEND_AC = 44,                             /*!< Control set ir ac */
    TID_UP_IR_SEND_AC,                                  /*!< Update state ir ac */
    TID_CP_IR_LOCAL_SETTING = 46,                       /*!< Reserves */
    TID_UP_IR_LOCAL_SETTING,                            /*!< Reserves */
    TID_CP_SET_THRESHOLD = 48,                          /*!< Reserves */
    TID_UP_SET_THRESHOLD,                               /*!< Reserves */
    TID_CP_INFO_THRESHOLD = 50,                         /*!< Reserves */
    TID_UP_INFO_THRESHOLD,                              /*!< Reserves */
    TID_CP_SET_MODE_MESH = 52,                          /*!< Reserves */
    TID_UP_SET_MODE_MESH,                               /*!< Reserves */
    TID_CP_SET_PROXY = 54,                              /*!< Reserves */
    TID_UP_STATE_PROXY,                                 /*!< Update state proxy ble mesh */
    TID_CP_ALL_STATE_1W = 56,                           /*!< Reserves */
    TID_UP_ALL_STATE_1W,                                /*!< Update all state switch one wire */
    TID_CP_SET_SCHEDULE = 58,                           /*!< Reserves */
    TID_UP_SET_SCHEDULE,                                /*!< Reserves */
    TID_CP_CONFIG_WIFI = 60,                            /*!< Control set config wifi */
    TID_UP_CONFIG_WIFI,                                 /*!< Update state config wifi */
    TID_CP_F_VOICE_SETTING = 62,                        /*!< Control set voice setting */
    TID_UP_F_VOICE_SETTING,                             /*!< Update state voice setting */
    TID_CP_CONTROL_LABEL = 64,                          /*!< Control set label setting */
    TID_UP_CONTROL_LABEL,                               /*!< Reserves */
    TID_CP_CONFIG_GROUP = 66,                           /*!< Control set config group */
    TID_UP_CONFIG_GROUP,                                /*!< Update state config group */
    TID_CP_CONTROL_GROUP = 68,                          /*!< Control set state group */
    TID_UP_CONTROL_GROUP,                               /*!< Reserves */
    TID_CP_CONFIG_CONNECT_MULTI = 70,                   /*!< Control set config connect multi */
    TID_UP_CONFIG_CONNECT_MULTI,                        /*!< Update state config connect multi */
    TID_CP_CONTROL_CONNECT_MULTI = 72,                  /*!< Control set connect multi */
    TID_UP_CONTROL_CONNECT_MULTI,                       /*!< Reserves */
    TID_CP_CONFIG_SCHEDULE = 74,                        /*!< Control set config schedule mesh */
    TID_UP_CONFIG_SCHEDULE,                             /*!< Update state config schedule mesh */
    TID_CP_TIMESTAMP = 76,                              /*!< Control get timestamp ble mesh */
    TID_UP_TIMESTAMP,                                   /*!< Update timestamp ble mesh */
    TID_CP_MOBILE_CHECK_ALIVE = 78,                     /*!< Control mobile check node alive */
    TID_UP_MOBILE_CHECK_ALIVE,                          /*!< Update mobile check node alive */
    TID_CP_CONFIG_CONNECT_MASTER_SLAVE = 80,            /*!< Control set config connect master slave */
    TID_UP_CONFIG_CONNECT_MASTER_SLAVE,                 /*!< Update state config connect master slave */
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

// Operations arrays for BLE Mesh models (defined in BLE_Mesh_handler.cpp)
// Config Server does NOT need operations array - ESP-IDF sets it automatically
// extern esp_ble_mesh_model_op_t config_srv_op[];  // NOT NEEDED for Config Server
extern esp_ble_mesh_model_op_t gen_level_srv_op[];
extern esp_ble_mesh_model_op_t gen_level_cli_op[];

#define ESP_BLE_MESH_MODEL_CFG_SRV_SMARTHIZ(srv_data)                           \
        ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(ESP_BLE_MESH_MODEL_ID_CONFIG_SRV, NULL, NULL, srv_data)

#define ESP_BLE_MESH_MODEL_GEN_LEVEL_SRV_SMARTHIZ(srv_pub, srv_data)            \
        ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(ESP_BLE_MESH_MODEL_ID_GEN_LEVEL_SRV, srv_pub, gen_level_srv_op, srv_data)

#define ESP_BLE_MESH_MODEL_GEN_LEVEL_CLI_SMARTHIZ(cli_pub, cli_data)            \
        ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(ESP_BLE_MESH_MODEL_ID_GEN_LEVEL_CLI, cli_pub, gen_level_cli_op, cli_data)

#define UNICAST_ADDRESS_VALID_SMARTHIZ(adr)         ((adr) > 0x0001 && (adr) < 0x8000)
#define BUTTON_VALID_SMARTHIZ(bt)                   ((bt) >= 1 && (bt) <= 4)
#define INDEX_SCHEDULE_VALID_SMARTHIZ(idx)          ((idx) >= 1 && (idx) <= 10)
#define INDEX_MASTER_SLAVE_VALID_SMARTHIZ(idx)      ((idx) == 0 || (idx) == 1)

#define BLE_MESH_MODE                   "mode_mesh"

#define BLE_MESH_GATEWAY                "bleMeshGateway"
#define BLE_MESH_SET_GATEWAY            "bleMeshSetGateway"
#define BLE_MESH_LIST_NODE              "bleMeshListNode"
#define BLE_MESH_GET_LIST_NODE          "bleMeshGetListNode"

#define BLE_MESH_CONTROL                "bleMeshControl"
#define BLE_MESH_INFO                   "bleMeshInfo"
#define BLE_MESH_WIFI_WAKEUP            "bleMeshWifiWakeUp"

#define BLE_MESH_PROVISIONING           "provisioning_mesh"
#define BLE_MESH_HARD_RESET             "bleMeshHardReset"
#define BLE_MESH_CONFIG_GROUP           "bleMesh_configGroup"
#define BLE_MESH_GROUP                  "group_bleMesh"
#define BLE_MESH_LABEL                  "bleMeshLabel"
#define BLE_MESH_CONNECT_MULTI          "bleMesh_connectMulti"
#define BLE_MESH_CONNECT_MASTER_SLAVE   "bleMesh_connectMasterSlave"

#define BLE_MESH_F_JOBCURRENT           "ble_mesh_f_cronjob_current"
#define BLE_MESH_F_CRONJOB_SETTING      "ble_mesh_f_cronjob_setting"

#define CID_SMARTHIZ                    0x6789

#define MSG_SEND_TTL                    4
#define MSG_TIMEOUT                     0
#define MSG_SEND_REL                    false
#define MSG_RSSI_THRESHOLD_REL          80

#define ALL_TO_NODE                     0xFFFF

#define MAX_APPKEY_LIST                 CONFIG_BLE_MESH_MODEL_KEY_COUNT
#define MAX_SUB_GROUP                   CONFIG_BLE_MESH_MODEL_GROUP_COUNT

#define TIME_CHECK_NODE_ALIVE           (45000)
#define TIME_REPORT_NODE_ALIVE          (4000)
#define TIME_CHECK_GATEWAY_ALIVE        (TIME_CHECK_NODE_ALIVE + TIME_REPORT_NODE_ALIVE)
#define COUNT_DISCONNECT_GATEWAY        (4)
#define MAX_COUNT_RESET_NODE_GATEWAY    (960)

/* Exported variables ------------------------------------------------------- */
extern info_gateway_node gateway_node, gateway_node_old;
extern info_normal_node normal_node;

/* Exported functions ------------------------------------------------------- */
void BLE_Mesh_nodeSendCmdToNode(uint16_t adr, uint8_t tid, int16_t level, uint8_t repeat);
void BLE_Mesh_gatewaySendCmdToNode(uint16_t adr, uint8_t tid, int16_t level, uint8_t repeat);
void BLE_Mesh_nodeSendCmdToGateway(uint8_t tid, int16_t level, uint8_t repeat);
void BLE_Mesh_nodeSendStringToNode(char *string, uint16_t str_len, uint16_t adr, uint8_t repeat);
void BLE_Mesh_gatewaySendStringToNode(char *string, uint16_t str_len, uint16_t adr, uint8_t repeat);
void BLE_Mesh_nodeSendStringToGateway(char *string, uint16_t str_len, uint8_t repeat);
void BLE_Mesh_nodeSendArrayToNode(uint8_t *array, uint16_t len, uint16_t adr, uint8_t repeat);
void BLE_Mesh_gatewaySendArrayToNode(uint8_t *array, uint16_t len, uint16_t adr, uint8_t repeat);
void BLE_Mesh_nodeSendArrayToGateway(uint8_t *array, uint16_t len, uint8_t repeat);
void BLE_Mesh_nodeSendCmdToMobile(uint8_t tid, int16_t level, uint8_t repeat);
void BLE_Mesh_nodeSendStringToMobile(char *string, uint16_t str_len, uint8_t repeat);
void BLE_Mesh_nodeSendArrayToMobile(uint8_t *array, uint16_t len, uint8_t repeat);

void BLE_Mesh_receiveStatusCheckAlive(uint8_t *array, uint16_t len, uint16_t adr);
void BLE_Mesh_sendStatusCheckAliveToMobile(uint8_t count);
void BLE_Mesh_sendOnOffSet(uint8_t tid, uint8_t state, uint16_t adr);
void BLE_Mesh_sendOnOffUpdate(uint8_t tid, uint8_t state, uint16_t adr);
void BLE_Mesh_sendOnOffSetUnack(uint8_t tid, uint8_t state, uint16_t adr);
void BLE_Mesh_sendTimestampToAllMesh();
void BLE_Mesh_sendTimestampToNode(uint16_t node);

void BLE_Mesh_notificationStatusProxy(uint8_t state);
void BLE_Mesh_serverControlWifiWakeUp(uint16_t adr);
// void BLE_Mesh_setOnOffUnackToGroup(uint8_t tid, uint8_t state, uint16_t group); // Deprecated - use array-based approach
void BLE_Mesh_nodeSendStateConnectMulti(uint8_t state, uint16_t key);

void BLE_Mesh_bluetoothInit();
void BLE_Mesh_setDeviceUuid(uint8_t *dev_uuid);
void BLE_Mesh_initModel();
void BLE_Mesh_init();
void BLE_Mesh_start();
void BLE_Mesh_startControlMode();
void BLE_Mesh_releaseBleMesh();

void BLE_Mesh_reportAllSetting();
void BLE_Mesh_reportStatusSetNode(uint8_t state);
void BLE_Mesh_reportStatusHardReset(uint8_t timeout);
void BLE_Mesh_reportStateWakeUp(uint8_t state, uint16_t node);
void BLE_Mesh_reportStateProvisioning(char* netKey, char* appKey, bool state);
void BLE_Mesh_reportStatusConfigGroup(uint8_t act, uint16_t group, uint8_t status, char *detail, uint16_t node);
void BLE_Mesh_reportStatusConfigConnectMulti(uint8_t act, uint16_t key, uint8_t status, uint16_t node);
void BLE_Mesh_reportStatusConfigConnectMasterSlave(uint8_t act, bool ms, uint16_t key, uint8_t status, uint16_t node);
void BLE_Mesh_reportStatusConfigSchedule(uint8_t act, uint8_t index, uint8_t status, uint16_t node);
void BLE_Mesh_reportStatusGroup(uint16_t group, int8_t status);

bool BLE_Mesh_wifiWakeUp();
bool BLE_Mesh_checkNodeProvisioned();
bool BLE_Mesh_checkConditionStopWifi();
void BLE_Mesh_gatewayCheckNodeAlive();
void BLE_Mesh_gatewayWriteNewListNode();
bool BLE_Mesh_removeStaleNodes(uint32_t threshold_ms);
void BLE_Mesh_gatewayResetListNode();
void BLE_Mesh_printListNode();
// Đánh dấu tất cả node hiện có là vừa được thấy (last_seen = now)
void BLE_Mesh_markAllNodesSeenNow();
bool BLE_Mesh_checkListNode();
void BLE_Mesh_reportListNode();
void BLE_Mesh_reportListNodeOld();
void BLE_Mesh_resetListNodeGateway();

void BLE_Mesh_processCommandFromServer(uint8_t tid, uint16_t value, uint16_t node);
void BLE_Mesh_processPropertyFromServer(char* info);

/* Functions callback ------------------------------------------------------- */
void BLE_Mesh_generic_on_off_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode);
void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode);
void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode);
void BLE_Mesh_smarthiz_special_cb(uint8_t *data, uint16_t dataLen);

#ifdef __cplusplus
}
#endif

#endif /*__BLE_MESH_HANDLER_H*/
