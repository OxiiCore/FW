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

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <time.h>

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
void oxii_rtc_time_init(bool is_init_sntp);

void oxii_rtc_time_get_current(void);

bool oxii_rtc_time_get_timestamp(time_t *now);

#ifdef __cplusplus
}
#endif
