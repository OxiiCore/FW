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
static oxii_device_info_t d_info;
// {"MCT2a09ef", "OXII", FW_VERSION_STRING};

/* Private functions ---------------------------------------------------------*/
static void oxii_onboard_process(void);

#define RESTART_ONBOARD     0

void app_main(void)
{
    oxii_database_init();

    d_info = oxii_database_read_device_info();
    ESP_LOGW(TAG, "[%s] - [%s] - [%s]", d_info.serial_number, d_info.password, d_info.fw_version);
    if (strcmp(d_info.fw_version, FW_VERSION_STRING) != 0) {
        ESP_LOGW(TAG, "Cập nhập số hiệu FW [%s] -> [%s]", 
                            d_info.fw_version,
                            FW_VERSION_STRING);
        memset(d_info.fw_version, 0, sizeof(d_info.fw_version));
        memcpy(d_info.fw_version, FW_VERSION_STRING, sizeof(FW_VERSION_STRING));
        oxii_database_write_device_info(d_info);
    }

#if (RESTART_ONBOARD)
    oxii_database_reset_default();
    oxii_database_write_is_hard_rst(OXII_HARD_RST_NONE);
#endif

    // Khởi tạo các peripheral ngoại vi
    oxii_led_init();
    oxii_uart_touch_init();
    oxii_rtc_time_init();
    oxii_radio_event_init();
    esp_event_loop_create_default();    // Tạo event_loop mặc định, chỉ được gọi 1 lần

    // Kiểm tra trạng thái onboard và khởi tạo
    oxii_onboard_process_t onboard_process = oxii_database_read_onboard_process();
    if (onboard_process == OXII_ONBOARD_PROCESS_NONE) {
        ESP_LOGW(TAG, "Bắt đầu onboarding...");
        oxii_onboard_process();
    } else {
        ESP_LOGW(TAG, "Đang cấu hình mạng mesh...");
        oxii_ble_mesh_init(d_info.serial_number);
        oxii_ble_mesh_role_t node_role = oxii_database_read_mesh_role();
        if (node_role == OXII_BLE_MESH_ROLE_GATEWAY) {
            ESP_LOGW(TAG, "Khởi tạo WIFI cho Role Gateway...");
            xTaskCreatePinnedToCore(oxii_gateway_node_task, 
                                    "oxii_gateway_node_task", 
                                    1024*3, &d_info, 5, NULL, 1);
        }
    }
}

static void oxii_onboard_process(void)
{
    oxii_wifi_manager_init();
    oxii_ble_manager_init(d_info.serial_number);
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