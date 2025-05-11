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
// static const char *TAG = "OXII_GATT_CONTROL";

static esp_event_loop_handle_t event_loop;

ESP_EVENT_DEFINE_BASE(OXII_GATT_CONTROL_CMD_EVENTS);

static gatts_profile_inst_t config_gatt_profile;
// static char ble_gatt_data[60] = {'\0'};
// static uint8_t ssid_list[300];
// static esp_attr_value_t ssid_list_char_val = {.attr_max_len = 300,
//                                               .attr_len = 300,
//                                               .attr_value = ssid_list};

/* Private functions ---------------------------------------------------------*/
//static void oxii_ble_data_parse(char *data, oxii_gatt_config_evt_data_t *evt_data);

void oxii_gatt_control_init(esp_event_loop_handle_t evt_loop)
{
    event_loop = evt_loop;
}

void oxii_gatt_control_callback(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if,
                               esp_ble_gatts_cb_param_t *param)
{
    // switch (event) {
    //     case ESP_GATTS_REG_EVT:     // Khi đăng ký gatt profile thành công, sẽ đi cấu hình service
    //         ESP_LOGW(TAG, "ESP_GATTS_REG_EVT, gatts_if %d\n", gatts_if);
    //         config_gatt_profile.gatts_if = gatts_if;
    //         config_gatt_profile.service_id.is_primary = true;
    //         config_gatt_profile.service_id.id.inst_id = 0x00;
    //         config_gatt_profile.service_id.id.uuid.len = ESP_UUID_LEN_16;
    //         config_gatt_profile.service_id.id.uuid.uuid.uuid16 = OXII_BLE_GATT_SERVICE_UUID_CFG_WIFI;
    //         // Create service
    //         esp_ble_gatts_create_service(gatts_if, &config_gatt_profile.service_id, OXII_BLE_GATT_NUMBER_HANDLE);
    //         break;

    //     case ESP_GATTS_CREATE_EVT: // Khi tạo service thành công, sẽ đi cấu hình characteristic
    //         ESP_LOGW(TAG, "CREATE_SERVICE_EVT, status %d, service_handle %d\n", 
    //                  param->create.status, param->create.service_handle);
    //         config_gatt_profile.service_handle = param->create.service_handle;
            
    //         // Add SSID list characteristic (chars[0])
    //         config_gatt_profile.chars[0].char_uuid.len = ESP_UUID_LEN_16;
    //         config_gatt_profile.chars[0].char_uuid.uuid.uuid16 = OXII_BLE_GATT_CHAR_UUID_WIFI_SSID_LIST;
            
    //         esp_attr_control_t cmd_attr_control;
    //         cmd_attr_control.auto_rsp = ESP_GATT_AUTO_RSP;
    //         esp_ble_gatts_add_char(config_gatt_profile.service_handle,
    //                                &config_gatt_profile.chars[0].char_uuid,
    //                                ESP_GATT_PERM_READ,
    //                                ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
    //                                &ssid_list_char_val, &cmd_attr_control);
    //         break;

    //     case ESP_GATTS_ADD_CHAR_EVT:    // Khi thêm characteristic thành công, mới được start service và cấu hình quảng bá
    //         ESP_LOGW(TAG, "ESP_GATTS_ADD_CHAR_EVT\n");
    //         if (param->add_char.char_uuid.uuid.uuid16 == OXII_BLE_GATT_CHAR_UUID_WIFI_SSID_LIST) {
    //             // Store characteristic handle for SSID list (chars[0])
    //             config_gatt_profile.chars[0].char_handle = param->add_char.attr_handle;
                
    //             // Add SSID list length characteristic (chars[1])
    //             config_gatt_profile.chars[1].char_uuid.len = ESP_UUID_LEN_16;
    //             config_gatt_profile.chars[1].char_uuid.uuid.uuid16 = OXII_BLE_GATT_CHAR_UUID_CMD;
                
    //             // Because characteristic is write only, so we need to set auto response
    //             esp_attr_control_t cmd_attr_control;
    //             cmd_attr_control.auto_rsp = ESP_GATT_AUTO_RSP;
    //             uint8_t cmd_str[50] = "no data";
    //             esp_attr_value_t cmd_char_val = {
    //                 .attr_max_len = 50,
    //                 .attr_len = 50,
    //                 .attr_value = cmd_str,
    //             };
    //             esp_ble_gatts_add_char(config_gatt_profile.service_handle,
    //                                    &config_gatt_profile.chars[1].char_uuid,
    //                                    ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
    //                                    ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE_NR | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
    //                                    &cmd_char_val, &cmd_attr_control);
    //         } else if (param->add_char.char_uuid.uuid.uuid16 == OXII_BLE_GATT_CHAR_UUID_CMD) {
    //             // Store characteristic handle for SSID length (chars[1])
    //             config_gatt_profile.chars[1].char_handle = param->add_char.attr_handle;
    //             esp_ble_gatts_start_service(config_gatt_profile.service_handle);
    //         }
    //         break;

    //     case ESP_GATTS_READ_EVT:
    //         ESP_LOGW(TAG, "ESP_GATTS_READ_EVT\n");
    //         break;

    //     case ESP_GATTS_WRITE_EVT:
    //         ESP_LOGW(TAG, "ESP_GATTS_WRITE_EVT\n");
    //         if (param->write.handle == config_gatt_profile.chars[1].char_handle) {
    //             ESP_LOGW(TAG, "Writing: value len %d, value %s\n", param->write.len, (char*)param->write.value);
    //             // Kiểm tra dữ liệu gửi đến đã kết thúc hay chưa, ký tự kết thúc là 0x04
    //             // -> True, đi xử lý data
    //             // -> False, ghép vào ble_data
    //             // Ghép data vào ble_data
    //             char tmp[32] = {'\0'};
                
    //             memcpy(tmp, (char*)param->write.value, param->write.len);
    //             strncpy(ble_gatt_data, tmp, param->write.len);
    //             if (param->write.value[param->write.len - 1] == 0x04) {
    //                 printf("bat dau xu ly data: %s\n", ble_gatt_data);
    //                 oxii_gatt_config_evt_data_t event_data = {0};
    //                 oxii_ble_data_parse(ble_gatt_data, &event_data);
    //                 memset(ble_gatt_data, '\0', sizeof(ble_gatt_data));
    //             }
    //         }
    //         break;

    //     case ESP_GATTS_CONNECT_EVT: // Khi client (mobile app) kết nối với device
    //         ESP_LOGW(TAG, "ESP_GATTS_CONNECT_EVT: conn_id %d,remote %02x:%02x:%02x:%02x:%02x:%02x\n",
    //                 param->connect.conn_id,
    //                 param->connect.remote_bda[0], 
    //                 param->connect.remote_bda[1], 
    //                 param->connect.remote_bda[2],
    //                 param->connect.remote_bda[3], 
    //                 param->connect.remote_bda[4], 
    //                 param->connect.remote_bda[5]);
    //         // Cập nhật thông số kết nối
    //         //esp_ble_conn_update_params_t conn_params;
    //         //memcpy(conn_params.bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));

    //         // For the IOS system, please reference the apple official documents about 
    //         // the ble connection parameters restrictions.
    //         // conn_params.latency = 0;
    //         // conn_params.max_int = 0x40; // max_int = 0x50*1.25ms = 100ms
    //         // conn_params.min_int = 0x20; // min_int = 0x30*1.25ms = 60ms
    //         // conn_params.timeout = 400;  // timeout = 400*10ms = 4000ms
            
    //         config_gatt_profile.conn_id = param->connect.conn_id;
    //         //start sent the update connection parameters to the peer device.
    //         //esp_ble_gap_update_conn_params(&conn_params);
    //         break;

    //     default:
    //         break;
    // }
} 

// void oxii_gatt_config_update_wifi_list(char *ssid, uint16_t actual_size)
// {
//     // Sao chép dữ liệu SSID vào ssid_list
//     memcpy(ssid_list, ssid, actual_size);
    
//     // Cập nhật độ dài thực tế của dữ liệu
//     ssid_list_char_val.attr_len = actual_size;

//     // Cập nhật giá trị của characteristic
//     esp_ble_gatts_set_attr_value(config_gatt_profile.chars[0].char_handle,
//                                  actual_size,
//                                  ssid_list);
// }

// void oxii_gatt_config_cmd_response(char *response)
// {
//     esp_ble_gatts_send_indicate(config_gatt_profile.gatts_if,
//                                 config_gatt_profile.conn_id,
//                                 config_gatt_profile.chars[1].char_handle,
//                                 strlen(response),
//                                 (uint8_t *)response, 
//                                 false);
// }

// static void oxii_ble_data_parse(char *data, oxii_gatt_config_evt_data_t *evt_data)
// {
//     // Check minimum length and start character
//     if ((strlen(data) < 5) || (data[0] != '_')) { // Minimum length: "_CMD:0x04"
//         return;
//     }

//     // Find colon after command
//     char* colon = strchr(data + 1, ':');
//     if (!colon) {
//         return;
//     }

//     // Get command string
//     char cmd[8] = {0};
//     strncpy(cmd, data + 1, (size_t)(colon - (data + 1)));

//     if (strcmp(cmd, OXII_BLE_CMD_CFG_END_PRE) == 0) {
//         esp_event_post_to(event_loop, OXII_GATT_CFG_CMD_EVENTS, OXII_GATT_CFG_CMD_EVT_SET_END,
//                           evt_data, sizeof(oxii_gatt_config_evt_data_t), portMAX_DELAY);
//         return;
//     } else if (strcmp(cmd, OXII_BLE_CMD_CFG_HARD_RESET_PRE) == 0) {
//         esp_event_post_to(event_loop, OXII_GATT_CFG_CMD_EVENTS, OXII_GATT_CFG_CMD_EVT_HARD_RESET,
//                           evt_data, sizeof(oxii_gatt_config_evt_data_t), portMAX_DELAY);
//         return;
//     }

//     // Find first separator (0x06)
//     char* sep1 = strchr(colon + 1, 0x06);
//     if (!sep1) {
//         // No separator found, treat everything after colon as value1
//         // Check if last byte is 0x04
//         size_t data_len = strlen(colon + 1);
//         if (data_len < 1 || colon[data_len] != 0x04) {
//             return;
//         }
        
//         size_t value1_len = data_len - 1; // Exclude the 0x04 byte
//         strncpy(evt_data->data1, colon + 1, value1_len);
//         evt_data->data1[value1_len] = '\0';
//     } else {
//         // Found first separator, copy value1
//         size_t value1_len = sep1 - (colon + 1);
//         strncpy(evt_data->data1, colon + 1, value1_len);
//         evt_data->data1[value1_len] = '\0';

//         // Find second separator (0x04)
//         char* sep2 = strchr(sep1 + 1, 0x04);
//         if (!sep2) {
//             return;
//         }

//         size_t value2_len = sep2 - (sep1 + 1);
//         strncpy(evt_data->data2, sep1 + 1, value2_len);
//         evt_data->data2[value2_len] = '\0';
//     }

//     printf("cmd: %s, value1: %s, value2: %s\n", cmd, evt_data->data1, evt_data->data2);

//     // Determine command type
//     if (strcmp(cmd, OXII_BLE_CMD_CFG_WIFI_PRE) == 0) {
//         esp_event_post_to(event_loop, OXII_GATT_CFG_CMD_EVENTS, OXII_GATT_CFG_CMD_EVT_SET_WIFI,
//                        evt_data, sizeof(oxii_gatt_config_evt_data_t), portMAX_DELAY);
//     } else if (strcmp(cmd, OXII_BLE_CMD_CFG_GATEWAY_PRE) == 0) {
//         esp_event_post_to(event_loop, OXII_GATT_CFG_CMD_EVENTS, OXII_GATT_CFG_CMD_EVT_SET_GATEWAY,
//                        evt_data, sizeof(oxii_gatt_config_evt_data_t), portMAX_DELAY);
//     } else if (strcmp(cmd, OXII_BLE_CMD_CFG_USER_ID_PRE) == 0) {
//         esp_event_post_to(event_loop, OXII_GATT_CFG_CMD_EVENTS, OXII_GATT_CFG_CMD_EVT_SET_USER_ID,
//                        evt_data, sizeof(oxii_gatt_config_evt_data_t), portMAX_DELAY);
//     }
// }