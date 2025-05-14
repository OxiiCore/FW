#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "cJSON.h"
#include "mqtt_parse_data.h"

bool mqtt_parse_cronjob_data(const char *json_string, oxii_cronjob_t *data)
{
    if (json_string == NULL || data == NULL) {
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
        data->index = i->valueint;
    }

    // Parse action 'a'
    cJSON *a = cJSON_GetObjectItem(d, "a");
    if (cJSON_IsNumber(a)) {
        data->action = a->valueint;
    }

    // Parse button 'b'
    cJSON *b = cJSON_GetObjectItem(d, "b");
    if (cJSON_IsNumber(b)) {
        data->button = b->valueint;
    }

    // Parse schedule 's'
    cJSON *s = cJSON_GetObjectItem(d, "s");
    if (s != NULL) {
        // Parse enable flag 'e'
        cJSON *e = cJSON_GetObjectItem(s, "e");
        if (cJSON_IsNumber(e)) {
            data->schedule.enable = e->valueint;
        }

        // Parse schedule array 'j' containing [month, day, hour, minute]
        cJSON *j = cJSON_GetObjectItem(s, "j");
        if (cJSON_IsArray(j) && cJSON_GetArraySize(j) >= 4) {
            data->schedule.month = cJSON_GetArrayItem(j, 0)->valueint;
            data->schedule.day = cJSON_GetArrayItem(j, 1)->valueint;
            data->schedule.hour = cJSON_GetArrayItem(j, 2)->valueint;
            data->schedule.minute = cJSON_GetArrayItem(j, 3)->valueint;
        }

        // Parse week array 'w' containing days of week (0: Sunday, 1: Monday, ...)
        cJSON *w = cJSON_GetObjectItem(s, "w");
        if (cJSON_IsArray(w)) {
            // Đặt tất cả các ngày trong tuần thành 0 (không hoạt động)
            memset(data->schedule.week_days, 0, sizeof(data->schedule.week_days));
            
            // Đặt các ngày được chỉ định trong mảng thành 1 (hoạt động)
            int array_size = cJSON_GetArraySize(w);
            for (int i = 0; i < array_size; i++) {
                cJSON *item = cJSON_GetArrayItem(w, i);
                if (cJSON_IsNumber(item)) {
                    int day_index = item->valueint;
                    if (day_index >= 0 && day_index < 7) {
                        data->schedule.week_days[day_index] = 1;
                    }
                }
            }
        }
    }

    cJSON_Delete(json);
    return true;
}

void mqtt_print_cronjob_data(oxii_cronjob_t *data)
{
    if (data == NULL) {
        return;
    }

    printf("Index: %d\n", data->index);
    printf("Action: %d\n", data->action);
    printf("Button: %d\n", data->button);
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
