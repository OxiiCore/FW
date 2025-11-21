//et6034.c
#include "et6034a.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char* TAG = "ET6034A";

static const uint8_t s_led_reg_map[ET6034A_CHANNEL_COUNT] = {
    0x02, // LED0  -> OUT0  (LED_R1)
    0x03, // LED1  -> OUT1  (LED_G1)
    0x04, // LED2  -> OUT2  (LED_R2)
    0x05, // LED3  -> OUT3  (LED_G2)
    0x06, // LED4  -> OUT4  (LED_R3)
    0x07, // LED5  -> OUT5  (LED_G3)
    0x08, // LED6  -> OUT6  (LED_R4)
    0x09, // LED7  -> OUT7  (LED_G4)
    0x0C, // LED8  -> OUT8  (LED_R)
    0x0D, // LED9  -> OUT9  (LED_G)
    0x0E, // LED10 -> OUT10
    0x0F, // LED11 -> OUT11
    0x10, // LED12 -> OUT12
    0x11, // LED13 -> OUT13
    0x12, // LED14 -> OUT14
    0x13  // LED15 -> OUT15
};

static bool s_i2c_initialized = false;

static esp_err_t et6034a_i2c_init_if_needed(void)
{
    if(s_i2c_initialized)
    {
        return ESP_OK;
    }
    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = ET6034A_I2C_SDA_GPIO;
    conf.scl_io_num = ET6034A_I2C_SCL_GPIO;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = ET6034A_I2C_FREQ_HZ;
    conf.clk_flags = 0;

    esp_err_t ret = i2c_param_config(ET6034A_I2C_PORT, &conf);
    if(ret != ESP_OK)
    {
        ESP_LOGE(TAG, "I2C param config failed: %s", esp_err_to_name(ret));
        return ret;
    }

    esp_err_t err = i2c_driver_install(ET6034A_I2C_PORT, conf.mode, 0, 0, 0);
    if(err == ESP_ERR_INVALID_STATE)
    {
        ESP_LOGW(TAG, "I2C driver already installed");
        s_i2c_initialized = true;
        err = ESP_OK;
    }
    if(err != ESP_OK)
    {
        ESP_LOGE(TAG, "I2C driver install failed: %s", esp_err_to_name(err));
        return err;
    }

    s_i2c_initialized = true;
    ESP_LOGI(TAG, "I2C initialized (SDA: %d, SCL: %d, Addr: 0x%02X)",
             ET6034A_I2C_SDA_GPIO,
             ET6034A_I2C_SCL_GPIO,
             ET6034A_I2C_ADDR_7BIT);
    return ESP_OK;
}

static esp_err_t et6034a_write_reg(uint8_t reg, uint8_t value)
{
    esp_err_t err = et6034a_i2c_init_if_needed();
    if(err != ESP_OK)
    {
        return err;
    }
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    if(!cmd)
    {
        ESP_LOGE(TAG, "Failed to create I2C command link");
        return ESP_ERR_NO_MEM;
    }
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ET6034A_I2C_ADDR_7BIT << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, value, true);
    i2c_master_stop(cmd);
    err = i2c_master_cmd_begin(ET6034A_I2C_PORT, cmd, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(cmd);
    if(err != ESP_OK)
    {
        ESP_LOGE(TAG, "I2C write reg 0x%02X failed: %s", reg, esp_err_to_name(err));
    }
    return err;
}

static esp_err_t et6034a_write_regs_seq(uint8_t start_reg,
                                        const uint8_t *data,
                                        size_t len)
{
    if (len == 0) return ESP_OK;

    esp_err_t err = et6034a_i2c_init_if_needed();
    if (err != ESP_OK) return err;

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    if (!cmd) return ESP_ERR_NO_MEM;

    i2c_master_start(cmd);
    i2c_master_write_byte(cmd,
                          (ET6034A_I2C_ADDR_7BIT << 1) | I2C_MASTER_WRITE,
                          true);
    i2c_master_write_byte(cmd, start_reg, true);
    i2c_master_write(cmd, (uint8_t *)data, len, true);
    i2c_master_stop(cmd);

    err = i2c_master_cmd_begin(ET6034A_I2C_PORT, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Write seq from reg 0x%02X len=%d failed: %s",
                 start_reg, (int)len, esp_err_to_name(err));
    }

    return err;
}

// --- Public APIs -----------------------------------------------------------

esp_err_t et6034a_set_shutdown(bool shutdown)
{
    // Reg 0x00: bit0 = shutdown (0 = open, 1 = shutdown)
    uint8_t val = shutdown ? 0x01 : 0x00;
    return et6034a_write_reg(0x00, val);
}

esp_err_t et6034a_set_group_enable(uint8_t mask)
{
    // Reg 0x01: các bit 0..5 enable nhóm LED
    return et6034a_write_reg(0x01, mask & 0x3F);
}

esp_err_t et6034a_set_led(uint8_t channel, uint8_t level)
{
    if (channel >= ET6034A_CHANNEL_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }

    if (level > ET6034A_MAX_LEVEL) {
        level = ET6034A_MAX_LEVEL;
    }

    uint8_t reg = s_led_reg_map[channel];
    return et6034a_write_reg(reg, level & 0x7F);
}

esp_err_t et6034a_set_all(uint8_t level)
{
    if (level > ET6034A_MAX_LEVEL) {
        level = ET6034A_MAX_LEVEL;
    }

    // Ghi từng LED một cho đơn giản (16 byte)
    esp_err_t err = ESP_OK;
    for (uint8_t ch = 0; ch < ET6034A_CHANNEL_COUNT; ++ch) {
        esp_err_t e = et6034a_set_led(ch, level);
        if (e != ESP_OK) {
            err = e;
        }
    }
    return err;
}

esp_err_t et6034a_init(void)
{
    esp_err_t err = et6034a_i2c_init_if_needed();
    if (err != ESP_OK) return err;

    // Đưa chip ra khỏi shutdown
    ESP_ERROR_CHECK(et6034a_set_shutdown(false));

    // Enable tất cả group LED (6 group -> bit0..5 = 1)
    ESP_ERROR_CHECK(et6034a_set_group_enable(0x3F));

    // Tắt toàn bộ LED lúc khởi động
    ESP_ERROR_CHECK(et6034a_all_on());

    ESP_LOGI(TAG, "ET6034A init done");
    return ESP_OK;
}