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
#include "oxii_ble_mesh_manager.h"
#include "oxii_app_node.h"
#include "oxii_app_gateway.h"
#include "oxii_version.h"
#include "oxii_button_led.h"


/* Private variables ---------------------------------------------------------*/
static const char *TAG = "APP_MAIN";
static oxii_device_info_t d_info;

/* Private functions ---------------------------------------------------------*/
static void oxii_onboard_process(void);
static void update_device_info(void);
static void oxii_app_hard_rst_task(void *args);

#define RESTART_ONBOARD     0

void app_main(void)
{
    oxii_database_init();

    d_info = oxii_database_read_device_info();
    if (strlen(d_info.serial_number) < 3) {
        update_device_info();
    }
    ESP_LOGW(TAG, "Thiết bị: %s", d_info.serial_number);

#if (RESTART_ONBOARD)
    oxii_database_reset_default();
    oxii_database_write_is_hard_rst(OXII_HARD_RST_NONE);
    oxii_database_erase_mesh_core();
#endif

    esp_log_level_set("wifi", ESP_LOG_WARN);

    // Đọc các trạng thái đã lưu trong database
    oxii_onboard_process_t onboard_process = oxii_database_read_onboard_process();

    // Khởi tạo các peripheral ngoại vi
    oxii_button_led_init();
    oxii_radio_event_init();
    esp_event_loop_create_default();    // Tạo event_loop mặc định, chỉ được gọi 1 lần
    
    if (onboard_process == OXII_ONBOARD_PROCESS_NONE) {
        ESP_LOGW(TAG, "Bắt đầu onboarding...");
        xTaskCreatePinnedToCore(oxii_app_hard_rst_task, 
                                "oxii_app_hard_rst_task", 
                                1024*3, &onboard_process, 5, NULL, 1);
        oxii_onboard_process();                       
    } else {
        oxii_ble_mesh_init(d_info.serial_number, onboard_process);
        if (onboard_process == OXII_ONBOARD_PROCESS_CFG_MESH_DONE) {
            oxii_mesh_node_prov_t node_prov = oxii_database_read_mesh_node_prov();
            if (node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY) {
                ESP_LOGW(TAG, "Khởi tạo app gateway");
                xTaskCreatePinnedToCore(oxii_app_gateway_task, 
                                        "oxii_app_gateway_task", 
                                        1024*6, &d_info, 5, NULL, 1);
            } else {
                ESP_LOGW(TAG, "Khởi tạo app node role: %d", node_prov.role);
                xTaskCreatePinnedToCore(oxii_app_node_task, 
                                        "oxii_app_node_task", 
                                        1024*6, &d_info, 5, NULL, 1);
            }
        } else {
            xTaskCreatePinnedToCore(oxii_app_hard_rst_task, 
                                    "oxii_app_hard_rst_task", 
                                    1024*3, &onboard_process, 5, NULL, 1);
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

static void oxii_app_hard_rst_task(void *args)
{
    uint8_t process = *((uint8_t *)args);
    oxii_button_command_t button_cmd;

    while (1) 
    {
        button_cmd = oxii_button_led_get_command();
        if (button_cmd.action == OXII_BUTTON_ACTION_HARD_RESET) {
            ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
            oxii_database_reset_default();
            oxii_database_write_is_hard_rst(OXII_HARD_RST_ACTIVE);
            oxii_database_erase_mesh_core();
            oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_OFF);
            vTaskDelay(100 / portTICK_PERIOD_MS);
            esp_restart();
        }
        
        if (process != OXII_ONBOARD_PROCESS_NONE) {
            oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_MESH_ONBOARDING);
            vTaskDelay(500 / portTICK_PERIOD_MS);
            oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_OFF);
            vTaskDelay(500 / portTICK_PERIOD_MS);
        } else {
            oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_MESH_ONBOARDING);
            vTaskDelay(1000 / portTICK_PERIOD_MS);
        }
    }
}

static void update_device_info(void)
{
    oxii_device_info_old old = oxii_database_read_device_info_old();
    //oxii_device_info_old old = {"MCTHTC231", "OXII"};

    ESP_LOGW(TAG, "Cập nhập thông tin từ phiên bản cũ sang phiên bản mới");
    ESP_LOGW(TAG, "Serial number: %s - %s", old.serial_number, old.password);

    memset(&d_info, 0, sizeof(oxii_device_info_t));
    memcpy(d_info.serial_number, old.serial_number, ARRAY_SIZE(d_info.serial_number));
    memcpy(d_info.password, old.password, ARRAY_SIZE(d_info.password));

    d_info.hw_version = HW_VERSION;
    d_info.common_version = COMMON_VERSION;

    oxii_database_write_device_info(d_info);
}

