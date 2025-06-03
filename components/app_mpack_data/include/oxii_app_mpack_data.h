#pragma once

#include "oxii_database.h"
#include <stdbool.h>
#include <stdint.h>
#include "sys/queue.h"

#include "cronjob.h"
#include "tid_json.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Parse Json CronJob Data ----------------------------------------------------*/

// Nén thông tin device info
bool oxii_app_mpack_data_encode_device_info(oxii_device_info_t *device_info, 
                                            uint8_t *buffer, size_t buffer_size, 
                                            size_t *out_size);

// Giải nén thông tin device info
// offset: vị trí bắt đầu giải nén
bool oxii_app_mpack_data_decode_device_info(oxii_device_info_t *device_info, 
                                            uint8_t *buffer, size_t buffer_size, size_t offset);

// Nén thông tin từ cronjob
bool oxii_app_mpack_data_encode_cronjob(const oxii_cron_job_t *job,
                                        uint8_t *buffer, size_t buffer_size,
                                        size_t *out_size);

// Giải nén thông tin từ cronjob
bool oxii_app_mpack_data_decode_cronjob(oxii_cron_job_t *job,
                                       uint8_t *buffer, size_t buffer_size,
                                       size_t offset);

// In thông tin cronjob
void oxii_print_cronjob_data(oxii_cron_job_t *data);

#ifdef __cplusplus
}
#endif
