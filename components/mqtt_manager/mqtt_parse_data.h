#ifndef MQTT_PARSE_DATA_H
#define MQTT_PARSE_DATA_H

#include <stdbool.h>

typedef struct {
    int index;
    int action;
    struct {
        int enable;
        int month;
        int day;
        int hour;
        int minute;
        int week_days[7];  // 0: Sunday, 1: Monday, ...
    } schedule;
    int button;
} mqtt_data_t;

/**
 * @brief Phân tích chuỗi JSON và lưu dữ liệu vào struct
 * 
 * @param json_string Chuỗi JSON cần phân tích
 * @param data Con trỏ đến struct mqtt_data_t để lưu kết quả
 * @return true nếu phân tích thành công, false nếu thất bại
 */
bool mqtt_parse_json_data(const char *json_string, mqtt_data_t *data);

/**
 * @brief In ra thông tin của dữ liệu MQTT
 * 
 * @param data Con trỏ đến struct mqtt_data_t chứa dữ liệu cần in
 */
void mqtt_print_data(mqtt_data_t *data);

#endif /* MQTT_PARSE_DATA_H */ 