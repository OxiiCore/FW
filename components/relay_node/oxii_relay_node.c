#include <string.h>

#include "esp_log.h"

#include "oxii_relay_node.h"
#include "oxii_database.h"
#include "oxii_radio_event.h"
#include "oxii_rtc_time.h"
#include "oxii_uart_touch.h"
#include "oxii_led.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_rtc_time.h"

static const char *TAG = "RELAY_NODE";

static void operation_timer_callback(TimerHandle_t x_timer);

static TimerHandle_t operation_timer = NULL;
static oxii_device_info_t *device_info = NULL;
// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
// Relay Node chỉ được kết nối với BLE Mesh
void oxii_relay_node_task(void *args)
{
    oxii_touch_command_t touch_cmd = {0};
    device_info = (oxii_device_info_t*)args;

    if (oxii_database_read_warranty_active()) {
        operation_timer = xTimerCreate(
            "Time operation timer",                 
            pdMS_TO_TICKS(5 * 60 * 1000),        // Period (5p)
            pdTRUE,                 
            (void *)2,               
            operation_timer_callback
        );
        xTimerStart(operation_timer, pdMS_TO_TICKS(100));
    }

    while (1)
    {
        if (oxii_uart_touch_is_new_command()) {
            touch_cmd = oxii_uart_touch_get_command();
            if (touch_cmd.action == OXII_TOUCH_ACTION_SWITCH) {
                // TODO: Gửi lệnh tới gateway node
            } else if (touch_cmd.action == OXII_TOUCH_ACTION_HARD_RESET) {
                ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
                oxii_database_reset_default();
                oxii_database_write_is_hard_rst(OXII_HARD_RST_ACTIVE);
                oxii_database_erase_mesh_core();
                vTaskDelay(200 / portTICK_PERIOD_MS);
                esp_restart();
            }
        }

        vTaskDelay(100 / portTICK_PERIOD_MS);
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
        // Lưu vào database và hủy bỏ timer
        oxii_database_write_warranty_active(true);
        xTimerStop(operation_timer, 0);
    }
}