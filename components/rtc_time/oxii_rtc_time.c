/**
 ******************************************************************************
 * @file    date_time.c
 * @author  OXII TEK Co.,LTD.
 *          diep.hd@oxiitek.com
 * @date    April 30, 2025
 ******************************************************************************/
#include <time.h>
#include <sys/time.h>

#include "esp_sntp.h"
#include "esp_log.h"

#include "oxii_rtc_time.h"


static const char *TAG = "RTC_TIME";

// static date_time_t current_time = {
//     .year = 2025,
//     .month = 1,
//     .day = 1,
//     .hour = 0,
//     .minute = 0,
//     .second = 0
// };

// static void (*time_change_callback)(date_time_t *date_time) = NULL;
// static esp_timer_handle_t timer_handle = NULL;

// static void timer_callback(void *arg)
// {
//     current_time.second++;
//     if (current_time.second >= 60) {
//         current_time.second = 0;
//         current_time.minute++;
//         if (current_time.minute >= 60) {
//             current_time.minute = 0;
//             current_time.hour++;
//             if (current_time.hour >= 24) {
//                 current_time.hour = 0;
//                 current_time.day++;
//                 // TODO: Xử lý tháng và năm
//             }
//         }
//     }

//     if (time_change_callback) {
//         time_change_callback(&current_time);
//     }
// }


void oxii_rtc_time_init(void)
{
    // Cấu hình timezone (ở đây dùng múi giờ Việt Nam UTC+7)
    setenv("TZ", "ICT-7", 1);
    tzset();

    // Lấy thời gian hiện tại
    time_t now;
    struct tm time_info;
    time(&now);
    localtime_r(&now, &time_info);

    // Kiểm tra xem thời gian đã được cấu hình chưa
    if (time_info.tm_year < (2024 - 1900)) {
        ESP_LOGW(TAG, "Thời gian chưa được cấu hình. Đang cấu hình...");
        // Cấu hình thời gian mặc định: 01-05-2025 00:00:00
        time_info.tm_year = 2025 - 1900;
        time_info.tm_mon = 4;
        time_info.tm_mday = 1;
        time_info.tm_hour = 0;
        time_info.tm_min = 0;   
        time_info.tm_sec = 0;
        time_t t = mktime(&time_info);
        struct timeval now = { .tv_sec = t };
        settimeofday(&now, NULL);
    }

    // esp_timer_create_args_t timer_args = {
    //     .callback = timer_callback,
    //     .name = "date_time_timer"
    // };

    // esp_err_t ret = esp_timer_create(&timer_args, &timer_handle);
    // if (ret != ESP_OK) {
    //     ESP_LOGE(TAG, "Failed to create timer");
    //     return false;
    // }

    // ret = esp_timer_start_periodic(timer_handle, 1000000); // 1 second
    // if (ret != ESP_OK) {
    //     ESP_LOGE(TAG, "Failed to start timer");
    //     return false;
    // }

    // ESP_LOGI(TAG, "Date time module initialized");
    // return true;
}



static void time_sync_notification_cb(struct timeval *tv)
{
    ESP_LOGW(TAG, "Notification of a time synchronization event");
}
void oxii_rtc_time_sntp_init(void)
{
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "vn.pool.ntp.org");  // Server NTP tại Việt Nam
    esp_sntp_set_time_sync_notification_cb(time_sync_notification_cb);
    esp_sntp_init();
}

// bool date_time_get(date_time_t *date_time)
// {
//     if (date_time == NULL) {
//         return false;
//     }

//     *date_time = current_time;
//     return true;
// }

// bool date_time_set(date_time_t *date_time)
// {
//     if (date_time == NULL) {
//         return false;
//     }

//     current_time = *date_time;
//     return true;
// }

// bool date_time_register_callback(void (*callback)(date_time_t *date_time))
// {
//     if (callback == NULL) {
//         return false;
//     }

//     time_change_callback = callback;
//     return true;
// } 