#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "oxii_app_mpack_data.h"
#include "mpack.h"

static const char *TAG = "APP_MPACK_DATA";

bool oxii_app_mpack_data_encode_device_info(oxii_device_info_t *device_info, 
                                            uint8_t *buffer, size_t buffer_size, 
                                            size_t *out_size)
{
    mpack_writer_t writer;
    mpack_writer_init(&writer, (char *)buffer, buffer_size);

    mpack_start_map(&writer, 3); // 3 key-value pairs

    mpack_write_cstr(&writer, "s");
    mpack_write_cstr(&writer, device_info->serial_number);

    mpack_write_cstr(&writer, "hw");
    mpack_write_u16(&writer, device_info->hw_version);

    mpack_write_cstr(&writer, "fw");
    mpack_write_u16(&writer, device_info->common_version);

    mpack_finish_map(&writer);
    if (mpack_writer_destroy(&writer) != mpack_ok) {
        // handle error
        *out_size = 0;
        return false;
    }
    *out_size = mpack_writer_buffer_used(&writer);
    return true;
}

bool oxii_app_mpack_data_decode_device_info(oxii_device_info_t *device_info, 
                                            uint8_t *buffer, size_t buffer_size,
                                            size_t offset)
{
    uint8_t data[buffer_size - offset];

    for (uint8_t i = 0; i < buffer_size - offset; i++) {
        data[i] = buffer[i + offset];
    }

    mpack_reader_t reader;
    mpack_reader_init_data(&reader, (char *)data, sizeof(data));

    uint8_t map_count = mpack_expect_map(&reader);
    for (uint8_t i = 0; i < map_count; ++i) {
        char key[10] = {0};
        mpack_expect_cstr(&reader, key, sizeof(key));

        if (strcmp(key, "s") == 0) {
            mpack_expect_cstr(&reader, device_info->serial_number, sizeof(device_info->serial_number));
        } else if (strcmp(key, "hw") == 0) {
            device_info->hw_version = mpack_expect_u16(&reader);
        } else if (strcmp(key, "fw") == 0) {
            device_info->common_version = mpack_expect_u16(&reader);
        }
    }
    mpack_done_map(&reader);

    if (mpack_reader_destroy(&reader) != mpack_ok) {
        ESP_LOGE(TAG, "Lỗi khi giải nén dữ liệu.");
        return false;
    }

    return true;
}

bool oxii_app_mpack_data_encode_cronjob(const oxii_cron_job_t *job,
                                        uint8_t *buffer, size_t buffer_size,
                                        size_t *out_size)
{
    if (!job || !buffer || !out_size || buffer_size < 64) { // Kiểm tra tham số đầu vào
        ESP_LOGE(TAG, "oxii_app_mpack_data_encode_cronjob: Lỗi tham số đầu vào");
        if (out_size) *out_size = 0;
        return false;
    }

    mpack_writer_t writer;
    mpack_writer_init(&writer, (char *)buffer, buffer_size);

    // Tính trước số lượng ngày trong tuần được bật
    uint8_t week_count = 0;
    for (uint8_t i = 0; i < 7; i++) {
        if (job->schedule.week_days[i]) week_count++;
    }

    // Tính trước button value
    uint8_t enables = 0, states = 0;
    for (int i = 0; i < MAX_BUTTONS; i++) {
        enables |= (job->buttons[i].enable << i);
        states |= (job->buttons[i].state << i);
    }
    uint8_t button_value = (enables << 4) | states;

    // Bắt đầu map gốc với key "d"
    mpack_start_map(&writer, 1);
    mpack_write_cstr(&writer, "d");

    // Map con chứa các trường của cronjob
    mpack_start_map(&writer, 4); // 4 key-value pairs: i, a, s, b

    // Thêm index và action
    mpack_write_cstr(&writer, "i");
    mpack_write_u8(&writer, job->index);
    mpack_write_cstr(&writer, "a");
    mpack_write_u8(&writer, job->action);

    // Thêm schedule
    mpack_write_cstr(&writer, "s");
    mpack_start_map(&writer, 3); // 3 key-value pairs: e, j, w

    // Thêm enable flag
    mpack_write_cstr(&writer, "e");
    mpack_write_u8(&writer, job->schedule.enable);

    // Thêm mảng j [day, month, hour, minute]
    mpack_write_cstr(&writer, "j");
    mpack_start_array(&writer, 4);
    mpack_write_u8(&writer, job->schedule.day);
    mpack_write_u8(&writer, job->schedule.month);
    mpack_write_u8(&writer, job->schedule.hour);
    mpack_write_u8(&writer, job->schedule.minute);
    mpack_finish_array(&writer);

    // Thêm mảng w chứa các ngày trong tuần
    mpack_write_cstr(&writer, "w");
    mpack_start_array(&writer, week_count);
    for (int i = 0; i < 7; i++) {
        if (job->schedule.week_days[i]) {
            mpack_write_u8(&writer, i);
        }
    }
    mpack_finish_array(&writer);

    mpack_finish_map(&writer); // Kết thúc map schedule

    // Thêm button value
    mpack_write_cstr(&writer, "b");
    mpack_write_u8(&writer, button_value);

    mpack_finish_map(&writer); // Kết thúc map con
    mpack_finish_map(&writer); // Kết thúc map gốc

    if (mpack_writer_destroy(&writer) != mpack_ok) {
        *out_size = 0;
        return false;
    }

    *out_size = mpack_writer_buffer_used(&writer);
    return true;
}

bool oxii_app_mpack_data_decode_cronjob(oxii_cron_job_t *job,
                                       uint8_t *buffer, size_t buffer_size,
                                       size_t offset)
{
    if (!job || !buffer) {
        return false;
    }

    uint8_t data[buffer_size - offset];
    memcpy(data, buffer + offset, buffer_size - offset);

    mpack_reader_t reader;
    mpack_reader_init_data(&reader, (char *)data, sizeof(data));

    // Đọc map gốc với key "d"
    uint8_t root_map_count = mpack_expect_map(&reader);
    if (root_map_count != 1) {
        mpack_reader_destroy(&reader);
        return false;
    }

    char key[10] = {0};
    mpack_expect_cstr(&reader, key, sizeof(key));
    if (strcmp(key, "d") != 0) {
        mpack_reader_destroy(&reader);
        return false;
    }

    // Đọc map con
    uint8_t map_count = mpack_expect_map(&reader);
    if (map_count != 4) {
        mpack_reader_destroy(&reader);
        return false;
    }

    // Đọc các trường
    for (uint8_t i = 0; i < map_count; i++) {
        mpack_expect_cstr(&reader, key, sizeof(key));

        if (strcmp(key, "i") == 0) {
            job->index = mpack_expect_u8(&reader);
        } else if (strcmp(key, "a") == 0) {
            job->action = mpack_expect_u8(&reader);
        } else if (strcmp(key, "s") == 0) {
            // Đọc schedule map
            uint8_t schedule_map_count = mpack_expect_map(&reader);
            if (schedule_map_count != 3) {
                mpack_reader_destroy(&reader);
                return false;
            }

            for (uint8_t j = 0; j < schedule_map_count; j++) {
                mpack_expect_cstr(&reader, key, sizeof(key));

                if (strcmp(key, "e") == 0) {
                    job->schedule.enable = mpack_expect_u8(&reader);
                } else if (strcmp(key, "j") == 0) {
                    uint8_t array_count = mpack_expect_array(&reader);
                    if (array_count != 4) {
                        mpack_reader_destroy(&reader);
                        return false;
                    }
                    job->schedule.day = mpack_expect_u8(&reader);
                    job->schedule.month = mpack_expect_u8(&reader);
                    job->schedule.hour = mpack_expect_u8(&reader);
                    job->schedule.minute = mpack_expect_u8(&reader);
                    mpack_done_array(&reader);
                } else if (strcmp(key, "w") == 0) {
                    uint8_t week_count = mpack_expect_array(&reader);
                    memset(job->schedule.week_days, 0, sizeof(job->schedule.week_days));
                    for (uint8_t k = 0; k < week_count; k++) {
                        uint8_t day = mpack_expect_u8(&reader);
                        if (day < 7) {
                            job->schedule.week_days[day] = 1;
                        }
                    }
                    mpack_done_array(&reader);
                }
            }
            mpack_done_map(&reader);
        } else if (strcmp(key, "b") == 0) {
            uint8_t button_value = mpack_expect_u8(&reader);
            uint8_t enables = (button_value >> 4) & 0x0F;
            uint8_t states = button_value & 0x0F;

            for (int j = 0; j < MAX_BUTTONS; j++) {
                job->buttons[j].enable = (enables >> j) & 0x01;
                job->buttons[j].state = (states >> j) & 0x01;
            }
        }
    }

    mpack_done_map(&reader);
    mpack_done_map(&reader);

    if (mpack_reader_destroy(&reader) != mpack_ok) {
        ESP_LOGE(TAG, "Lỗi khi giải nén dữ liệu cronjob.");
        return false;
    }

    return true;
}

void oxii_print_cronjob_data(oxii_cron_job_t *data)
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