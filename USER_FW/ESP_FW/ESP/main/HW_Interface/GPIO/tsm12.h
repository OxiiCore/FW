#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Mức cảm ứng đọc được từ TSM12
typedef enum {
    TSM12_LEVEL_NONE = 0,
    TSM12_LEVEL_LOW  = 1,
    TSM12_LEVEL_MID  = 2,
    TSM12_LEVEL_HIGH = 3,
} tsm12_level_t;

/**
 * @brief Khởi tạo TSM12 + ET6034A + tạo task:
 *        - Init I2C (SDA=3, SCL=10)
 *        - Bật TSM12 (I2C_EN = GPIO0)
 *        - Init LED driver ET6034A
 *        - Tắt tất cả LED
 *        - Tạo task đọc touch & điều khiển LED
 *
 * Gọi 1 lần trong app_main là đủ.
 */
esp_err_t tsm12_init_with_led(void);
void tsm12_set_touch_lock(uint8_t state);

#ifdef __cplusplus
}
#endif
