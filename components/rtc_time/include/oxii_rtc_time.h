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
#include "freertos/event_groups.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OXII_RTC_SYNC_SNTP_DONE    BIT0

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
void oxii_rtc_time_init(void);
void oxii_rtc_time_sntp_init(void);
void oxii_rtc_time_get_current(void);

bool oxii_rtc_time_get_timestamp(time_t *now);
void oxii_rtc_time_set_timestamp(time_t now);

// Chờ đồng bộ thời gian với SNTP
// Tối đa 8 giây
bool oxii_rtc_time_wait_to_sync_sntp(void);

#ifdef __cplusplus
}
#endif
