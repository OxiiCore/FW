#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char device_id[20];     // Serial number
    char cp_id[5];          // index
    char func_name[32];     // Function Name
} oxii_mqtt_topic_info_t;

typedef struct {
    uint8_t index;
    uint8_t action;
    struct {
        uint8_t enable;
        uint8_t month;
        uint8_t day;
        uint8_t hour;
        uint8_t minute;
        uint8_t week_days[7];  // 0: Sunday, 1: Monday, ...
    } schedule;
    uint16_t button;
} oxii_cron_job_t;

/*--------------------------------------------------------- */
/* Phân giải chuỗi subcribe topic thành các topic con */
int oxii_parse_json_string_to_child_topic(const char *topic, size_t topic_len, oxii_mqtt_topic_info_t *info);

/* Phần giải data từ cronjob Json ra struct */
bool oxii_parse_json_cron_job(const char *json_string, oxii_cron_job_t *data);
void oxii_print_cron_job_data(oxii_cron_job_t *data);

/* Phân giải data điều khiển nút nhấn */
int oxii_parse_json_switch_data(const char *data, size_t len);

#ifdef __cplusplus
}
#endif