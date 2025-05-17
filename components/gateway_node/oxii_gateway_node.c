#include <string.h>

#include "esp_log.h"

#include "oxii_gateway_node.h"
#include "oxii_database.h"
#include "oxii_radio_event.h"
#include "oxii_wifi_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_uart_touch.h"
#include "oxii_led.h"
#include "oxii_mqtt_manager.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_rtc_time.h"

static const char *TAG = "GATEWAY_NODE";

static void publish_init_data(void);
static void operation_timer_callback(TimerHandle_t x_timer);
static void oxii_mqtt_event_loop_handler(void* handler_args,
                                            esp_event_base_t base,
                                            int32_t event_id,
                                            void* event_data);
static TimerHandle_t operation_timer = NULL;
static bool is_mqtt_connected, is_publish_data_init, send_list;
static oxii_device_info_t *device_info = NULL;
static oxii_mesh_node_prov_t node_prov;
static oxii_ble_node_info_t gateway;

static void hex_to_string(const uint8_t* data, size_t data_len, char* output)
{
    for (size_t i = 0; i < data_len; i++) {
        sprintf(&output[i * 2], "%02x", data[i]);
    }
    output[data_len * 2] = '\0';
}

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Giao tiếp MQTT (Chỉ có gateway node)
void oxii_gateway_node_task(void *args)
{
    oxii_touch_command_t touch_cmd = {0};
    device_info = (oxii_device_info_t*)args;

    operation_timer = xTimerCreate(
        "Time operation timer",                 
        pdMS_TO_TICKS(5 * 60 * 1000),        // Period (5p)
        pdTRUE,                 
        (void *)2,               
        operation_timer_callback
    );
    xTimerStart(operation_timer, pdMS_TO_TICKS(100));
    node_prov = oxii_database_read_mesh_node_prov();

    esp_event_loop_handle_t shared_loop = NULL;
    // Tạo loop để quản lý sự kiện từ MQTT broker
    esp_event_loop_args_t loop_args = {
        .queue_size = 10,
        .task_name = "mqtt_event_loop",
        .task_priority = uxTaskPriorityGet(NULL),
        .task_stack_size = 4*1024,
        .task_core_id = 1
    };
    esp_event_loop_create(&loop_args, &shared_loop);
    esp_event_handler_register_with(shared_loop, OXII_MQTT_EVENTS,
                                        ESP_EVENT_ANY_ID,
                                        oxii_mqtt_event_loop_handler, NULL);

    oxii_wifi_manager_init();
    EventBits_t ux_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_STARTED_BIT, 
                                                        pdFALSE,
                                                        pdTRUE,
                                                        pdMS_TO_TICKS(3000));
    if (ux_bit & OXII_RADIO_EVT_WIFI_STARTED_BIT) {
        esp_wifi_connect();
        ux_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_GOT_IP_BIT, 
                                                pdFALSE,
                                                pdTRUE,
                                                pdMS_TO_TICKS(6000));
        if (ux_bit & OXII_RADIO_EVT_WIFI_GOT_IP_BIT) {
            oxii_mqtt_manager_init(device_info->serial_number, shared_loop);
        }
    }
    


    while (1)
    {
        if (oxii_uart_touch_is_new_command()) {
            touch_cmd = oxii_uart_touch_get_command();
            if (touch_cmd.action == OXII_TOUCH_ACTION_SWITCH) {
                if (is_mqtt_connected) {
                    oxii_mqtt_publish_switch_status(touch_cmd.switch_state);
                }
            } else if (touch_cmd.action == OXII_TOUCH_ACTION_HARD_RESET) {
                ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
                oxii_database_reset_default();
                oxii_database_write_is_hard_rst(OXII_HARD_RST_ACTIVE);
                oxii_database_erase_mesh_core();
                vTaskDelay(200 / portTICK_PERIOD_MS);
                esp_restart();
            }
        }

        if (send_list) {
            send_list = false;
            char net_key[35] = {0}; 
            char app_key[35] = {0}; 
            char *json = oxii_ble_node_info_to_json_string(&gateway, 1);
            time_t now;

            hex_to_string(node_prov.net_key, sizeof(node_prov.net_key), net_key);
            hex_to_string(node_prov.app_key, sizeof(node_prov.app_key), app_key);
            oxii_rtc_time_get_timestamp(&now);
            oxii_mqtt_publish_mesh_list_node_info(net_key, app_key, now, 1, json);
            free(json);

            printf("SYNC Data\r\n");
        }

        // if (oxii_mqtt_event_get_bits(OXII_MQTT_EVT_CONNECTED_BIT)) {
        //     oxii_gateway_node_mqtt_check();
        // }
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
}

static void oxii_mqtt_event_loop_handler(void* handler_args, esp_event_base_t base, int32_t event_id, void* event_data)
{
    switch (event_id)
    {
        case OXII_MQTT_EVT_CONNECTED: {
            if (!is_publish_data_init) {
                publish_init_data();
                is_publish_data_init = true;
            }
            is_mqtt_connected = true;
            
            break;
        }

        case OXII_MQTT_EVT_DISCONNECTED:
            is_mqtt_connected = false;
            break;

        case OXII_MQTT_EVT_SWITCH_CONTROL: {
            uint8_t value = *((uint8_t *)event_data);
            oxii_uart_touch_set_switch_state(1, value);
            oxii_mqtt_publish_switch_status(value);
            break;
        }

        case OXII_MQTT_EVT_SWITCH_TOUCH: {
            uint8_t value = *((uint8_t *)event_data);
            oxii_uart_touch_lock((bool)value);
            oxii_mqtt_publish_switch_lock(value);
            break;
        }

        case OXII_MQTT_EVT_SWITCH_WAKEUP:
            break;

        case OXII_MQTT_EVT_WIFI_REPEATER:
            break;

        default:
            break;
    }
}


// Callback function cho auto-reload timer
static void operation_timer_callback(TimerHandle_t x_timer)
{
    static uint32_t count = 0;
    
    count++;

    // Sau 48h liên tục kích hoạt bảo hành
    if (count >= 576) {
        ESP_LOGI(TAG, "Kích hoạt bảo hành thiết bị");
    }
}

static void mqtt_timer_callback(TimerHandle_t x_timer)
{
    send_list = true;
}

static void publish_init_data(void)
{
    // Gửi thông tin wifi
    oxii_wifi_ap_info_t ap_info = {0};
    ap_info = oxii_wifi_manager_get_info_ap();
    oxii_mqtt_publish_ap_info(ap_info.ssid, ap_info.mac, ap_info.ip);
    oxii_mqtt_publish_rssi(ap_info.rssi);
    oxii_mqtt_publish_device_info(device_info->serial_number, device_info->hw_version, 
                                    device_info->common_version, device_info->fw_version, 
                                    device_info->mcu_version, device_info->mcu2_version);

    

    gateway.addr = node_prov.addr;
    gateway.role = OXII_BLE_MESH_ROLE_GATEWAY;

    char net_key[35] = {0}; 
    char app_key[35] = {0}; 
    hex_to_string(node_prov.net_key, sizeof(node_prov.net_key), net_key);
    hex_to_string(node_prov.app_key, sizeof(node_prov.app_key), app_key);
    oxii_mqtt_publish_mesh_confirm_role(net_key, app_key, gateway.addr, gateway.role);


    TimerHandle_t mqtt_timer = xTimerCreate(
        "Sync List Node timer",                 
        pdMS_TO_TICKS(30 * 1000),
        pdFALSE,                 
        (void *)3,               
        mqtt_timer_callback
    );
    xTimerStart(mqtt_timer, 0);
}