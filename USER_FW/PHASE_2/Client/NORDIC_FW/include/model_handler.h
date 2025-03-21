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
    TID_CP_CALL_SWITCH = 22,                            /*!< Control call switch */
    TID_UP_CALL_SWITCH,                                 /*!< Reserves */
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
#define PRE_CMD_HARD_RESET "_RST:"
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

const struct bt_mesh_comp *model_handler_init(void);

// int send_data_to_level_server();
int send_data_to_level_server(uint8_t tid, int16_t lvl, uint16_t node);
// int send_data_to_level_server( const struct bt_mesh_lvl_set *set, uint8_t tid);
void MSP_touch();

#ifdef __cplusplus
}
#endif

#endif /* MODEL_HANDLER_H__ */



