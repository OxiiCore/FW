#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "esp_log.h"

#include "oxii_parse_json.h"

static const char *TAG = "Parse Json";

bool oxii_parse_json_cron_job(const char *json_string, struct cron_job_list *list, oxii_cron_job_t *new_job)
{
    if (json_string == NULL || list == NULL) {
        return false;
    }

    // Parse JSON
    cJSON *json = cJSON_Parse(json_string);
    if (json == NULL) {
        return false;
    }

    // Get root object 'd'
    cJSON *d = cJSON_GetObjectItem(json, "d");
    if (d == NULL) {
        cJSON_Delete(json);
        return false;
    }

    // Parse index 'i'
    cJSON *i = cJSON_GetObjectItem(d, "i");
    if (cJSON_IsNumber(i)) {
        new_job->index = i->valueint;
    }

    // Parse action 'a'
    cJSON *a = cJSON_GetObjectItem(d, "a");
    if (cJSON_IsNumber(a)) {
        new_job->action = a->valueint;
    }

    // Parse button 'b'
    cJSON *b = cJSON_GetObjectItem(d, "b");
    if (cJSON_IsNumber(b)) {
        uint8_t button_value = (uint8_t)(b->valueint & 0xFF);  // Chỉ lấy 8 bit cuối
        
        // Lấy 4 bit MSB cho enable các button
        uint8_t enables = (button_value >> 4) & 0x0F;
        // Lấy 4 bit LSB cho trạng thái các button
        uint8_t states = button_value & 0x0F;
        
        // Phân tích từng bit cho mỗi button
        for (int i = 0; i < MAX_BUTTONS; i++) {
            new_job->buttons[i].enable = (enables >> i) & 0x01;
            new_job->buttons[i].state = (states >> i) & 0x01;
        }
    }

    // Parse schedule 's'
    cJSON *s = cJSON_GetObjectItem(d, "s");
    if (s != NULL) {
        // Parse enable flag 'e'
        cJSON *e = cJSON_GetObjectItem(s, "e");
        if (cJSON_IsNumber(e)) {
            new_job->schedule.enable = e->valueint;
        }

        // Parse schedule array 'j' containing [day, month, hour, minute]
        cJSON *j = cJSON_GetObjectItem(s, "j");
        if (cJSON_IsArray(j) && cJSON_GetArraySize(j) >= 4) {
            new_job->schedule.day = cJSON_GetArrayItem(j, 0)->valueint;
            new_job->schedule.month = cJSON_GetArrayItem(j, 1)->valueint;
            new_job->schedule.hour = cJSON_GetArrayItem(j, 2)->valueint;
            new_job->schedule.minute = cJSON_GetArrayItem(j, 3)->valueint;
        }

        // Parse week array 'w' containing days of week (0: Sunday, 1: Monday, ...)
        cJSON *w = cJSON_GetObjectItem(s, "w");
        // Đặt tất cả các ngày trong tuần thành 0 (không hoạt động)
        memset(new_job->schedule.week_days, 0, sizeof(new_job->schedule.week_days));
        if (cJSON_IsArray(w)) {
            // Đặt các ngày được chỉ định trong mảng thành 1 (hoạt động)
            int array_size = cJSON_GetArraySize(w);
            for (int i = 0; i < array_size; i++) {
                cJSON *item = cJSON_GetArrayItem(w, i);
                if (cJSON_IsNumber(item)) {
                    int day_index = item->valueint;
                    if (day_index >= 0 && day_index < 7) {
                        new_job->schedule.week_days[day_index] = 1;
                    }
                }
            }
        }
    }

    // Thêm hoặc cập nhật job vào danh sách
    oxii_cron_job_add(list, new_job);

    cJSON_Delete(json);
    return true;
}

void oxii_print_cron_job_data(oxii_cron_job_t *data)
{
    if (data == NULL) {
        return;
    }

    printf("Index: %d\n", data->index);
    printf("Action: %d\n", data->action);
    printf("Buttons:\n");
    for (int i = 0; i < MAX_BUTTONS; i++) {
        printf("  Button %d: Enable=%d, State=%d\n", 
               i + 1, data->buttons[i].enable, data->buttons[i].state);
    }
    printf("Schedule:\n");
    printf("  Enable: %d\n", data->schedule.enable);
    printf("  Time: Month=%d, Day=%d, Hour=%d, Minute=%d\n",
           data->schedule.month, data->schedule.day, data->schedule.hour, data->schedule.minute);
    printf("  Week days: ");
    for (int i = 0; i < 7; i++) {
        printf("%d ", data->schedule.week_days[i]);
    }
    printf("\n");
}


int oxii_parse_json_switch_data(const char *data, size_t len)
{
    int status = -1;

    if (!data || len == 0) {
        ESP_LOGW(TAG, "Dữ liệu JSON rỗng");
        return status;
    }

    char json_str[128] = {0};  // Buffer tạm có '\0'
    size_t copy_len = len < sizeof(json_str) - 1 ? len : sizeof(json_str) - 1;
    memcpy(json_str, data, copy_len);
    json_str[copy_len] = '\0';

    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ JSON parse failed");
        return status;
    }

    cJSON *d_value = cJSON_GetObjectItem(root, "d");
    if (cJSON_IsNumber(d_value)) {
        status = d_value->valueint;
    } else {
        ESP_LOGW(TAG, "⚠️ Không có 'd' hoặc không phải số");
    }

    cJSON_Delete(root);
    return status;
}

int oxii_parse_json_string_to_child_topic(const char *topic,
                                            size_t topic_len,
                                            oxii_mqtt_topic_info_t *info)
{
    if (!topic || !info || topic_len == 0) return -1;

    memset(info, 0, sizeof(oxii_mqtt_topic_info_t));

    int part_index = 0;
    size_t start = 0;

    for (size_t i = 0; i <= topic_len; ++i) {
        if (i == topic_len || topic[i] == '/') {
            size_t len = i - start;

            const char *segment = &topic[start];

            switch (part_index) {
                case 1: // device_id
                    if (len < sizeof(info->device_id)) {
                        memcpy(info->device_id, segment, len);
                        info->device_id[len] = '\0';
                    }
                    break;
                case 4: // phải là "CP" hoặc "CC"
                    if (len != 2) {
                        return -2; // Độ dài không hợp lệ
                    }
                    if (segment[0] == 'C' && segment[1] == 'C') {
                        return 1; // Return ngay nếu là CC
                    }
                    if (!(segment[0] == 'C' && segment[1] == 'P')) {
                        return -2; // Không phải CP, bỏ qua
                    }
                    break;
                case 5: // cp_id
                    if (len < sizeof(info->cp_id)) {
                        memcpy(info->cp_id, segment, len);
                        info->cp_id[len] = '\0';
                    }
                    break;
                case 6: // func_name
                    if (len < sizeof(info->func_name)) {
                        memcpy(info->func_name, segment, len);
                        info->func_name[len] = '\0';
                    }
                    break;
                default:
                    break;
            }

            part_index++;
            start = i + 1;
        }
    }

    // Kiểm tra các phần bắt buộc đã được gán
    if (info->device_id[0] == '\0' || info->cp_id[0] == '\0' || info->func_name[0] == '\0') {
        return -3; // Thiếu phần cần thiết
    }

    return 0;
}


