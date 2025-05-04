/**
 ******************************************************************************
 * @file    rtc_time.h
 * @author  OXII TEK Co.,LTD.
 *          diep.hd@oxiitek.com
 * @date    May 02, 2025
 * @brief   Module RTC Time: dùng để xử lý thời gian thực, mọi xử lý về đo đạc
 *          thời gian đều sử dụng module này.
 ******************************************************************************/
#ifndef __RTC_TIME_H
#define __RTC_TIME_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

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

/**
 * @brief Lấy thời gian hiện tại
 * @param date_time Con trỏ đến struct date_time_t để lưu thông tin thời gian
 * @return true nếu thành công, false nếu thất bại
 */
bool date_time_get(date_time_t *date_time);

/**
 * @brief Cập nhật thời gian
 * @param date_time Con trỏ đến struct date_time_t chứa thông tin thời gian mới
 * @return true nếu thành công, false nếu thất bại
 */
bool date_time_set(date_time_t *date_time);

/**
 * @brief Đăng ký callback khi thời gian thay đổi
 * @param callback Hàm callback được gọi khi thời gian thay đổi
 * @return true nếu thành công, false nếu thất bại
 */
bool date_time_register_callback(void (*callback)(date_time_t *date_time));

#ifdef __cplusplus
}
#endif

#endif /* __RTC_TIME_H */ 