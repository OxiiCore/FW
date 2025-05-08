/**
 * @file oxii_gatt_control.h
 * @brief GATT control service
 * @author Diep Ha
 * @date 2025-05-05
 * 
 * Chứa mọi cấu hình và điều khiển cho GATT profile điều khiển:
 * - Điều khiển bật / tắt của chỉnh nó
 * - Điều khiển bật / tắt các node khác trong mạng BLE mesh
 */
#pragma once

#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_defs.h"
#include "esp_bt_main.h"
#include "esp_gatt_common_api.h"
#include "esp_event.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OXII_BLE_GATT_PROFILE_CONTROL           1

#define OXII_BLE_GATT_SERVICE_UUID_CONTROL      0x12AC
#define OXII_BLE_GATT_CHAR_UUID_CONTROL_LIST    0xAC01
#define OXII_BLE_GATT_CHAR_UUID_CONTROL_CMD     0xAC02

ESP_EVENT_DECLARE_BASE(OXII_GATT_CONTROL_CMD_EVENTS);

/**
 * @brief Enum defining the possible commands for the BLE characteristic
 */
// typedef enum {
//     OXII_GATT_CFG_CMD_EVT_UNKNOWN = 0,
//     OXII_GATT_CFG_CMD_EVT_SET_WIFI,
//     OXII_GATT_CFG_CMD_EVT_SET_GATEWAY,
//     OXII_GATT_CFG_CMD_EVT_SET_USER_ID,   
//     OXII_GATT_CFG_CMD_EVT_SET_END,
//     OXII_GATT_CFG_CMD_EVT_HARD_RESET,
// } oxii_gatt_config_cmd_evt_t;

// typedef struct {
//     char data1[32];
//     char data2[32];
// } oxii_gatt_config_evt_data_t;

void oxii_gatt_control_init(esp_event_loop_handle_t evt_loop);
void oxii_gatt_control_callback(esp_gatts_cb_event_t event, 
                               esp_gatt_if_t gatts_if,
                               esp_ble_gatts_cb_param_t *param);

// Send response to mobile app
// void oxii_gatt_config_cmd_response(char *response);


// void oxii_gatt_config_update_wifi_list(char *ssid, uint16_t actual_size);

#ifdef __cplusplus
}
#endif