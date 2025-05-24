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
static EventGroupHandle_t rtc_evt_group;
static bool is_init_sntp;

static void time_sync_notification_cb(struct timeval *tv)
{
    oxii_rtc_time_get_current();
    xEventGroupSetBits(rtc_evt_group, OXII_RTC_SYNC_SNTP_DONE);
}

void oxii_rtc_time_init(void)
{
    rtc_evt_group = xEventGroupCreate();

    // Cấu hình timezone (ở đây dùng múi giờ Việt Nam UTC+7)
    setenv("TZ", "ICT-7", 1);
    tzset();
}

void oxii_rtc_time_sntp_init(void)
{
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("vn.pool.ntp.org");
    config.sync_cb = time_sync_notification_cb; // only if we need the notification function
    esp_netif_sntp_init(&config);
    is_init_sntp = true;
}

bool oxii_rtc_time_wait_to_sync_sntp(void)
{
    // Không khởi tạo sntp
    if (!is_init_sntp) {
        return true;
    }
    
    EventBits_t sync = xEventGroupWaitBits(
                    rtc_evt_group,
                    OXII_RTC_SYNC_SNTP_DONE,  // chờ nhiều bit
                    pdFALSE,        // không xóa bit sau khi nhận
                    pdTRUE,         // chờ TẤT CẢ bit 
                    (5000 / portTICK_PERIOD_MS)   // timeout (vô hạn)
                );
    if (sync & OXII_RTC_SYNC_SNTP_DONE) {
        return true;
    }
    return false;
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
    if (oxii_rtc_time_wait_to_sync_sntp()) {
        time(now); // Lấy timestamp Unix
        return true;
    }
    return false;
}

void oxii_rtc_time_set_timestamp(time_t now)
{
    struct timeval tv = { .tv_sec = now, .tv_usec = 0};

    settimeofday(&tv, NULL);
}