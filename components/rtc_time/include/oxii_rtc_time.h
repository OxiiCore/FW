/**
 ******************************************************************************
 * @file    rtc_time.h
 * @author  OXII TEK Co.,LTD.
 *          diep.hd@oxiitek.com
 * @date    May 02, 2025
 * @brief   Module RTC Time: dùng để xử lý thời gian thực, mọi xử lý về đo đạc
 *          thời gian đều sử dụng module này.
 ******************************************************************************/
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
} date_time_t;

/**
 * @brief Khởi tạo module rtc_time
 */
void oxii_rtc_time_init(bool sntp_init);
void oxii_rtc_time_sntp_init(void);
struct tm oxii_rtc_time_get_current(void);

bool oxii_rtc_time_get_timestamp(time_t *now);
void oxii_rtc_time_set_timestamp(time_t now);

// SNTP status and retry functions
bool oxii_rtc_time_is_sntp_synced(void);
void oxii_rtc_time_sntp_retry(void);
void oxii_rtc_time_print_status(void);


#ifdef __cplusplus
}
#endif
