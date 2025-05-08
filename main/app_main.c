/**
 ******************************************************************************
 * @file    app_main.c
 * @author  OXII TEK Co.,LTD.
 *          diep.hd@oxiitek.com
 * @date    April 30, 2025
 ******************************************************************************/
/* Include -------------------------------------------------------------------*/
#include "oxii_database.h"
#include "oxii_radio_event.h"
#include "oxii_wifi_manager.h"
#include "oxii_ble_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_uart_touch.h"
#include "oxii_led.h"
#include "oxii_mqtt_manager.h"

/* Private variables ---------------------------------------------------------*/
static oxii_device_info_t device_info;

/* Private functions ---------------------------------------------------------*/

void app_main(void)
{
    // Khởi tạo NVS flash để đọc các giá trị cần thiết
    oxii_database_init();
    oxii_database_read_user_id();
    device_info = oxii_database_read_device_info();

    oxii_led_init();
    oxii_uart_touch_init();

    oxii_rtc_time_init();

    // Khởi tạo event group
    oxii_radio_event_init();

    // Khởi tạo WiFi
    //oxii_wifi_manager_init();

    // Khởi tạo BLE
    oxii_ble_manager_init(device_info.serial_number);

    // oxii_wifi_manager_scan();
    // EventBits_t scan_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT, 
    //                                                 pdTRUE,
    //                                                 pdTRUE,
    //                                                 pdMS_TO_TICKS(10000));
    // if (scan_bit & OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT) {
    //     char *ssid_list = (char *) malloc(OXII_RADIO_BUFFER_MAX_SIZE);
    //     uint16_t ssid_list_len;
        
    //     oxii_wifi_manager_get_ssid_list(ssid_list, &ssid_list_len);
    //     oxii_ble_manager_update_wifi_list(ssid_list, ssid_list_len);
    //     free(ssid_list);
    // }

    // wifi_config_t wifi_config = {
    //     .sta = {
    //         .ssid = "Duc Huy",
    //         .password = "ThuyChi2310"
    //     },
    // };

    // ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    //ESP_ERROR_CHECK(esp_wifi_connect());

    EventBits_t scan_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_GOT_IP_BIT, 
                                                    pdTRUE,
                                                    pdTRUE,
                                                    pdMS_TO_TICKS(10000));
    if (scan_bit & OXII_RADIO_EVT_WIFI_GOT_IP_BIT) {
        oxii_mqtt_manager_init(device_info.serial_number);
    }

    //xTaskCreatePinnedToCore(app_wifi_ble_task, "app_wifi_ble_task", 4608, NULL, 5, NULL, 0);
    while (1)
    {
        // if (oxii_radio_event_get_bits(OXII_RADIO_EVT_WIFI_GOT_IP_BIT)) {
        //     // Khởi tạo MQTT
        //     oxii_mqtt_manager_init(device_info.serial_number);
        //     oxii_radio_event_clear_bits(OXII_RADIO_EVT_WIFI_GOT_IP_BIT);
        // }

        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}
