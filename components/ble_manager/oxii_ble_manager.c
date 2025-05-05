#include <string.h>

#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_defs.h"
#include "esp_bt_main.h"
#include "esp_gatt_common_api.h"
#include "esp_log.h"

#include "oxii_ble_config.h"
#include "oxii_ble_manager.h"
#include "oxii_radio_event.h"


static const char *TAG = "OXII_BLE";

static uint8_t config_srvc_uuid128[32] = {
    /* LSB <--------------------------------------------------------------------------------> MSB */
    //first uuid, 16bit, [12],[13] is the value
    0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0xAB, 0x12, 0x00, 0x00,
    //second uuid, 32bit, [12], [13], [14], [15] is the value
    0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0xAC, 0x12, 0x00, 0x00
};

static esp_ble_adv_data_t config_adv_data = {
    .set_scan_rsp = false,
    .include_name = true,
    .include_txpower = true,
    .min_interval = 0x20,
    .max_interval = 0x40,
    .appearance = 0x00,
    .manufacturer_len = 0,
    .p_manufacturer_data = NULL,
    .service_data_len = 0,
    .p_service_data = NULL,
    .service_uuid_len = 32,
    .p_service_uuid = config_srvc_uuid128,
    .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
};

esp_ble_adv_params_t ble_adv_params = {
    .adv_int_min = 0x20,
    .adv_int_max = 0x40,
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY
};

// Structure to store characteristic information
typedef struct {
    uint16_t char_handle;
    esp_bt_uuid_t char_uuid;
    esp_gatt_perm_t perm;
    esp_gatt_char_prop_t property;
    uint16_t descr_handle;
    esp_bt_uuid_t descr_uuid;
} gatts_char_inst;

typedef struct {
    esp_gatts_cb_t gatts_cb;
    uint16_t gatts_if;
    uint16_t app_id;
    uint16_t conn_id;
    uint16_t service_handle;
    esp_gatt_srvc_id_t service_id;
    gatts_char_inst chars[OXII_BLE_GATT_CHAR_NUM];  // Array to store characteristics
} gatts_profile_inst_t;

/* Private functions ---------------------------------------------------------*/
static void oxii_ble_gatt_config_callback(esp_gatts_cb_event_t event, 
                                        esp_gatt_if_t gatts_if, 
                                        esp_ble_gatts_cb_param_t *param);
static void oxii_ble_gatt_app_id_callback(esp_gatts_cb_event_t event, 
                                        esp_gatt_if_t gatts_if, 
                                        esp_ble_gatts_cb_param_t *param);
static oxii_ble_cmd_t oxii_ble_data_parse(char* data, char* value1, char* value2);
static void oxii_ble_profile_config_response(uint16_t char_handle, char *response);

/* Private variables ---------------------------------------------------------*/
static char ble_data[100] = {'\0'};
static gatts_profile_inst_t gl_profile_tab[OXII_BLE_GATT_PROFILE_NUM];
static uint8_t ssid_list[OXII_RADIO_BUFFER_MAX_SIZE] = {0};
static esp_attr_value_t ssid_list_char_val = {.attr_max_len = OXII_RADIO_BUFFER_MAX_SIZE,
                                              .attr_len = OXII_RADIO_BUFFER_MAX_SIZE,
                                              .attr_value = ssid_list};

static void oxii_ble_gatt_config_callback(esp_gatts_cb_event_t event, 
                                          esp_gatt_if_t gatts_if, 
                                          esp_ble_gatts_cb_param_t *param)
{
    switch (event) {
        case ESP_GATTS_REG_EVT:     // Khi đăng ký gatt profile thành công, sẽ đi cấu hình service
            ESP_LOGW(TAG, "GATT profile CONFIG WIFI registered, status %d, app_id %d\n", 
                     param->reg.status, param->reg.app_id);

            gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].service_id.is_primary = true;
            gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].service_id.id.inst_id = 0x00;
            gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].service_id.id.uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].service_id.id.uuid.uuid.uuid16 = OXII_BLE_GATT_SERVICE_UUID_CFG_WIFI;
            // Create service
            esp_ble_gatts_create_service(gatts_if,
                                       &gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].service_id,
                                       OXII_BLE_GATT_NUMBER_HANDLE);
            break;

        case ESP_GATTS_CREATE_EVT: { // Khi tạo service thành công, sẽ đi cấu hình characteristic
            ESP_LOGW(TAG, "CREATE_SERVICE_EVT, status %d, service_handle %d\n", 
                     param->create.status, param->create.service_handle);
            gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].service_handle = param->create.service_handle;
            
            // Add SSID list characteristic (chars[0])
            gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[0].char_uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[0].char_uuid.uuid.uuid16 = OXII_BLE_GATT_CHAR_UUID_WIFI_SSID_LIST;
            
            esp_attr_control_t cmd_attr_control;
            cmd_attr_control.auto_rsp = ESP_GATT_AUTO_RSP;
            esp_ble_gatts_add_char(gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].service_handle,
                                 &gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[0].char_uuid,
                                 ESP_GATT_PERM_READ,
                                 ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
                                 &ssid_list_char_val, &cmd_attr_control);
            break;
        }

        case ESP_GATTS_ADD_CHAR_EVT:    // Khi thêm characteristic thành công, mới được start service và cấu hình quảng bá
            ESP_LOGW(TAG, "ESP_GATTS_ADD_CHAR_EVT\n");
            if (param->add_char.status == ESP_GATT_OK) {
                if (param->add_char.char_uuid.uuid.uuid16 == OXII_BLE_GATT_CHAR_UUID_WIFI_SSID_LIST) {
                    // Store characteristic handle for SSID list (chars[0])
                    gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[0].char_handle = param->add_char.attr_handle;
                    
                    // Add SSID list length characteristic (chars[1])
                    gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[1].char_uuid.len = ESP_UUID_LEN_16;
                    gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[1].char_uuid.uuid.uuid16 = OXII_BLE_GATT_CHAR_UUID_CMD;
                    
                    // Because characteristic is write only, so we need to set auto response
                    esp_attr_control_t cmd_attr_control;
                    cmd_attr_control.auto_rsp = ESP_GATT_AUTO_RSP;
                    uint8_t cmd_str[50] = "no data";
                    esp_attr_value_t cmd_char_val = {
                        .attr_max_len = 50,
                        .attr_len = 50,
                        .attr_value = cmd_str,
                    };
                    esp_ble_gatts_add_char(gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].service_handle,
                                         &gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[1].char_uuid,
                                         ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                                         ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE_NR | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
                                         &cmd_char_val, &cmd_attr_control);
                } else if (param->add_char.char_uuid.uuid.uuid16 == OXII_BLE_GATT_CHAR_UUID_CMD) {
                    // Store characteristic handle for SSID length (chars[1])
                    gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[1].char_handle = param->add_char.attr_handle;
                    esp_ble_gatts_start_service(gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].service_handle);
                }
            }
            break;

        case ESP_GATTS_READ_EVT:
            ESP_LOGW(TAG, "ESP_GATTS_READ_EVT\n");
            if (param->read.handle == gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[0].char_handle) {
                // Handle read request for SSID list (chars[0])

            }
            break;

        case ESP_GATTS_WRITE_EVT:
            ESP_LOGW(TAG, "ESP_GATTS_WRITE_EVT\n");
            if (param->write.handle == gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[1].char_handle) {
                ESP_LOGW(TAG, "Writing: value len %d, value %s\n", param->write.len, (char*)param->write.value);
                // Kiểm tra dữ liệu gửi đến đã kết thúc hay chưa, ký tự kết thúc là 0x04
                // -> True, đi xử lý data
                // -> False, ghép vào ble_data
                // Ghép data vào ble_data
                char tmp[32] = {'\0'};
                char var1[32] = {'\0'};
                char var2[32] = {'\0'};
                oxii_ble_cmd_t c = OXII_BLE_CMD_NOT_ENOUGH_DATA;
                
                memcpy(tmp, (char*)param->write.value, param->write.len);
                strncpy(ble_data, tmp, param->write.len);
                if (param->write.value[param->write.len - 1] == 0x04) {
                    c = oxii_ble_data_parse(ble_data, var1, var2);
                    memset(ble_data, '\0', sizeof(ble_data));
                }

                switch (c) {
                    case OXII_BLE_CMD_SET_WIFI:
                        ESP_LOGW(TAG, "Setting WIFI: ssid %s, pwd %s\n", var1, var2);
                        oxii_ble_profile_config_response(gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[1].char_handle,
                                                         OXII_BLE_RESPONSE_WIFI_OK);
                        break;

                    case OXII_BLE_CMD_SET_USER_ID:
                        ESP_LOGW(TAG, "Setting USER ID: %s\n", var1);
                        oxii_ble_profile_config_response(gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[1].char_handle,
                                                         OXII_BLE_RESPONSE_USER_OK);
                        break;

                    case OXII_BLE_CMD_NOT_ENOUGH_DATA:
                        ESP_LOGW(TAG, "Not enough data");
                        break;

                    default:
                        ESP_LOGE(TAG, "Unknown command");
                        break;
                }
            }
            break;

        case ESP_GATTS_CONNECT_EVT: // Khi client (mobile app) kết nối với device
            ESP_LOGW(TAG, "ESP_GATTS_CONNECT_EVT: conn_id %d,\
                      remote %02x:%02x:%02x:%02x:%02x:%02x\n",
                    param->connect.conn_id,
                    param->connect.remote_bda[0], 
                    param->connect.remote_bda[1], 
                    param->connect.remote_bda[2],
                    param->connect.remote_bda[3], 
                    param->connect.remote_bda[4], 
                    param->connect.remote_bda[5]);
            // Cập nhật thông số kết nối
            esp_ble_conn_update_params_t conn_params;
            memcpy(conn_params.bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));

            // For the IOS system, please reference the apple official documents about 
            // the ble connection parameters restrictions.
            conn_params.latency = 0;
            conn_params.max_int = 0x50; // max_int = 0x50*1.25ms = 100ms
            conn_params.min_int = 0x30; // min_int = 0x30*1.25ms = 60ms
            conn_params.timeout = 400;  // timeout = 400*10ms = 4000ms
            
            gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].conn_id = param->connect.conn_id;
            //start sent the update connection parameters to the peer device.
            esp_ble_gap_update_conn_params(&conn_params);
            break;

        case ESP_GATTS_DISCONNECT_EVT:
            ESP_LOGW(TAG, "ESP_GATTS_DISCONNECT_EVT");
            // Chế độ quảng bá tự tắt, cần quảng bá lại nếu chưa kết nối wifi
            if (!oxii_radio_event_get_bits(OXII_RADIO_EVT_WIFI_CONNECTED_BIT)) {
                esp_err_t err = esp_ble_gap_start_advertising(&ble_adv_params);
                if (err != ESP_OK) {
                    ESP_LOGE(TAG, "esp_ble_gap_start_advertising failed, err %d", err);
                } else {
                    ESP_LOGW(TAG, "esp_ble_gap_start_advertising success");
                }
            }
            break;

        default:
            break;
    }
}    

static void oxii_ble_gatt_app_id_callback(esp_gatts_cb_event_t event, 
                                            esp_gatt_if_t gatts_if, 
                                            esp_ble_gatts_cb_param_t *param)
{

}

static void oxii_ble_gatts_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    /* If event is register event, store the gatts_if for each profile */
    if (event == ESP_GATTS_REG_EVT) {
        if (param->reg.status == ESP_GATT_OK) {
            gl_profile_tab[param->reg.app_id].gatts_if = gatts_if;
        }
    }

    /* If the gatts_if equal to profile A, call profile A cb handler,
     * so here call each profile's callback */
    do {
        for (uint8_t idx = 0; idx < OXII_BLE_GATT_PROFILE_NUM; idx++) {
            if ((gatts_if == ESP_GATT_IF_NONE) || (gatts_if == gl_profile_tab[idx].gatts_if)) {
                if (gl_profile_tab[idx].gatts_cb) {
                    gl_profile_tab[idx].gatts_cb(event, gatts_if, param);
                }
            }
        }
    } while (0);

    // Khi start service thành công, mới được cấu hình quảng bá
    if (event == ESP_GATTS_START_EVT) {
        ESP_LOGW(TAG, "ESP_GATTS_START_EVT");
        esp_ble_gap_config_adv_data(&config_adv_data);
    }
}

static void oxii_ble_gap_event_handler(esp_gap_ble_cb_event_t event, 
                                       esp_ble_gap_cb_param_t *param)
{
    switch (event) {
        case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
            ESP_LOGW(TAG, "Start advertising for mobile app can connect");
            if (param->adv_data_cmpl.status == ESP_BT_STATUS_SUCCESS) {
                esp_ble_gap_start_advertising(&ble_adv_params);
            }
            break;

        case ESP_GAP_BLE_SCAN_RSP_DATA_SET_COMPLETE_EVT:
            ESP_LOGW(TAG, "Scan response data set complete");
            break;

        case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
            // Advertising start complete
            ESP_LOGW(TAG, "Advertising start complete");
            break;

        case ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT:
            ESP_LOGW(TAG, "Advertising stop complete");
            break;

        default:
            break;
    }
}

void oxii_ble_manager_init(char *serial_number)
{
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));

    esp_bt_controller_config_t cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&cfg));

    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));
    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    // Register GAP and GATT callbacks
    ESP_ERROR_CHECK(esp_ble_gatts_register_callback(oxii_ble_gatts_event_handler));
    ESP_ERROR_CHECK(esp_ble_gap_register_callback(oxii_ble_gap_event_handler));
    
    ESP_ERROR_CHECK(esp_ble_gatt_set_local_mtu(OXII_BLE_GATT_MAX_MTU_SIZE));

    gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].gatts_cb = oxii_ble_gatt_config_callback;
    gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].gatts_if = ESP_GATT_IF_NONE;
    gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].app_id = OXII_BLE_GATT_PROFILE_CONFIG;

    gl_profile_tab[OXII_BLE_GATT_PROFILE_APP_ID].gatts_cb = oxii_ble_gatt_app_id_callback;
    gl_profile_tab[OXII_BLE_GATT_PROFILE_APP_ID].gatts_if = ESP_GATT_IF_NONE;
    gl_profile_tab[OXII_BLE_GATT_PROFILE_APP_ID].app_id = OXII_BLE_GATT_PROFILE_APP_ID;

    // Set GAP device name
    char gap_name[32] = OXII_BLE_GAP_NAME_PREFIX;
    strcat(gap_name, serial_number);
    ESP_ERROR_CHECK(esp_ble_gap_set_device_name(gap_name));

    // Register CONFIG WIFI GATT profile - First
    ESP_ERROR_CHECK(esp_ble_gatts_app_register(OXII_BLE_GATT_PROFILE_CONFIG));

    // Register APP ID GATT profile
    //ESP_ERROR_CHECK(esp_ble_gatts_app_register(OXII_BLE_GATT_PROFILE_APP_ID));
}


void oxii_ble_manager_update_chars_value(char *ssid, uint16_t actual_size)
{
    // Sao chép dữ liệu SSID vào ssid_list
    memcpy(ssid_list, ssid, actual_size);
    
    // Cập nhật độ dài thực tế của dữ liệu
    ssid_list_char_val.attr_len = actual_size;

    // Cập nhật giá trị của characteristic
    esp_ble_gatts_set_attr_value(gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].chars[0].char_handle,
                                actual_size,
                                ssid_list);
}



static void oxii_ble_profile_config_response(uint16_t char_handle, char *response)
{
    esp_ble_gatts_send_indicate(gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].gatts_if,
                                gl_profile_tab[OXII_BLE_GATT_PROFILE_CONFIG].conn_id,
                                char_handle,
                                strlen(response),
                                (uint8_t *)response, 
                                false);
}

static oxii_ble_cmd_t oxii_ble_data_parse(char* data, char* value1, char* value2)
{
    if (!data || !value1 || !value2) {
        return OXII_BLE_CMD_UNKNOWN;
    }

    // Check minimum length and start character
    if ((strlen(data) < 6) || (data[0] != '_')) { // Minimum length: "_CMD:0x04"
        return OXII_BLE_CMD_UNKNOWN;
    }

    // Find colon after command
    char* colon = strchr(data + 1, ':');
    if (!colon) {
        return OXII_BLE_CMD_UNKNOWN;
    }

    // Get command string
    char cmd[8] = {0};
    size_t cmd_len = colon - (data + 1);
    if (cmd_len >= sizeof(cmd)) {
        return OXII_BLE_CMD_UNKNOWN;
    }
    strncpy(cmd, data + 1, cmd_len);

    // Find first separator (0x06)
    char* sep1 = strchr(colon + 1, OXII_RADIO_BUFFER_SEPARATOR_CHAR);
    if (!sep1) {
        // No separator found, treat everything after colon as value1
        // Check if last byte is 0x04
        size_t data_len = strlen(colon + 1);
        if (data_len < 1 || colon[data_len] != OXII_RADIO_BUFFER_END_CHAR) {
            return OXII_BLE_CMD_UNKNOWN;
        }
        
        size_t value1_len = data_len - 1; // Exclude the 0x04 byte
        strncpy(value1, colon + 1, value1_len);
        value1[value1_len] = '\0';
    } else {
        // Found first separator, copy value1
        size_t value1_len = sep1 - (colon + 1);
        strncpy(value1, colon + 1, value1_len);
        value1[value1_len] = '\0';

        // Find second separator (0x04)
        char* sep2 = strchr(sep1 + 1, OXII_RADIO_BUFFER_END_CHAR);
        if (!sep2) {
            return OXII_BLE_CMD_UNKNOWN;
        }

        size_t value2_len = sep2 - (sep1 + 1);
        strncpy(value2, sep1 + 1, value2_len);
        value2[value2_len] = '\0';
    }

    printf("cmd: %s, value1: %s, value2: %s\n", cmd, value1, value2);

    // Determine command type
    if (strcmp(cmd, OXII_BLE_CMD_CFG_WIFI_PRE) == 0) {
        return OXII_BLE_CMD_SET_WIFI;
    } else if (strcmp(cmd, OXII_BLE_CMD_CFG_GATEWAY_PRE) == 0) {
        return OXII_BLE_CMD_SET_GATEWAY;
    } else if (strcmp(cmd, OXII_BLE_CMD_CFG_USER_ID_PRE) == 0) {
        return OXII_BLE_CMD_SET_USER_ID;
    } else if (strcmp(cmd, OXII_BLE_CMD_CFG_END_PRE) == 0) {
        return OXII_BLE_CMD_SET_END;
    } else if (strcmp(cmd, OXII_BLE_CMD_CFG_HARD_RESET_PRE) == 0) {
        return OXII_BLE_CMD_HARD_RESET;
    }

    return OXII_BLE_CMD_UNKNOWN;
}