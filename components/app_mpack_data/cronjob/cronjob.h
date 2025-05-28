#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "sys/queue.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_BUTTONS 4

// Cấu trúc cho nút nhấn
typedef struct {
    uint8_t enable;  // 1: cho phép thực thi, 0: không cho phép
    uint8_t state;   // 1: bật, 0: tắt
} oxii_button_t;

// Đọc Readme
typedef struct oxii_cron_job {
    uint8_t index;    // Vị trí trong danh sách, bắt đầu từ 1
    uint8_t action;   // 1: thêm mới, 2: edit, 3: xóa cron_job này, 
    struct {
        uint8_t enable;
        uint8_t month;   
        uint8_t day;        
        uint8_t hour;
        uint8_t minute;
        uint8_t week_days[7];
    } schedule;
    oxii_button_t buttons[MAX_BUTTONS];  // Mảng 4 button
    STAILQ_ENTRY(oxii_cron_job) entries;   // Trường quản lý danh sách
} oxii_cron_job_t;

// Định nghĩa kiểu danh sách
STAILQ_HEAD(cron_job_list, oxii_cron_job);

// Phân giải Json data thành cronjob
bool oxii_cronjob_parse_from_json(const char *json_string, oxii_cron_job_t *new_job);

// Chuyển đổi cronjob thành json
char* oxii_cronjob_convert_to_json(const oxii_cron_job_t *job);

#ifdef __cplusplus
}
#endif
