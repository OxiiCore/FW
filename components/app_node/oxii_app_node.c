#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "oxii_app_node.h"
#include "oxii_common.h"
#include "oxii_database.h"
#include "oxii_rtc_time.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_version.h"
#include "oxii_button_led.h"


static const char *TAG = "APP_NODE";

#define JITTER_PERCENT              10       // ±10%

static void operation_timer_callback(TimerHandle_t x_timer);
static TimerHandle_t operation_timer = NULL;
static bool is_sync_timestamp;
static oxii_device_info_t *device_info = NULL;
static oxii_mesh_node_prov_t node_prov;
static QueueHandle_t mesh_msg_queue;
static time_t time_now;

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Xử lý BLE mesh
void oxii_app_node_task(void *args)
{
    oxii_button_command_t button_cmd = {0};
    device_info = (oxii_device_info_t*)args;

    // Tạo Queue để nhận dữ liệu từ BLE mesh
    mesh_msg_queue = xQueueCreate(10, sizeof(oxii_ble_node_info_t));
    oxii_ble_mesh_queue_init(mesh_msg_queue);

    node_prov = oxii_database_read_mesh_node_prov();
    // Gửi báo alive tới gateway
    oxii_mesh_system_cmd_report_alive(OXII_MESH_GATEWAY_G_ADDR, node_prov.role);

    // Tạo 1 timer để gửi alive (đối với Node - 30s +- 10%)
    // Hoặc kiểm tra alive (đối với gateway - 40s +- 10%)
    float jitter_factor = oxii_common_get_precise_jitter(JITTER_PERCENT);
    operation_timer = xTimerCreate(
        "Time operation timer",                 
        pdMS_TO_TICKS(30000 * jitter_factor),        
        pdTRUE,                 
        (void *)2,               
        operation_timer_callback
    );
    xTimerStart(operation_timer, 0);
    oxii_ble_node_info_t node_msg;
  
    while (1)
    {
        button_cmd = oxii_button_led_get_command();
        if (button_cmd.action == OXII_BUTTON_ACTION_SWITCH) {
            // Phát tới Gateway
            //oxii_ble_mesh_update_button(touch_cmd.switch_id, touch_cmd.switch_state);
        } else if (button_cmd.action == OXII_BUTTON_ACTION_HARD_RESET) {
            ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
            oxii_database_reset_default();
            oxii_database_write_is_hard_rst(OXII_HARD_RST_ACTIVE);
            oxii_database_erase_mesh_core();
            vTaskDelay(200 / portTICK_PERIOD_MS);
            esp_restart();
        }
        

        if (xQueueReceive(mesh_msg_queue, &node_msg, 0)) {
            printf("BLE Mesh: %d, RSSI: %d, TTL: %d, OpCode: %ld\r\n", node_msg.addr, node_msg.rssi, node_msg.ttl, node_msg.opcode);
            for (size_t i = 0; i < node_msg.length; i++) {
                printf("0x%02x ", node_msg.data[i]);
            }
            printf("\r\n");

            if (node_msg.opcode == OXII_MESH_MODEL_OP_DATA_RAW) {
                uint8_t tid = node_msg.data[0];
                switch (tid) {
                    case TID_SYSTEM_GET_TIMESTAMP: {
                        if (oxii_rtc_time_get_timestamp(&time_now)) {
                            oxii_mesh_system_cmd_set_timestamp(node_msg.addr, (uint32_t)time_now);
                        }
                        break;
                    }
                    case TID_SYSTEM_SET_TIMESTAMP: {
                        time_now = (node_msg.data[2] << 24) + (node_msg.data[3] << 16) +
                                    (node_msg.data[4] << 8) + node_msg.data[4];
                        oxii_rtc_time_set_timestamp(time_now);
                        oxii_rtc_time_get_current();
                        is_sync_timestamp = true;
                        break;
                    }
                    default:
                        break;
                }
            }
        }

        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
}


// Callback function cho auto-reload timer
static void operation_timer_callback(TimerHandle_t x_timer)
{
    // Đồng bộ thời gian
    if (!is_sync_timestamp) {
        oxii_mesh_system_cmd_get_timestamp(OXII_MESH_GATEWAY_G_ADDR);
        return;
    }
    // Gửi alive tới Gateway
    oxii_mesh_system_cmd_report_alive(OXII_MESH_GATEWAY_G_ADDR, node_prov.role);
}


// static uint16_t renew_timestamp = 0;
    
//     renew_timestamp++;
//     if (renew_timestamp >= 3000) {  // 25 Tiếng
//         renew_timestamp = 0;
//         oxii_mesh_system_cmd_get_timestamp(OXII_MESH_GATEWAY_G_ADDR);
//     }