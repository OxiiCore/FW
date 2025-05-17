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
#include "oxii_relay_node.h"
#include "oxii_common.h"

/* Private variables ---------------------------------------------------------*/
static const char *TAG = "APP_MAIN";
static oxii_device_info_t d_info;
// {"MCT2a09ef", "OXII", VERSION_STRING};

/* Private functions ---------------------------------------------------------*/
static void oxii_onboard_process(void);

#define RESTART_ONBOARD     0

void app_main(void)
{
    oxii_database_init();

    d_info = oxii_database_read_device_info();
    if (strlen(d_info.serial_number) < 3) {
        oxii_device_info_old old = oxii_database_read_device_info_old();
        //oxii_device_info_old old = {"MCT2a09ef", "OXII"};

        ESP_LOGW(TAG, "Cập nhập thông tin từ phiên bản cũ sang phiên bản mới");
        ESP_LOGW(TAG, "Serial number: %s - %s", old.serial_number, old.password);

        memset(&d_info, 0, sizeof(oxii_device_info_t));
        memcpy(d_info.serial_number, old.serial_number, ARRAY_SIZE(d_info.serial_number));
        memcpy(d_info.password, old.password, ARRAY_SIZE(d_info.password));
        memcpy(d_info.hw_version, HW_VERSION, ARRAY_SIZE(d_info.hw_version));
        memcpy(d_info.common_version, COMMON_VERSION, ARRAY_SIZE(d_info.common_version)) ;
        memcpy(d_info.fw_version, FW_VERSION, ARRAY_SIZE(d_info.fw_version));
        memcpy(d_info.mcu_version, MCU_FW_VERSION, ARRAY_SIZE(d_info.mcu_version));
        memcpy(d_info.mcu2_version, MCU2_FW_VERSION, ARRAY_SIZE(d_info.mcu2_version));

        oxii_database_write_device_info(d_info);
    }
    ESP_LOGW(TAG, "Thiết bị: %s", d_info.serial_number);

#if (RESTART_ONBOARD)
    oxii_database_reset_default();
    oxii_database_write_is_hard_rst(OXII_HARD_RST_NONE);
    oxii_database_erase_mesh_core();
#endif

    // Đọc các trạng thái đã lưu trong database
    oxii_onboard_process_t onboard_process = oxii_database_read_onboard_process();
    oxii_ble_mesh_role_t role = oxii_database_read_mesh_role();

    // Khởi tạo các peripheral ngoại vi
    oxii_led_init();
    oxii_uart_touch_init();
    oxii_rtc_time_init(role == OXII_BLE_MESH_ROLE_GATEWAY);
    oxii_radio_event_init();
    esp_event_loop_create_default();    // Tạo event_loop mặc định, chỉ được gọi 1 lần
    
    if (onboard_process == OXII_ONBOARD_PROCESS_NONE) {
        ESP_LOGW(TAG, "Bắt đầu onboarding...");
        oxii_onboard_process();
    } else {
        ESP_LOGW(TAG, "Đang cấu hình mạng mesh...");
        oxii_ble_mesh_init(d_info.serial_number);
        if (role == OXII_BLE_MESH_ROLE_GATEWAY) {
            if (onboard_process == OXII_ONBOARD_PROCESS_CFG_MESH_DONE) {
                ESP_LOGW(TAG, "Khởi tạo WIFI cho Role Gateway...");
                xTaskCreatePinnedToCore(oxii_gateway_node_task, 
                                        "oxii_gateway_node_task", 
                                        1024*5, &d_info, 5, NULL, 1);
            }
        } else {
            ESP_LOGW(TAG, "Thiết bị được chỉ định là Relay Node...");
            xTaskCreatePinnedToCore(oxii_relay_node_task, 
                                    "oxii_relay_node_task", 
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