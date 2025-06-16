#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OXII_CRONJOB_MAX_LENGTH         10

// Cấu trúc cho nút nhấn
typedef struct {
    uint8_t enable;  // 1: cho phép thực thi, 0: không cho phép
    uint8_t state;   // 1: bật, 0: tắt
} oxii_button_t;

// Đọc Readme
typedef struct {
    uint8_t index;    // Vị trí trong danh sách, bắt đầu từ 1
    uint8_t action;   // 1: thêm mới, 2: edit, 3: xóa cron_job này, 
    struct {
        uint8_t enable;
        uint8_t month;   
        uint8_t day;        
        uint8_t hour;
        uint8_t minute;
        uint8_t week_days[7];   // // Chủ nhật bắt đầu từ số 0 [0,2,3]: chủ nhật, thứ 3, thứ 4
    } schedule;
    oxii_button_t buttons[4];  // Mảng 4 button
} oxii_cron_job_t;

// Phân giải Json data thành cronjob
bool oxii_cronjob_parse_from_json(const char *json_string, size_t length, oxii_cron_job_t *new_job);

// Chuyển đổi cronjob thành json
char* oxii_cronjob_convert_to_json(const oxii_cron_job_t *job);

// Copy nội dung của một cronjob vào vị trí tương ứng trong cronjob_list dựa vào index
bool oxii_cronjob_add_to_list(oxii_cron_job_t *cronjob_list, const oxii_cron_job_t *job);

// Kiểm tra cronjob đã tới thời gian thực thi chưa
bool oxii_cronjob_check_time(oxii_cron_job_t *job, struct tm time_info);

// Lấy danh sách cronjob từ database
void oxii_cronjob_get_list_from_database(oxii_cron_job_t *cronjob_list);

// Ghi danh sách cronjob vào database
void oxii_cronjob_write_list_to_database(oxii_cron_job_t *cronjob_list);

#ifdef __cplusplus
}
#endif
