/**
 ******************************************************************************
 * @file    date_time.c
 * @author  OXII TEK Co.,LTD.
 *          diep.hd@oxiitek.com
 * @date    April 30, 2025
 ******************************************************************************/
#include "esp_sntp.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"

#include "oxii_rtc_time.h"


static const char *TAG = "RTC_TIME";
static bool rtc_sync_time;

static void time_sync_notification_cb(struct timeval *tv)
{
    oxii_rtc_time_get_current();
    rtc_sync_time = true;
}

void oxii_rtc_time_init(bool is_init_sntp)
{
    // Cấu hình timezone (ở đây dùng múi giờ Việt Nam UTC+7)
    setenv("TZ", "ICT-7", 1);
    tzset();

    if (is_init_sntp) {
        esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("vn.pool.ntp.org");
        config.sync_cb = time_sync_notification_cb; // only if we need the notification function
        esp_netif_sntp_init(&config);
    }
}


void oxii_rtc_time_get_current(void)
{
    time_t now;
    time(&now); // Lấy timestamp Unix

    struct tm timeinfo;
    localtime_r(&now, &timeinfo); // Chuyển sang struct tm

    // Định dạng thành chuỗi
    char strftime_buf[64];
    strftime(strftime_buf, sizeof(strftime_buf), "%d/%m/%Y %H:%M:%S", &timeinfo);
    ESP_LOGI(TAG, "Thời gian: %s (Timestamp: %lld)", strftime_buf, (long long)now);
}

bool oxii_rtc_time_get_timestamp(time_t *now)
{
    for (size_t i = 0; i < 20; i++)
    {
        if (esp_sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED) {
            vTaskDelay(300 / portTICK_PERIOD_MS);
        } else {
            time(now); // Lấy timestamp Unix
            return true;
        }
    }
    return false;
}