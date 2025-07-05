#include "cronjob.h"
#include "cJSON.h"
#include "oxii_database.h"
#include "esp_log.h"

// Lưu ý loại bỏ trường d{} của JSON
bool oxii_cronjob_parse_from_json(const char *json_string, size_t length, oxii_cron_job_t *new_job)
{
    if (json_string == NULL || length == 0) {
        ESP_LOGW("CRONJOB", "❌ JSON string NULL hoặc length = 0");
        return false;
    }

    // Tạo bản copy với null terminal
    char *json_copy = malloc(length + 1);
    if (json_copy == NULL) {
        ESP_LOGE("CRONJOB", "❌ Không thể allocate memory cho JSON copy");
        return false;
    }
    memcpy(json_copy, json_string, length);
    json_copy[length] = '\0';

    // Parse JSON
    cJSON *json = cJSON_Parse(json_copy);
    
    // Giải phóng bộ nhớ tạm
    free(json_copy);
    
    if (json == NULL) {
        ESP_LOGE("CRONJOB", "❌ JSON parse failed");
        return false;
    }

    ESP_LOGI("CRONJOB", "✅ JSON parse thành công");

    // Kiểm tra và lấy dữ liệu từ trường "d" nếu có
    cJSON *d = cJSON_GetObjectItem(json, "d");
    if (d != NULL) {
        ESP_LOGI("CRONJOB", "🔍 Tìm thấy trường 'd', tìm trường 'cmd' bên trong");
        // Nếu có trường "d", lấy dữ liệu từ trường "cmd" bên trong
        cJSON *cmd = cJSON_GetObjectItem(d, "cmd");
        if (cmd != NULL) {
            json = cmd;  // Sử dụng cmd làm root object để parse
            ESP_LOGI("CRONJOB", "✅ Sử dụng cmd object làm root để parse");
        } else {
            ESP_LOGW("CRONJOB", "⚠️ Có trường 'd' nhưng không có trường 'cmd'");
        }
    } else {
        ESP_LOGI("CRONJOB", "🔍 Không có trường 'd', parse trực tiếp root object");
    }

    // Parse index 'i'
    cJSON *i = cJSON_GetObjectItem(json, "i");
    if (cJSON_IsNumber(i)) {
        new_job->index = i->valueint;
        ESP_LOGI("CRONJOB", "✅ Parse index: %d", new_job->index);
    } else {
        ESP_LOGW("CRONJOB", "⚠️ Không tìm thấy hoặc không phải số cho trường 'i'");
    }

    // Parse action 'a'
    cJSON *a = cJSON_GetObjectItem(json, "a");
    if (cJSON_IsNumber(a)) {
        new_job->action = a->valueint;
        ESP_LOGI("CRONJOB", "✅ Parse action: %d", new_job->action);
    } else {
        ESP_LOGW("CRONJOB", "⚠️ Không tìm thấy hoặc không phải số cho trường 'a'");
    }

    // Parse button 'b'
    cJSON *b = cJSON_GetObjectItem(json, "b");
    if (cJSON_IsNumber(b)) {
        uint8_t button_value = (uint8_t)(b->valueint & 0xFF);  // Chỉ lấy 8 bit cuối
        
        // Lấy 4 bit MSB cho enable các button
        uint8_t enables = (button_value >> 4) & 0x0F;
        // Lấy 4 bit LSB cho trạng thái các button
        uint8_t states = button_value & 0x0F;
        
        // Phân tích từng bit cho mỗi button
        for (int i = 0; i < 4; i++) {
            new_job->buttons[i].enable = (enables >> i) & 0x01;
            new_job->buttons[i].state = (states >> i) & 0x01;
        }
        ESP_LOGI("CRONJOB", "✅ Parse button: value=0x%02X, enables=0x%01X, states=0x%01X", 
                button_value, enables, states);
    } else {
        ESP_LOGW("CRONJOB", "⚠️ Không tìm thấy hoặc không phải số cho trường 'b'");
    }

    // Parse schedule 's'
    cJSON *s = cJSON_GetObjectItem(json, "s");
    if (s != NULL) {
        ESP_LOGI("CRONJOB", "✅ Tìm thấy trường 's'");
        
        // Parse enable flag 'e'
        cJSON *e = cJSON_GetObjectItem(s, "e");
        if (cJSON_IsNumber(e)) {
            new_job->schedule.enable = e->valueint;
            ESP_LOGI("CRONJOB", "✅ Parse schedule.enable: %d", new_job->schedule.enable);
        } else {
            ESP_LOGW("CRONJOB", "⚠️ Không tìm thấy hoặc không phải số cho trường 'e'");
        }

        // Parse schedule array 'j' containing [day, month, hour, minute]
        cJSON *j = cJSON_GetObjectItem(s, "j");
        if (cJSON_IsArray(j) && cJSON_GetArraySize(j) >= 4) {
            new_job->schedule.day = cJSON_GetArrayItem(j, 0)->valueint;
            new_job->schedule.month = cJSON_GetArrayItem(j, 1)->valueint;
            new_job->schedule.hour = cJSON_GetArrayItem(j, 2)->valueint;
            new_job->schedule.minute = cJSON_GetArrayItem(j, 3)->valueint;
            ESP_LOGI("CRONJOB", "✅ Parse schedule: day=%d, month=%d, hour=%d, minute=%d", 
                    new_job->schedule.day, new_job->schedule.month, 
                    new_job->schedule.hour, new_job->schedule.minute);
        } else {
            ESP_LOGW("CRONJOB", "⚠️ Không tìm thấy hoặc không đủ phần tử cho trường 'j'");
        }

        // Parse week array 'w' containing days of week (0: Sunday, 1: Monday, ...)
        cJSON *w = cJSON_GetObjectItem(s, "w");
        // Đặt tất cả các ngày trong tuần thành 0 (không hoạt động)
        memset(new_job->schedule.week_days, 0, sizeof(new_job->schedule.week_days));
        if (cJSON_IsArray(w)) {
            // Đặt các ngày được chỉ định trong mảng thành 1 (hoạt động)
            int array_size = cJSON_GetArraySize(w);
            ESP_LOGI("CRONJOB", "✅ Parse week_days array, size=%d", array_size);
            for (int i = 0; i < array_size; i++) {
                cJSON *item = cJSON_GetArrayItem(w, i);
                if (cJSON_IsNumber(item)) {
                    int day_index = item->valueint;
                    if (day_index >= 0 && day_index < 7) {
                        new_job->schedule.week_days[day_index] = 1;
                        ESP_LOGI("CRONJOB", "  Week day %d enabled", day_index);
                    }
                }
            }
        } else {
            ESP_LOGW("CRONJOB", "⚠️ Không tìm thấy hoặc không phải array cho trường 'w'");
        }
    } else {
        ESP_LOGW("CRONJOB", "⚠️ Không tìm thấy trường 's'");
    }

    cJSON_Delete(json);
    ESP_LOGI("CRONJOB", "✅ Cronjob parse thành công");
    return true;
}

char* oxii_cronjob_convert_to_json(const oxii_cron_job_t *job)
{
    if (job == NULL) {
        return NULL;
    }

    // Tạo root object
    cJSON *root = cJSON_CreateObject();

    // Thêm index
    cJSON_AddNumberToObject(root, "i", job->index);

    // Thêm action
    cJSON_AddNumberToObject(root, "a", job->action);

    // Tạo button value từ struct
    uint8_t enables = 0;
    uint8_t states = 0;
    for (int i = 0; i < 4; i++) {
        enables |= (job->buttons[i].enable << i);
        states |= (job->buttons[i].state << i);
    }
    uint8_t button_value = (enables << 4) | states;
    cJSON_AddNumberToObject(root, "b", button_value);

    // Tạo schedule object
    cJSON *s = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "s", s);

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

// Kiểm tra cronjob đã tới thời gian thực thi chưa với độ chính xác giây
bool oxii_cronjob_check_time(oxii_cron_job_t *job, struct tm time_info)
{
    if (!job->action || !job->schedule.enable) {
        return false;
    }

    // Chỉ trigger trong 31s đầu của phút để đảm bảo lệch tối đa 31s
    // Điều này phù hợp với chu kỳ Gateway 30s và Node 31s
    if (time_info.tm_sec > 31) {
        return false;
    }

    if (job->schedule.day) {
        // Lịch một lần theo ngày cụ thể
        if (time_info.tm_hour == job->schedule.hour && 
            time_info.tm_min == job->schedule.minute) {
            // tm_mon bắt đầu từ số 0 nên phải +1
            if (job->schedule.month == (time_info.tm_mon+1) &&
                job->schedule.day == time_info.tm_mday) {
                job->schedule.enable = 0;  // Disable sau khi thực hiện
                ESP_LOGI("CRONJOB", "✅ One-time cronjob triggered: %02d/%02d %02d:%02d:%02d", 
                        job->schedule.month, job->schedule.day, 
                        time_info.tm_hour, time_info.tm_min, time_info.tm_sec);
                return true;
            }
        }
    } else {
        // Lịch hàng tuần
        // Chủ nhật bắt đầu từ số 0 [0,2,3]: chủ nhật, thứ 3, thứ 4
        for (size_t j = 0; j < 7; j++) {
            if (job->schedule.week_days[j] && j == time_info.tm_wday) {
                if (time_info.tm_hour == job->schedule.hour && 
                    time_info.tm_min == job->schedule.minute) {
                    ESP_LOGI("CRONJOB", "✅ Weekly cronjob triggered: Day %zu, %02d:%02d:%02d", 
                            j, time_info.tm_hour, time_info.tm_min, time_info.tm_sec);
                    return true;
                }
            }
        }
    }
    
    return false;
}

bool oxii_cronjob_add_to_list(oxii_cron_job_t *cronjob_list, const oxii_cron_job_t *job)
{
    if (cronjob_list == NULL || job == NULL) {
        return false;
    }

    // Kiểm tra index hợp lệ
    if (job->index == 0 || job->index > OXII_CRONJOB_MAX_LENGTH) {
        return false;
    }

    // Copy nội dung vào vị trí tương ứng trong list
    memcpy(&cronjob_list[job->index - 1], job, sizeof(oxii_cron_job_t));
    return true;
}

void oxii_cronjob_get_list_from_database(oxii_cron_job_t *cronjob_list)
{
    if (cronjob_list == NULL) {
        return;
    }

    for (size_t i = 0; i < OXII_CRONJOB_MAX_LENGTH; i++) {
        char key[10] = {0};
        sprintf(key, "CRONJOB_%d", i);
        oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_CRONJOB, key, &cronjob_list[i]);
    }
}

void oxii_cronjob_write_list_to_database(oxii_cron_job_t *cronjob_list)
{
    if (cronjob_list == NULL) {
        return;
    }

    for (size_t i = 0; i < OXII_CRONJOB_MAX_LENGTH; i++) {
        char key[10] = {0};
        sprintf(key, "CRONJOB_%d", i);  
        oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_CRONJOB, key, &cronjob_list[i], sizeof(oxii_cron_job_t));
    }
}
