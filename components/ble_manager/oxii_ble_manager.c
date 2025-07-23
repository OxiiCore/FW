#include <string.h>
#include <stdlib.h>

#include "esp_wifi.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_defs.h"
#include "esp_bt_main.h"
#include "esp_gatt_common_api.h"
#include "esp_gatt_defs.h"
#include "esp_log.h"

#include "oxii_ble_config.h"
#include "oxii_ble_manager.h"
#include "oxii_radio_event.h"
#include "oxii_gatt_config.h"
#include "oxii_gatt_control.h"
#include "oxii_database.h"
#include "oxii_version.h"
#include "oxii_common.h"
#include "oxii_button_led.h"

static const char *TAG = "OXII_BLE";

static uint8_t config_srvc_uuid128[16] = {
    /* LSB <--------------------------------------------------------------------------------> MSB */
    //first uuid, 16bit, [12],[13] is the value
    0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0xAB, 0x12, 0x00, 0x00
    
};
//second uuid, 32bit, [12], [13], [14], [15] is the value
    // 0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0xAC, 0x12, 0x00, 0x00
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
    .service_uuid_len = 16,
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


/* Private functions ---------------------------------------------------------*/


/* Private variables ---------------------------------------------------------*/
static esp_gatt_if_t gatt_if_config;     // GATT interface for CONFIG profile: config wifi, ID gateway...
static esp_gatt_if_t gatt_if_control;    // GATT interface for CONTROL profile: control button, led...

static void oxii_ble_gatts_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    /* If event is register event, store the gatts_if for each profile */
    if ((event == ESP_GATTS_REG_EVT) && (param->reg.status == ESP_GATT_OK)) {
        if (param->reg.app_id == OXII_BLE_GATT_PROFILE_CONFIG) {
            gatt_if_config = gatts_if;
        } else if (param->reg.app_id == OXII_BLE_GATT_PROFILE_CONTROL) {
            gatt_if_control = gatts_if;
        }
    }

    // Khi start service thành công, mới được cấu hình quảng bá
    if (event == ESP_GATTS_START_EVT) {
        ESP_LOGI(TAG, "Cấu hình phát gói tin quảng bá");
        esp_ble_gap_config_adv_data(&config_adv_data);
    } else if (event == ESP_GATTS_DISCONNECT_EVT) {
        ESP_LOGI(TAG, "Start advertising for mobile app can connect again!");
        esp_ble_gap_start_advertising(&ble_adv_params);
    } else {
        // Các event còn lại gọi callback cho mỗi profile
        if (gatts_if == gatt_if_config) {
            // Gọi callback cho profile cấu hình
            oxii_gatt_config_callback(event, gatts_if, param);
        } else if (gatts_if == gatt_if_control) {
            // Gọi callback cho profile CONTROL
            oxii_gatt_control_callback(event, gatts_if, param);
        }
    }
}

static void oxii_ble_gap_event_handler(esp_gap_ble_cb_event_t event, 
                                       esp_ble_gap_cb_param_t *param)
{
    if (event == ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT &&
        param->adv_data_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            esp_ble_gap_start_advertising(&ble_adv_params);
        }
}

void oxii_gatt_event_loop_handler(void* handler_args, esp_event_base_t base, int32_t event_id, void* event_data)
{
    oxii_gatt_config_evt_data_t *evt_data = (oxii_gatt_config_evt_data_t *)event_data;

    switch (event_id) {
        case OXII_GATT_CFG_CMD_EVT_SET_WIFI:
            ESP_LOGW(TAG, "OXII_GATT_CFG_CMD_EVT_SET_WIFI: %s - %s", evt_data->data1, evt_data->data2);
            wifi_config_t *wifi_config = (wifi_config_t *)malloc(sizeof(wifi_config_t));
            if (wifi_config == NULL) {
                return;
            }
            memset(wifi_config, 0, sizeof(wifi_config_t));
            strncpy((char *)wifi_config->sta.ssid, evt_data->data1, sizeof(evt_data->data1));
            strncpy((char *)wifi_config->sta.password, evt_data->data2, sizeof(evt_data->data2));

            esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, wifi_config);
            if (err == ESP_OK) {
                ESP_LOGW(TAG, "Cấu hình wifi thành công");
                oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_WIFI_OK);
            } else {
                ESP_LOGW(TAG, "Cấu hình wifi thất bại");
                oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_WIFI_FALSE);
            }

            free(wifi_config);
            break;

        case OXII_GATT_CFG_CMD_EVT_SET_GATEWAY:
            // 1,0 -> Gateway - Sẽ kết nối wifi để lên server
            ESP_LOGW(TAG, "Cấu hình BLE mesh role: %s", evt_data->data1);
            int role_id;
            int unicast;
            sscanf(evt_data->data1, "%d,%d", &role_id, &unicast);
            oxii_mesh_node_prov_t node_prov = {0};
            node_prov.role = role_id;
            if (role_id != OXII_BLE_MESH_ROLE_GATEWAY) {
                // Giá trị unicast của Gateway
                node_prov.g_addr = unicast;
            }
            oxii_database_write_mesh_node_prov(node_prov);
            oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_GATEWAY_OK);
            break;

        case OXII_GATT_CFG_CMD_EVT_SET_USER_ID:
            ESP_LOGW(TAG, "Lưu giá trị user ID: %s", evt_data->data1);
            oxii_database_write_user_id(atoi(evt_data->data1));
            oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_USER_OK);
            break;

        case OXII_GATT_CFG_CMD_EVT_SET_END:
            // Kết thúc cấu hình -> ESP32 sẽ reset để cho tiến trình mới chạy
            ESP_LOGW(TAG, "Tiến hành restart thiết bị....");
            oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_PROVISIONING);
            vTaskDelay(50 / portTICK_PERIOD_MS);
            esp_restart();
            break;

        case OXII_GATT_CFG_CMD_EVT_RESET_DONE:
            ESP_LOGW(TAG, "Tiến hành restart thiết bị....");
            oxii_database_reset_default();
            oxii_database_write_is_hard_rst(OXII_HARD_RST_NONE);
            oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_RESET_OK);
            oxii_database_erase_mesh_core();
            vTaskDelay(50 / portTICK_PERIOD_MS);
            esp_restart();
            break;

        case OXII_GATT_CFG_CMD_EVT_GET_INFO: {
            ESP_LOGW(TAG, "Lấy thông tin thiết bị");
            // 72040BEB07E903000000
            // Byte1: 0x70 - button 111 101
            // byte2: 0x04 - hw_ver
            // byte3-4: 0x0BEB -  fw_ver
            // byte5-6 0x07E9 - common_ver
            // byte7:0x03  model
            // byte8-10: 000000 h_warranty
            // #define HW_VERSION          4
            // #define COMMON_VERSION      4000
            char resp[50] = "";
            uint8_t nob = oxii_button_led_get_max_button();
            uint8_t data[30] = {0};
            for (size_t i = 0; i < nob; i++) {
                data[0] |= (1 << i);
            }
            
            data[0] = (data[0] << 4) & 0xf0;
            data[1] = HW_VERSION;
            data[2] = data[4] = COMMON_VERSION >> 8;
            data[3] = data[5] = COMMON_VERSION & 0xff;
            data[6] = 14;
            data[7] = data[8] = data[9] = 0;
            oxii_common_hex_to_str(data, 10, resp);
            oxii_gatt_config_cmd_response(resp);
            break;
        }
        default:
            ESP_LOGW(TAG, "Unknown event: %ld", event_id);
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
    esp_ble_gatts_register_callback(oxii_ble_gatts_event_handler);
    esp_ble_gap_register_callback(oxii_ble_gap_event_handler);
    
    esp_ble_gatt_set_local_mtu(OXII_BLE_GATT_MAX_MTU_SIZE);

    // Set GAP device name
    char gap_name[32] = {'\0'};
    if (oxii_database_read_is_hard_rst() == OXII_HARD_RST_ACTIVE || oxii_database_read_is_hard_rst() == OXII_HARD_RST_PREPARE) {
        sprintf(gap_name, "%s%s-RS", OXII_BLE_GAP_NAME_PREFIX, serial_number);
    } else {
        sprintf(gap_name, "%s%s", OXII_BLE_GAP_NAME_PREFIX, serial_number);
    }
    
    esp_ble_gap_set_device_name(gap_name);

    // Register CONFIG WIFI GATT profile - First
    esp_ble_gatts_app_register(OXII_BLE_GATT_PROFILE_CONFIG);

    // Tạo loop để quản lý sự kiện từ các profile: CONFIG và CONTROL
    esp_event_loop_args_t loop_args = {
        .queue_size = 10,
        .task_name = "ble_event_loop",
        .task_priority = uxTaskPriorityGet(NULL),
        .task_stack_size = 4*1024,
        .task_core_id = 0
    };
    
    esp_event_loop_handle_t shared_loop = NULL;
    ESP_ERROR_CHECK(esp_event_loop_create(&loop_args, &shared_loop));
    ESP_ERROR_CHECK(esp_event_handler_register_with(shared_loop, OXII_GATT_CFG_CMD_EVENTS,
                                                    ESP_EVENT_ANY_ID,
                                                    oxii_gatt_event_loop_handler, NULL));
    oxii_gatt_config_init(shared_loop);
}

void oxii_ble_manager_update_wifi_list(char *ssid, uint16_t actual_size)
{
    oxii_gatt_config_update_wifi_list(ssid, actual_size);
}

esp_err_t oxii_ble_manager_reset_bt_controller_only(void) {
    esp_err_t ret;
    
    ESP_LOGI(TAG, "Resetting BT Controller only...");
    
    // 1. Disable controller
    ret = esp_bt_controller_disable();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Controller disable failed: %s", esp_err_to_name(ret));
    }
    
    // 2. Delay ngắn
    vTaskDelay(pdMS_TO_TICKS(100));
    
    // 3. Enable lại controller
    ret = esp_bt_controller_enable(ESP_BT_MODE_BTDM);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Controller enable failed: %s", esp_err_to_name(ret));
        return ret;
    }
    
    ESP_LOGI(TAG, "BT Controller reset completed!");
    return ESP_OK;
}

bool oxii_ble_manager_is_bluetooth_healthy(void) {
    // Kiểm tra trạng thái controller
    if (esp_bt_controller_get_status() != ESP_BT_CONTROLLER_STATUS_ENABLED) {
        ESP_LOGW(TAG, "BT Controller not enabled");
        return false;
    }
    
    // Kiểm tra trạng thái Bluedroid
    if (esp_bluedroid_get_status() != ESP_BLUEDROID_STATUS_ENABLED) {
        ESP_LOGW(TAG, "Bluedroid not enabled");
        return false;
    }
    
    return true;
}
