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

#define OXII_BLE_GATT_PROFILE_CONFIG            0

#define OXII_BLE_GATT_SERVICE_UUID_CFG_WIFI     0x12AB
#define OXII_BLE_GATT_CHAR_UUID_WIFI_SSID_LIST  0xAB01
#define OXII_BLE_GATT_CHAR_UUID_CMD             0xAB02

#define OXII_BLE_GATT_NUMBER_HANDLE     8   // 1*2 service + 2*2 characteristic + 2 descriptor = 8 handles

// Command use to communicate with mobile app
// The first character of the command is '_'
#define OXII_BLE_CMD_CFG_WIFI_PRE                 "UWF" // "_UWF:{ssid}0x06{pwd}"
#define OXII_BLE_CMD_CFG_GATEWAY_PRE              "SGW" // _SGW:1,0♦
#define OXII_BLE_CMD_CFG_USER_ID_PRE              "AID"
#define OXII_BLE_CMD_CFG_END_PRE                  "END"
// 72040BEB07E903000000
// Byte1: 0x72 - button 111 101
// byte2: 0x04 - hw_ver
// byte3-4: 0x0BEB -  fw_ver
// byte5-6 0x07E9 - common_ver
// byte7:0x03  model
// byte8-10: 000000 h_warranty
#define OXII_BLE_CMD_CFG_GET_INFO                 "INFOR"   // "_INFOR:OK" - App yêu cầu gủi thông tin thiết bị
#define OXII_BLE_CMD_CFG_CONFIRM_RST_PRE          "RST" // mobile xóa thiết bị trên back-end

#define OXII_BLE_CMD_RESP_WIFI_OK                 "Wifi_OK"
#define OXII_BLE_CMD_RESP_WIFI_FALSE              "Wifi_FALSE"
#define OXII_BLE_CMD_RESP_RESET_OK                "Reset_OK"
#define OXII_BLE_CMD_RESP_RESET_FALSE             "Reset_FALSE"
#define OXII_BLE_CMD_RESP_USER_OK                 "User_OK"
#define OXII_BLE_CMD_RESP_USER_EXIST              "User_EXIST"
#define OXII_BLE_CMD_RESP_USER_FALSE              "User_FALSE"
#define OXII_BLE_CMD_RESP_GATEWAY_OK              "Gateway_OK"
#define OXII_BLE_CMD_RESP_GATEWAY_FALSE           "Gateway_FALSE"

ESP_EVENT_DECLARE_BASE(OXII_GATT_CFG_CMD_EVENTS);
/**
 * @brief Enum defining the possible commands for the BLE characteristic
 */
typedef enum {
    OXII_GATT_CFG_CMD_EVT_UNKNOWN = 0,
    OXII_GATT_CFG_CMD_EVT_SET_WIFI,
    OXII_GATT_CFG_CMD_EVT_SET_GATEWAY,
    OXII_GATT_CFG_CMD_EVT_SET_USER_ID,   
    OXII_GATT_CFG_CMD_EVT_SET_END,
    OXII_GATT_CFG_CMD_EVT_RESET_DONE,
    OXII_GATT_CFG_CMD_EVT_GET_INFO,
} oxii_gatt_config_cmd_evt_t;

typedef struct {
    char data1[32];
    char data2[32];
} oxii_gatt_config_evt_data_t;

void oxii_gatt_config_init(esp_event_loop_handle_t evt_loop);
void oxii_gatt_config_callback(esp_gatts_cb_event_t event, 
                               esp_gatt_if_t gatts_if,
                               esp_ble_gatts_cb_param_t *param);

// Send response to mobile app
void oxii_gatt_config_cmd_response(char *response);


void oxii_gatt_config_update_wifi_list(char *ssid, uint16_t actual_size);

#ifdef __cplusplus
}
#endif