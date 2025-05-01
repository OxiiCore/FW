/**
 ******************************************************************************
 * @file    app_main.cpp
 * @author  OXII TEK Co.,LTD.
 *          diep.hd@oxiitek.com
 * @date    April 30, 2025
 ******************************************************************************/
/* Include -------------------------------------------------------------------*/
#include "oxii_database.h"
#include "oxii_radio_event.h"
#include "oxii_wifi_manager.h"
#include "oxii_ble_manager.h"

/* Define --------------------------------------------------------------------*/

/* Typedef -------------------------------------------------------------------*/

/* Variable ------------------------------------------------------------------*/

void app_main(void)
{
    // Khởi tạo NVS flash để đọc các giá trị cần thiết
    oxii_database_init();
    oxii_database_read_device_info();

    // Khởi tạo event group
    oxii_radio_event_init();

    // Khởi tạo WiFi
    oxii_wifi_manager_init();
    oxii_wifi_manager_scan();
    
    // Khởi tạo BLE
    oxii_ble_manager_init();

    while (1) {
        // Khi scan xong thì đọc để in
        EventBits_t ux_bits = xEventGroupWaitBits(
            oxii_radio_event_get_handle(),     // Event group handle
            OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT, // Các bit cần chờ
            pdTRUE,                            // Xóa các bit sau khi đọc nếu tất cả các bit được thiết lập
            pdFALSE,                           // Chờ TẤT CẢ các bit được thiết lập
            portMAX_DELAY                     // Timeout
        );

        if (ux_bits & OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT) {
            char ssid_list[500];
            uint16_t ssid_list_len = sizeof(ssid_list);
            oxii_wifi_manager_get_ssid_list(ssid_list, &ssid_list_len);
            printf("%ld SSID List: %s\n", ux_bits, ssid_list);

            oxii_ble_manager_update_chars_value(ssid_list, ssid_list_len);
        }

        vTaskDelay(5000 / portTICK_PERIOD_MS);
    }
}
