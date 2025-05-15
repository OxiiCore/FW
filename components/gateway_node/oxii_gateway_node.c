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

static void operation_timer_callback(TimerHandle_t x_timer);
static void oxii_mqtt_event_loop_handler(void* handler_args,
                                            esp_event_base_t base,
                                            int32_t event_id,
                                            void* event_data);
TimerHandle_t operation_timer = NULL;

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Giao tiếp MQTT (Chỉ có gateway node)
void oxii_gateway_node_task(void *args)
{
    oxii_touch_command_t touch_cmd = {0};
    oxii_device_info_t *device_info = (oxii_device_info_t*)args;
    // Tạo loop để quản lý sự kiện từ MQTT broker
    esp_event_loop_args_t loop_args = {
        .queue_size = 10,
        .task_name = "mqtt_event_loop",
        .task_priority = uxTaskPriorityGet(NULL),
        .task_stack_size = 4*1024,
        .task_core_id = 1
    };
    esp_event_loop_handle_t shared_loop = NULL;
    
    ESP_ERROR_CHECK(esp_event_loop_create(&loop_args, &shared_loop));
    ESP_ERROR_CHECK(esp_event_handler_register_with(shared_loop, OXII_MQTT_EVENTS,
                                                    ESP_EVENT_ANY_ID,
                                                    oxii_mqtt_event_loop_handler, NULL));

    // Chỉ có gateway mới được kết nối wifi và MQTT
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

    operation_timer = xTimerCreate(
        "Time operation timer",                 
        pdMS_TO_TICKS(5 * 60 * 1000),        // Period (5p)
        pdTRUE,                 
        (void *)2,               
        operation_timer_callback
    );
    xTimerStart(operation_timer, pdMS_TO_TICKS(100));

    while (1)
    {
        if (oxii_uart_touch_is_new_command()) {
            touch_cmd = oxii_uart_touch_get_command();
            // if (touch_cmd.action == OXII_TOUCH_ACTION_SWITCH) {
            //     if (oxii_mqtt_event_get_bits(OXII_MQTT_EVT_CONNECTED_BIT)) {
            //         oxii_mqtt_publish_switch_status(touch_cmd.switch_state);
            //     }
            // } else if (touch_cmd.action == OXII_TOUCH_ACTION_HARD_RESET) {
            //     ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
            //     // Xóa thông tin ble mesh nếu đã provisioned
            //     esp_err_t err = oxii_ble_mesh_node_local_reset();
            //     ESP_LOGW(TAG, "Xóa thông tin mạng mesh: %s", esp_err_to_name(err));
            //     oxii_database_reset_default();
            //     oxii_database_write_is_hard_rst(OXII_HARD_RST_ACTIVE);
            //     esp_restart();
            // }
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
        case OXII_MQTT_EVT_CONNECTED:
            // Gửi thông tin wifi

            break;

        case OXII_MQTT_EVT_DISCONNECTED:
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
    // if (oxii_mqtt_event_get_bits(OXII_MQTT_EVT_W_SWITCH_ON_BIT)) {
    //     oxii_mqtt_event_clear_bits(OXII_MQTT_EVT_W_SWITCH_ON_BIT);
    //     oxii_uart_touch_set_switch_state(1, 1);
    //     oxii_mqtt_publish_switch_status(1);
    // } else if (oxii_mqtt_event_get_bits(OXII_MQTT_EVT_W_SWITCH_OFF_BIT)) {
    //     oxii_mqtt_event_clear_bits(OXII_MQTT_EVT_W_SWITCH_OFF_BIT);
    //     oxii_uart_touch_set_switch_state(1, 0);
    //     oxii_mqtt_publish_switch_status(0);
    // }

    // if (oxii_mqtt_event_get_bits(OXII_MQTT_EVT_W_SWITCH_ON_BIT)) {
    //     oxii_mqtt_event_clear_bits(OXII_MQTT_EVT_W_SWITCH_ON_BIT);
    //     oxii_uart_touch_set_switch_state(1, 1);
    //     oxii_mqtt_publish_switch_status(1);
    // } else if (oxii_mqtt_event_get_bits(OXII_MQTT_EVT_W_SWITCH_OFF_BIT)) {
    //     oxii_mqtt_event_clear_bits(OXII_MQTT_EVT_W_SWITCH_OFF_BIT);
    //     oxii_uart_touch_set_switch_state(1, 0);
    //     oxii_mqtt_publish_switch_status(0);
    // }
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