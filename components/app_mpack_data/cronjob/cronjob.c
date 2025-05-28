#include "cronjob.h"
#include "cJSON.h"

bool oxii_cronjob_parse_from_json(const char *json_string, oxii_cron_job_t *new_job)
{
    if (json_string == NULL) {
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

    cJSON_Delete(json);
    return true;
}

char* oxii_cronjob_convert_to_json(const oxii_cron_job_t *job)
{
    if (job == NULL) {
        return NULL;
    }

    // Tạo root object
    cJSON *root = cJSON_CreateObject();
    cJSON *d = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "d", d);

    // Thêm index
    cJSON_AddNumberToObject(d, "i", job->index);

    // Thêm action
    cJSON_AddNumberToObject(d, "a", job->action);

    // Tạo button value từ struct
    uint8_t enables = 0;
    uint8_t states = 0;
    for (int i = 0; i < MAX_BUTTONS; i++) {
        enables |= (job->buttons[i].enable << i);
        states |= (job->buttons[i].state << i);
    }
    uint8_t button_value = (enables << 4) | states;
    cJSON_AddNumberToObject(d, "b", button_value);

    // Tạo schedule object
    cJSON *s = cJSON_CreateObject();
    cJSON_AddItemToObject(d, "s", s);

    // Thêm enable flag
    cJSON_AddNumberToObject(s, "e", job->schedule.enable);

    // Tạo mảng j chứa [day, month, hour, minute]
    cJSON *j = cJSON_CreateArray();
    cJSON_AddItemToObject(s, "j", j);
    cJSON_AddItemToArray(j, cJSON_CreateNumber(job->schedule.day));
    cJSON_AddItemToArray(j, cJSON_CreateNumber(job->schedule.month));
    cJSON_AddItemToArray(j, cJSON_CreateNumber(job->schedule.hour));
    cJSON_AddItemToArray(j, cJSON_CreateNumber(job->schedule.minute));

    // Tạo mảng w chứa các ngày trong tuần
    cJSON *w = cJSON_CreateArray();
    cJSON_AddItemToObject(s, "w", w);
    for (int i = 0; i < 7; i++) {
        if (job->schedule.week_days[i]) {
            cJSON_AddItemToArray(w, cJSON_CreateNumber(i));
        }
    }

    // Chuyển đổi thành chuỗi JSON
    char *json_string = cJSON_Print(root);
    
    // Giải phóng bộ nhớ
    cJSON_Delete(root);

    return json_string;
}