#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Khởi tạo oxii mqtt manager
 */
void oxii_mqtt_manager_init(char *client_id);

/**
 * @brief Deinit oxii mqtt manager
 * 
 * @return esp_err_t 
 */
esp_err_t oxii_mqtt_manager_deinit(void);

/**
 * @brief Gửi dữ liệu lên AWS IoT
 * 
 * @param data Dữ liệu cần gửi
 * @param len Độ dài dữ liệu
 * @return esp_err_t 
 */
esp_err_t oxii_mqtt_manager_publish(const char* data, int len);

#ifdef __cplusplus
}
#endif