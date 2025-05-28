/**
 * @file oxii_gatt_config.h
 * @brief GATT configuration service
 * @author Diep Ha
 * @date 2025-05-05
 * 
 * Chứa mọi cấu hình và điều khiển cho GATT profile cấu hình:
 * - Cấu hình wifi
 * - Cấu hình gateway
 * - Cấu hình user id
 * - Cấu hình end
 * - Cấu hình hard reset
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

void oxii_gatt_control_callback(esp_gatts_cb_event_t event, 
                               esp_gatt_if_t gatts_if,
                               esp_ble_gatts_cb_param_t *param);


#ifdef __cplusplus
}
#endif