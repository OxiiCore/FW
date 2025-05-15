#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "sys/queue.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char device_id[20];     // Serial number
    char cp_id[5];          // index
    char func_name[32];     // Function Name
} oxii_mqtt_topic_info_t;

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

// Khởi tạo và quản lý danh sách cron job
void oxii_cron_job_list_init(struct cron_job_list *list);
void oxii_cron_job_add(struct cron_job_list *list, oxii_cron_job_t *job);
void oxii_cron_job_remove(struct cron_job_list *list, uint8_t index);
oxii_cron_job_t* oxii_cron_job_find(struct cron_job_list *list, uint8_t index);
void oxii_cron_job_print_list(struct cron_job_list *list);

/*--------------------------------------------------------- */
/* Phân giải chuỗi subcribe topic thành các topic con */
int oxii_parse_json_string_to_child_topic(const char *topic, size_t topic_len, oxii_mqtt_topic_info_t *info);

/* Phần giải data từ cronjob Json ra struct và quản lý trong danh sách */
bool oxii_parse_json_cron_job(const char *json_string, struct cron_job_list *list, oxii_cron_job_t *new_job);
void oxii_print_cron_job_data(oxii_cron_job_t *data);

/* Phân giải data điều khiển nút nhấn */
int oxii_parse_json_switch_data(const char *data, size_t len);

#ifdef __cplusplus
}
#endif