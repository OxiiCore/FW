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
#include "oxii_database.h"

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


/* Private functions ---------------------------------------------------------*/


/* Private variables ---------------------------------------------------------*/
static esp_gatt_if_t gatt_if_config;     // GATT interface for CONFIG profile: config wifi, ID gateway...
//static esp_gatt_if_t gatt_if_control;    // GATT interface for CONTROL profile: control button, led...
static esp_event_loop_handle_t shared_loop = NULL;


static void oxii_ble_gatts_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    /* If event is register event, store the gatts_if for each profile */
    if ((event == ESP_GATTS_REG_EVT) && (param->reg.status == ESP_GATT_OK)) {
        if (param->reg.app_id == OXII_BLE_GATT_PROFILE_CONFIG) {
            gatt_if_config = gatts_if;
        } 
        // else if (param->reg.app_id == OXII_BLE_GATT_PROFILE_CONTROL) {
        //     gatt_if_control = gatts_if;
        // }
    }

    // Khi start service thành công, mới được cấu hình quảng bá
    if (event == ESP_GATTS_START_EVT) {
        ESP_LOGI(TAG, "ESP_GATTS_START_EVT");
        esp_ble_gap_config_adv_data(&config_adv_data);
    } else if (event == ESP_GATTS_DISCONNECT_EVT) {
        ESP_LOGI(TAG, "ESP_GATTS_DISCONNECT_EVT");
        // Chế độ quảng bá tự tắt, cần quảng bá lại nếu chưa kết nối wifi
        if (!oxii_radio_event_get_bits(OXII_RADIO_EVT_WIFI_CONNECTED_BIT)) {
            ESP_LOGI(TAG, "Start advertising for mobile app can connect again!");
            esp_ble_gap_start_advertising(&ble_adv_params);
        }
        //esp_ble_gap_start_advertising(&ble_adv_params);
    } else {
        // Các event còn lại gọi callback cho mỗi profile
        if (gatts_if == gatt_if_config) {
            // Gọi callback cho profile cấu hình
            oxii_gatt_config_callback(event, gatts_if, param);
        }
    }
}

static void oxii_ble_gap_event_handler(esp_gap_ble_cb_event_t event, 
                                       esp_ble_gap_cb_param_t *param)
{
    switch (event) {
        case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
            ESP_LOGI(TAG, "Start advertising for mobile app can connect");
            if (param->adv_data_cmpl.status == ESP_BT_STATUS_SUCCESS) {
                esp_ble_gap_start_advertising(&ble_adv_params);
            }
            break;

        case ESP_GAP_BLE_SCAN_RSP_DATA_SET_COMPLETE_EVT:
            ESP_LOGI(TAG, "Scan response data set complete");
            break;

        case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
            // Advertising start complete
            ESP_LOGI(TAG, "Advertising start complete");
            break;

        case ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT:
            ESP_LOGI(TAG, "Advertising stop complete");
            break;

        default:
            break;
    }
}

void oxii_gatt_event_loop_handler(void* handler_args, esp_event_base_t base, int32_t event_id, void* event_data)
{
    oxii_gatt_config_evt_data_t *evt_data = (oxii_gatt_config_evt_data_t *)event_data;

    switch (event_id) {
        case OXII_GATT_CFG_CMD_EVT_SET_WIFI:
            ESP_LOGI(TAG, "OXII_GATT_CFG_CMD_EVT_SET_WIFI: %s - %s", evt_data->data1, evt_data->data2);
            wifi_config_t *wifi_config = (wifi_config_t *)malloc(sizeof(wifi_config_t));
            if (wifi_config == NULL) {
                ESP_LOGE(TAG, "Memory allocation failed for wifi_config_t");
                return;
            }
            memset(wifi_config, 0, sizeof(wifi_config_t));
            strncpy((char *)wifi_config->sta.ssid, evt_data->data1, sizeof(evt_data->data1));
            strncpy((char *)wifi_config->sta.password, evt_data->data2, sizeof(evt_data->data2));

            oxii_radio_event_clear_bits(OXII_RADIO_EVT_WIFI_GOT_IP_BIT);
            esp_wifi_set_config(WIFI_IF_STA, wifi_config);
            esp_wifi_connect();

            EventBits_t ip_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_GOT_IP_BIT, 
                                                            pdFALSE,
                                                            pdTRUE,
                                                            pdMS_TO_TICKS(5000));
            if (ip_bit & OXII_RADIO_EVT_WIFI_GOT_IP_BIT) {
                printf("WIFI connected\n");
                oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_WIFI_OK);
            } else {
                printf("WIFI disconnected\n");
                oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_WIFI_FALSE);
            }

            free(wifi_config);
            break;

        case OXII_GATT_CFG_CMD_EVT_SET_GATEWAY:
            // 1,0 -> Gateway - Sẽ kết nối wifi để lên server
            ESP_LOGI(TAG, "Cấu hình BLE mesh role: %s", evt_data->data1);
            char* token;
            token = strtok(evt_data->data1, ",");
            int role = atoi(token);     // 1 -> gateway; 2 -> sub-gateway, 3 -> node
            oxii_database_write_mesh_role((role > 2) ? OXII_BLE_MESH_ROLE_NODE : role);
            oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_GATEWAY_OK);
            break;

        case OXII_GATT_CFG_CMD_EVT_SET_USER_ID:
            ESP_LOGI(TAG, "Lưu giá trị user ID: %s", evt_data->data1);
            oxii_database_write_user_id(atoi(evt_data->data1));
            oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_USER_OK);
            break;

        case OXII_GATT_CFG_CMD_EVT_SET_END:
            // Kết thúc cấu hình -> ESP32 sẽ reset để cho tiến trình mới chạy
            ESP_LOGI(TAG, "Tiến hành restart thiết bị....");
            oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_PROVISIONING);
            esp_restart();
            break;

        case OXII_GATT_CFG_CMD_EVT_RESET_DONE:
            ESP_LOGI(TAG, "Tiến hành restart thiết bị....");
            oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_NONE);
            esp_restart();
            break;
            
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
    ESP_ERROR_CHECK(esp_ble_gatts_register_callback(oxii_ble_gatts_event_handler));
    ESP_ERROR_CHECK(esp_ble_gap_register_callback(oxii_ble_gap_event_handler));
    
    ESP_ERROR_CHECK(esp_ble_gatt_set_local_mtu(OXII_BLE_GATT_MAX_MTU_SIZE));

    // Set GAP device name
    char gap_name[32] = {'\0'};
    sprintf(gap_name, "%s%s", OXII_BLE_GAP_NAME_PREFIX, serial_number);
    ESP_ERROR_CHECK(esp_ble_gap_set_device_name(gap_name));

    // Register CONFIG WIFI GATT profile - First
    ESP_ERROR_CHECK(esp_ble_gatts_app_register(OXII_BLE_GATT_PROFILE_CONFIG));

    // Register CONTROL GATT profile
    //ESP_ERROR_CHECK(esp_ble_gatts_app_register(OXII_BLE_GATT_PROFILE_CONTROL));

    // Tạo loop để quản lý sự kiện từ các profile: CONFIG và CONTROL
    esp_event_loop_args_t loop_args = {
        .queue_size = 10,
        .task_name = "ble_event_loop",
        .task_priority = uxTaskPriorityGet(NULL),
        .task_stack_size = 4096,
        .task_core_id = 0
    };

    ESP_ERROR_CHECK(esp_event_loop_create(&loop_args, &shared_loop));
    ESP_ERROR_CHECK(esp_event_handler_register_with(shared_loop, OXII_GATT_CFG_CMD_EVENTS,
                                                    ESP_EVENT_ANY_ID,
                                                    oxii_gatt_event_loop_handler, NULL));
    oxii_gatt_config_init(shared_loop);
    
    // ESP_ERROR_CHECK(esp_event_handler_register_with(shared_loop, OXII_GATT_CONTROL_CMD_EVENTS,
    //                                                 ESP_EVENT_ANY_ID,
    //                                                 oxii_gatt_event_loop_handler, NULL));
    // oxii_gatt_control_init(shared_loop);
}

void oxii_ble_manager_update_wifi_list(char *ssid, uint16_t actual_size)
{
    oxii_gatt_config_update_wifi_list(ssid, actual_size);
}
