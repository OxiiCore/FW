#pragma once

#include "esp_ble_mesh_defs.h"

#ifdef __cplusplus
extern "C" {
#endif


/* Company ID */
#define CID_SMARTHIZ                0x2310

/* OXII MESH Model IDs */
#define OXII_MESH_MODEL_ID_SERVER   0x0100
#define OXII_MESH_MODEL_ID_CLIENT   0x0101

#define OXII_MESH_SEND_TTL          2
#define OXII_MESH_MAX_MSG_SIZE      50

#define OXII_MESH_GATEWAY_G_ADDR(g_addr)   ((0xC000) + (g_addr))
// OXII MESH Model Opcodes
// Op code chia thành 2 mã chính:
// Op code Raw data -> những data không được nén, sử dụng ngay
// Op code Pack data -> data đã được nén, cần giải mã
// Định dạng của Raw data: [TID][data], tùy theo TID mà parse data theo cách nào
#define OXII_MESH_MODEL_OP_RAW_SET           ESP_BLE_MESH_MODEL_OP_3(0x00, CID_SMARTHIZ)
#define OXII_MESH_MODEL_OP_RAW_SET_UNACK     ESP_BLE_MESH_MODEL_OP_3(0x01, CID_SMARTHIZ)
#define OXII_MESH_MODEL_OP_RAW_GET           ESP_BLE_MESH_MODEL_OP_3(0x02, CID_SMARTHIZ)

#define OXII_MESH_MODEL_OP_MPACK_SET         ESP_BLE_MESH_MODEL_OP_3(0x03, CID_SMARTHIZ)
#define OXII_MESH_MODEL_OP_MPACK_SET_UNACK   ESP_BLE_MESH_MODEL_OP_3(0x04, CID_SMARTHIZ)
#define OXII_MESH_MODEL_OP_MPACK_GET         ESP_BLE_MESH_MODEL_OP_3(0x05, CID_SMARTHIZ)

#define OXII_MESH_MODEL_OP_STATUS            ESP_BLE_MESH_MODEL_OP_3(0x06, CID_SMARTHIZ)

// CP: là command control, được gửi tới node đích để thực hiện lệnh
// UP: là command cập nhập, gửi tới node đích để báo trạng thái
typedef enum
{
    MESH_BTN_ACT_UPDATE = 0,
    MESH_BTN_ACT_CONTROL,
} oxii_mesh_btn_action_t;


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
} oxii_mesh_tid_t;


#ifdef __cplusplus
}
#endif /* __cplusplus */
