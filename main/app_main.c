/**
 ******************************************************************************
 * @file    app_main.c
 * @author  OXII TEK Co.,LTD.
 *          diep.hd@oxiitek.com
 * @date    April 30, 2025
 ******************************************************************************/
/* Include -------------------------------------------------------------------*/
#include <string.h>
#include "esp_log.h"
#include "esp_system.h"

#include "oxii_database.h"
#include "oxii_radio_event.h"
#include "oxii_wifi_manager.h"
#include "oxii_ble_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_uart_touch.h"
#include "oxii_led.h"
#include "oxii_mqtt_manager.h"
#include "oxii_ble_mesh_manager.h"

#include "oxii_common.h"
/* Private variables ---------------------------------------------------------*/
const char *TAG = "Thông tin thiết bị";
static oxii_device_info_t device_info; // = {"MCT2a09ef", "OXII", FW_VERSION_STRING};
// {"MCT2a09ef", "OXII"}

/* Private functions ---------------------------------------------------------*/
static esp_reset_reason_t get_reset_reason(void);

void app_wifi_ble_task(void *pvParameters)
{
    while (1)
    {
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}

void app_main(void)
{
    get_reset_reason();

    oxii_database_init();

    device_info = oxii_database_read_device_info();
    ESP_LOGW(TAG, "[%s] - [%s] - [%s]", 
                            device_info.serial_number,
                            device_info.password, 
                            device_info.fw_version);
    if (strcmp(device_info.fw_version, FW_VERSION_STRING) != 0) {
        ESP_LOGW(TAG, "Cập nhập số hiệu FW [%s] -> [%s]", 
                            device_info.fw_version,
                            FW_VERSION_STRING);
        memset(device_info.fw_version, 0, sizeof(device_info.fw_version));
        memcpy(device_info.fw_version, FW_VERSION_STRING, sizeof(FW_VERSION_STRING));
        oxii_database_write_device_info(device_info);
    }

    oxii_hard_rst_t is_hard_rst = oxii_database_read_is_hard_rst();
    if (is_hard_rst == OXII_HARD_RST_ACTIVE) {
        ESP_LOGW(TAG, "Yêu cầu hard reset; khôi phục cài đặt mặc định");
        oxii_database_write_user_id(0);
        oxii_database_write_mesh_role(0);
        oxii_database_write_onboard_process(0);

        oxii_database_write_is_hard_rst(0);
    }

    // Khởi tạo các peripheral ngoại vi
    oxii_led_init();
    oxii_uart_touch_init();
    oxii_rtc_time_init();
    oxii_radio_event_init();
    // Tạo event_loop mặc định, chỉ được gọi 1 lần
    esp_event_loop_create_default();

    oxii_onboard_process_t onboard_process = oxii_database_read_onboard_process();
    if (onboard_process == OXII_ONBOARD_PROCESS_NONE) {
        ESP_LOGI(TAG, "Bắt đầu onboarding...");
        oxii_wifi_manager_init();
        oxii_ble_manager_init(device_info.serial_number);
        oxii_wifi_manager_scan();
        EventBits_t scan_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT, 
                                                            pdTRUE,
                                                            pdTRUE,
                                                            pdMS_TO_TICKS(10000));
        if (scan_bit & OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT) {
            char *ssid_list = (char *) malloc(OXII_RADIO_BUFFER_MAX_SIZE);
            uint16_t ssid_list_len;
            
            oxii_wifi_manager_get_ssid_list(ssid_list, &ssid_list_len);
            oxii_ble_manager_update_wifi_list(ssid_list, ssid_list_len);
            free(ssid_list);
        }
    } else if (onboard_process == OXII_ONBOARD_PROCESS_PROVISIONING) {
        ESP_LOGI(TAG, "Đang cấu hình mạng mesh...");
        oxii_ble_mesh_init(device_info.serial_number);
    }

    xTaskCreatePinnedToCore(app_wifi_ble_task, "app_wifi_ble_task", 4608, NULL, 5, NULL, 0);
}

static esp_reset_reason_t get_reset_reason(void)
{
    esp_reset_reason_t reason = esp_reset_reason();

    switch (reason) {
        case ESP_RST_POWERON:
            printf("Khởi động lại do nguồn\n");
            break;
        case ESP_RST_EXT:
            printf("Khởi động lại từ chân ngoài (nút Reset)\n");
            break;
        case ESP_RST_SW:
            printf("Khởi động lại mềm (gọi `esp_restart()`)\n");
            break;
        case ESP_RST_PANIC:
            printf("Khởi động lại do panic/exception\n");
            break;
        case ESP_RST_INT_WDT:
            printf("Khởi động lại do Watchdog nội (Task Watchdog hoặc Interrupt Watchdog)\n");
            break;
        case ESP_RST_TASK_WDT:
            printf("Khởi động lại do Task Watchdog\n");
            break;
        case ESP_RST_WDT:
            printf("Khởi động lại do Watchdog (chung)\n");
            break;
        case ESP_RST_DEEPSLEEP:
            printf("Khởi động lại sau Deep Sleep\n");
            break;
        case ESP_RST_BROWNOUT:
            printf("Khởi động lại do Brownout (sụt áp)\n");
            break;
        case ESP_RST_SDIO:
            printf("Khởi động lại do SDIO\n");
            break;
        default:
            printf("Nguyên nhân không xác định (%d)\n", reason);
    }
    return reason;
}
