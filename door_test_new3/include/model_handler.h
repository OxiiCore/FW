/*
 * Copyright (c) 2021 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

/**
 * @file
 * @brief Model handler
 */

#ifndef MODEL_HANDLER_H__
#define MODEL_HANDLER_H__

#include <zephyr/bluetooth/mesh.h>


#ifdef __cplusplus
extern "C" {
#endif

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
    TID_CP_VOTE_GATEWAY = 12,                           /*!< Reserves */
    TID_UP_VOTE_GATEWAY,                                /*!< Reserves */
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
    TID_MAX                                             /*!< Max command */
} stateTransactionId;

#define PROPERTY_CODE_STATE_MODE 		"STATE_MODE"

#define PROPERTY_CODE_W_SWITCH   "W_SWITCH"
#define PROPERTY_CODE_LOCK_TOUCH "lock_touch"
#define PROPERTY_CODE_ENERGY "f_pwrSwitch"
#define PROPERTY_CODE_ENERGY_CONFIRM "f_pwrCfSwitch"
#define PROPERTY_CODE_GET_ENERGY "GET_ENERGY"
#define PROPERTY_CODE_ERROR_BLINK "W_ERR_BLINK"
#define PROPERTY_CODE_PWR_CONFIG "pwrConfig"
#define PROPERTY_CODE_WIFI_REPEATER  "wifi_repeater"
#define PROPERTY_CODE_CALL_SWITCH  "locateSwitch"
#define PROPERTY_CODE_ACTIVE_DEVICE  "activeUse"
#define PROPERTY_CODE_CHANGE_WIFI  "wifi_update"
#define PROPERTY_CODE_INFO_WIFI  "wifi_info"

#define PRE_CMD_USE_WIFI "_UWF:"
#define PRE_CMD_KEYPAD_touch "_RST:"
#define PRE_CMD_USER_ID "_AID:"
#define PRE_CMD_LOCATION "_LOI:"
#define PRE_CMD_END "_END:"
#define PRE_CMD_USE_BLE "_UBL:"

#define MAX_PARAM_NUM 10
#define NUM_OF_PRO 2

#define END_OF_BLE_CONTROL_CMD 0x04
#define BEGIN_OF_BLE_CONTROL_CMD 0X01

#define END_OF_CMD 0x04
#define BEGIN_OF_CMD '_'
#define LEN_OF_PRE_CMD 5
#define PARAM_SEPARATE 0x06
#define START_PARAM_CHAR ':'

#define MESH_OFF 0
#define BLE_OFF 0
#define MESH_ON 2
#define BLE_ON 2
#define MESH_DEL 3
#define MESH_RS 10

#define OFF_BUTTON 2
#define ON_BUTTON 1
#define RECOVER 0

const struct bt_mesh_comp *model_handler_init(void);

// int send_data_to_level_server();
int send_data_to_level_server(uint8_t tid, int16_t lvl, uint16_t node);
int send_data_to_level_server_alive(uint8_t tid, int16_t lvl, uint16_t node);
// int send_data_to_level_server( const struct bt_mesh_lvl_set *set, uint8_t tid);

void MSP_touch();
uint8_t app_start_tan(uint8_t mode);
void ble_re_init();
int init_ble_new();
void get_seri_new();

#ifdef __cplusplus
}
#endif

#endif /* MODEL_HANDLER_H__ */



