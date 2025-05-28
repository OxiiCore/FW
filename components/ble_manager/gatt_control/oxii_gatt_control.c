/**
 * @file oxii_gatt_config.c
 * @brief GATT configuration for the device
 * @author Diep Ha
 * @date 2025-05-07
 */
#include <string.h>

#include "esp_log.h"
#include "oxii_gatt_control.h"
#include "../include/oxii_ble_config.h"


/* Private variables ---------------------------------------------------------*/
static const char *TAG = "OXII_GATT_CONTROL";

static gatts_profile_inst_t control_gatt_profile;
static uint8_t control_list[300];
static esp_attr_value_t control_list_char_val = {.attr_max_len = 300,
                                              .attr_len = 300,
                                              .attr_value = control_list};

/* Private functions ---------------------------------------------------------*/
void oxii_gatt_control_callback(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if,
                               esp_ble_gatts_cb_param_t *param)
{
    switch (event) {
        case ESP_GATTS_REG_EVT:     // Khi đăng ký gatt profile thành công, sẽ đi cấu hình service
            ESP_LOGI(TAG, "ESP_GATTS_REG_EVT, gatts_if %d\n", gatts_if);
            control_gatt_profile.gatts_if = gatts_if;
            control_gatt_profile.service_id.is_primary = true;
            control_gatt_profile.service_id.id.inst_id = 0x00;
            control_gatt_profile.service_id.id.uuid.len = ESP_UUID_LEN_16;
            control_gatt_profile.service_id.id.uuid.uuid.uuid16 = OXII_BLE_GATT_SERVICE_UUID_CONTROL;
            // Create service
            esp_ble_gatts_create_service(gatts_if, &control_gatt_profile.service_id, 8);
            break;

        case ESP_GATTS_CREATE_EVT: // Khi tạo service thành công, sẽ đi cấu hình characteristic
            ESP_LOGI(TAG, "CREATE_SERVICE_EVT, status %d, service_handle %d\n", 
                     param->create.status, param->create.service_handle);
            control_gatt_profile.service_handle = param->create.service_handle;
            
            // Add SSID list characteristic (chars[0])
            control_gatt_profile.chars[0].char_uuid.len = ESP_UUID_LEN_16;
            control_gatt_profile.chars[0].char_uuid.uuid.uuid16 = OXII_BLE_GATT_CHAR_UUID_CONTROL_LIST;
            
            esp_attr_control_t cmd_attr_control;
            cmd_attr_control.auto_rsp = ESP_GATT_AUTO_RSP;
            esp_ble_gatts_add_char(control_gatt_profile.service_handle,
                                   &control_gatt_profile.chars[0].char_uuid,
                                   ESP_GATT_PERM_READ,
                                   ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
                                   &control_list_char_val, &cmd_attr_control);
            break;

        case ESP_GATTS_ADD_CHAR_EVT:    // Khi thêm characteristic thành công, mới được start service và cấu hình quảng bá
            ESP_LOGI(TAG, "ESP_GATTS_ADD_CHAR_EVT\n");
            if (param->add_char.char_uuid.uuid.uuid16 == OXII_BLE_GATT_CHAR_UUID_CONTROL_LIST) {
                // Store characteristic handle for SSID list (chars[0])
                control_gatt_profile.chars[0].char_handle = param->add_char.attr_handle;
                
                // Add SSID list length characteristic (chars[1])
                control_gatt_profile.chars[1].char_uuid.len = ESP_UUID_LEN_16;
                control_gatt_profile.chars[1].char_uuid.uuid.uuid16 = OXII_BLE_GATT_CHAR_UUID_CONTROL_CMD;
                
                uint8_t cmd_str[50] = "no data";
                esp_attr_value_t cmd_char_val = {
                    .attr_max_len = 50,
                    .attr_len = 50,
                    .attr_value = cmd_str,
                };
                esp_ble_gatts_add_char(control_gatt_profile.service_handle,
                                       &control_gatt_profile.chars[1].char_uuid,
                                       ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                                       ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE_NR | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
                                       &cmd_char_val, NULL);
            } else if (param->add_char.char_uuid.uuid.uuid16 == OXII_BLE_GATT_CHAR_UUID_CONTROL_CMD) {
                control_gatt_profile.chars[1].char_handle = param->add_char.attr_handle;
                esp_ble_gatts_start_service(control_gatt_profile.service_handle);
            }
            break;

        case ESP_GATTS_READ_EVT:
            ESP_LOGI(TAG, "ESP_GATTS_READ_EVT\n");
            break;

        case ESP_GATTS_WRITE_EVT:
            break;

        case ESP_GATTS_CONNECT_EVT: // Khi client (mobile app) kết nối với device
            // Cập nhật thông số kết nối
            control_gatt_profile.conn_id = param->connect.conn_id;
            break;

        default:
            break;
    }
} 
