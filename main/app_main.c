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
#include "oxii_gateway_node.h"
#include "oxii_version.h"
/* Private variables ---------------------------------------------------------*/
static const char *TAG = "APP_MAIN";
static oxii_device_info_t device_info = {0};

//static ; // = {"MCT2a09ef", "OXII", FW_VERSION_STRING};
// {"MCT2a09ef", "OXII"}

/* Private functions ---------------------------------------------------------*/
static esp_reset_reason_t get_reset_reason(void);
static void oxii_onboard_process(void);


#define RESTART_ONBOARD     0

void app_main(void)
{
    get_reset_reason();
    //esp_log_level_set("*", ESP_LOG_WARN);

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

#if (RESTART_ONBOARD == 0)
    oxii_hard_rst_t is_hard_rst = oxii_database_read_is_hard_rst();
    if (is_hard_rst == OXII_HARD_RST_ACTIVE) {
        ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
        oxii_database_reset_default();
        oxii_database_write_is_hard_rst(OXII_HARD_RST_DONE);
    } else if (is_hard_rst == OXII_HARD_RST_DONE) {
        oxii_database_write_is_hard_rst(OXII_HARD_RST_NONE);
    }
#else
    oxii_database_reset_default();
    oxii_database_write_is_hard_rst(OXII_HARD_RST_NONE);
#endif

    // Khởi tạo các peripheral ngoại vi
    oxii_led_init();
    oxii_uart_touch_init();
    oxii_rtc_time_init();
    oxii_radio_event_init();
    esp_event_loop_create_default();    // Tạo event_loop mặc định, chỉ được gọi 1 lần

    // Đọc các giá trị lưu trong database
    oxii_ble_mesh_role_t node_role = oxii_database_read_onboard_process();
    oxii_onboard_process_t onboard_process = oxii_database_read_onboard_process();

    if (onboard_process == OXII_ONBOARD_PROCESS_NONE) {
        ESP_LOGW(TAG, "Bắt đầu onboarding...");
        oxii_onboard_process();
    } else if (onboard_process == OXII_ONBOARD_PROCESS_PROVISIONING) {
        ESP_LOGW(TAG, "Đang cấu hình mạng mesh...");
        oxii_ble_mesh_init(device_info.serial_number, true);
    } else if (onboard_process == OXII_ONBOARD_PROCESS_CFG_MESH_DONE) {
        ESP_LOGW(TAG, "Quá trình onboard kết thúc");
        oxii_ble_mesh_init(device_info.serial_number, false);
        if (node_role == OXII_BLE_MESH_ROLE_GATEWAY) {
            xTaskCreatePinnedToCore(oxii_gateway_node_task, 
                                    "oxii_gateway_node_task", 
                                    1024*3, NULL, 5, NULL, 1);
        }
    }

    
}

static void oxii_onboard_process(void)
{
    oxii_wifi_manager_init();
    oxii_ble_manager_init(device_info.serial_number);
    oxii_wifi_manager_scan();
    EventBits_t scan_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT, 
                                                        pdTRUE,
                                                        pdTRUE,
                                                        pdMS_TO_TICKS(8000));
    if (scan_bit & OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT) {
        char *ssid_list = (char *) malloc(OXII_RADIO_BUFFER_MAX_SIZE);
        uint16_t ssid_list_len;
        
        oxii_wifi_manager_get_ssid_list(ssid_list, &ssid_list_len);
        oxii_ble_manager_update_wifi_list(ssid_list, ssid_list_len);
        free(ssid_list);
    }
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
