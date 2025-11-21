// et6034a.h
#pragma

#include "stdint.h"
#include "stdbool.h"
#include "esp_err.h"
#include "driver/i2c.h"


#ifdef __cplusplus
extern "C" {
#endif
#define ET6034A_I2C_ADDR_8BIT   0x46
#define ET6034A_I2C_ADDR_7BIT   (ET6034A_I2C_ADDR_8BIT >> 1) // 0x23

//I2C master config 
#define ET6034A_I2C_PORT       I2C_NUM_0
#define ET6034A_I2C_SDA_GPIO   3
#define ET6034A_I2C_SCL_GPIO   10 
#define ET6034A_I2C_FREQ_HZ    100000

#define ET6034A_CHANNEL_COUNT  16
#define ET6034A_MAX_LEVEL      0x7F

//Init 
esp_err_t et6034a_init(void);

// Bật/tắt shutdown toàn chip
esp_err_t et6034a_set_shutdown(bool shutdown);
esp_err_t et6034a_set_group_enable(uint8_t mask);
esp_err_t et6034a_set_led(uint8_t channel, uint8_t level);
esp_err_t et6034a_set_all(uint8_t level);
static inline esp_err_t et6034a_all_off(void)
{
    return et6034a_set_all(0);
}
static inline esp_err_t et6034a_all_on(void)
{
    return et6034a_set_all(ET6034A_MAX_LEVEL);
}

#ifdef __cplusplus
}
#endif