#include "tsm12.h"

#include "driver/i2c.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "et6034a.h"   // driver LED

// ========= LOG =========
static const char *TAG = "TSM12_TOUCH_LED";

#ifndef DISABLE_LOG_ALL
#define TSM12_LOG_ON
#endif

#ifdef TSM12_LOG_ON
#define log_i(fmt, ...)   ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define log_e(fmt, ...)   ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#define log_w(fmt, ...)   ESP_LOGW(TAG, fmt, ##__VA_ARGS__)
#else
#define log_i(...)
#define log_e(...)
#define log_w(...)
#endif

// ========= HW CONFIG =========

// I2C dùng chung với ET6034A
#define TSM12_I2C_PORT       I2C_NUM_0
#define TSM12_I2C_SDA_GPIO   3       // ESP_IO3_SDA
#define TSM12_I2C_SCL_GPIO   10      // ESP_IO10_SCL
#define TSM12_I2C_FREQ_HZ    400000  // 400 kHz

// EN + INT
#define TSM12_EN_GPIO        0       // TCH_EN -> I2C_EN (active LOW theo schematic)
#define TSM12_INT_GPIO       1       // TCH_INT (chưa dùng, chỉ log)

// ID_SEL = 0 -> 8-bit addr 0xD0 -> 7-bit addr 0x68
#define TSM12_I2C_ADDR       0x68

// Register map (theo tài liệu tham khảo)
#define TSM12_REG_SENS1      0x02  // Sensitivity channel 1
#define TSM12_REG_SENS2      0x03  // Sensitivity channel 2
#define TSM12_REG_SENS3      0x04  // Sensitivity channel 3
#define TSM12_REG_SENS4      0x05  // Sensitivity channel 4
#define TSM12_REG_SENS5      0x06  // Sensitivity channel 5
#define TSM12_REG_SENS6      0x07  // Sensitivity channel 6

#define TSM12_REG_CTRL1      0x08  // Control register 1
#define TSM12_REG_CTRL2      0x09  // Control register 2

#define TSM12_REG_REF_RST1   0x0A  // Reference Reset 1
#define TSM12_REG_REF_RST2   0x0B  // Reference Reset 2

#define TSM12_REG_CH_HOLD1   0x0C  // Channel Hold 1
#define TSM12_REG_CH_HOLD2   0x0D  // Channel Hold 2

#define TSM12_REG_CAL_HOLD1  0x0E  // Calibration Hold 1
#define TSM12_REG_CAL_HOLD2  0x0F  // Calibration Hold 2

#define TSM12_REG_OUTPUT1    0x10  // Output register 1 (CS1-4)
#define TSM12_REG_OUTPUT2    0x11  // Output register 2 (CS5-8)
#define TSM12_REG_OUTPUT3    0x12  // Output register 3 (CS9-12)

// ========= TOUCH <-> LED =========
#define TOUCH_CHANNEL_COUNT      4
#define LED_BRIGHTNESS_ON        0x7F
#define LED_BRIGHTNESS_OFF       0x00
#define TOUCH_POLL_INTERVAL_MS   50

static const uint8_t s_touch_to_led_map[TOUCH_CHANNEL_COUNT] = {
    0, 1, 2, 3
};

static bool s_i2c_inited   = false;
static bool s_task_started = false;
static TaskHandle_t s_task_handle = NULL;

// ========= I2C HELPERS =========

static esp_err_t tsm12_i2c_init_if_needed(void)
{
    if (s_i2c_inited) return ESP_OK;

    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = TSM12_I2C_SDA_GPIO;
    conf.scl_io_num = TSM12_I2C_SCL_GPIO;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = TSM12_I2C_FREQ_HZ;
    conf.clk_flags = 0;

    esp_err_t err = i2c_param_config(TSM12_I2C_PORT, &conf);
    if (err != ESP_OK) {
        log_e("i2c_param_config failed: %s", esp_err_to_name(err));
        return err;
    }

    err = i2c_driver_install(TSM12_I2C_PORT, conf.mode, 0, 0, 0);
    if (err == ESP_ERR_INVALID_STATE || err == ESP_FAIL) {
        // Driver đã được install bởi module khác (ví dụ ET6034A) - đây là trường hợp bình thường
        log_w("I2C driver already installed by another module, reusing shared bus");
        s_i2c_inited = true;
        return ESP_OK;
    }
    if (err != ESP_OK) {
        log_e("i2c_driver_install failed: %s", esp_err_to_name(err));
        return err;
    }

    s_i2c_inited = true;
    log_i("I2C init OK (SDA=%d, SCL=%d)", TSM12_I2C_SDA_GPIO, TSM12_I2C_SCL_GPIO);
    return ESP_OK;
}

static esp_err_t tsm12_write_reg(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = { reg, val };
    return i2c_master_write_to_device(
        TSM12_I2C_PORT,
        TSM12_I2C_ADDR,
        buf,
        2,
        pdMS_TO_TICKS(50));
}

static esp_err_t tsm12_read_regs(uint8_t reg, uint8_t *data, size_t len)
{
    return i2c_master_write_read_device(
        TSM12_I2C_PORT,
        TSM12_I2C_ADDR,
        &reg,
        1,
        data,
        len,
        pdMS_TO_TICKS(50));
}

static esp_err_t tsm12_read_all_levels(tsm12_level_t levels[12])
{
    if (!levels) return ESP_ERR_INVALID_ARG;

    uint8_t r[3] = {0};
    esp_err_t err = tsm12_read_regs(TSM12_REG_OUTPUT1, r, 3);
    if (err != ESP_OK) {
        log_e("Read OUTPUT1-3 failed: %s", esp_err_to_name(err));
        return err;
    }

    // Mỗi channel 2 bit (CS1..CS12), LED logic chỉ cần != 0 là coi như có chạm
    // Theo datasheet: OUTPUT1 = CS1-4, OUTPUT2 = CS5-8, OUTPUT3 = CS9-12
    levels[0]  = (tsm12_level_t)((r[0] >> 0) & 0x03);  // CS1
    levels[1]  = (tsm12_level_t)((r[0] >> 2) & 0x03);  // CS2
    levels[2]  = (tsm12_level_t)((r[0] >> 4) & 0x03);  // CS3
    levels[3]  = (tsm12_level_t)((r[0] >> 6) & 0x03);  // CS4

    levels[4]  = (tsm12_level_t)((r[1] >> 0) & 0x03);  // CS5
    levels[5]  = (tsm12_level_t)((r[1] >> 2) & 0x03);  // CS6
    levels[6]  = (tsm12_level_t)((r[1] >> 4) & 0x03);  // CS7
    levels[7]  = (tsm12_level_t)((r[1] >> 6) & 0x03);  // CS8

    levels[8]  = (tsm12_level_t)((r[2] >> 0) & 0x03);  // CS9
    levels[9]  = (tsm12_level_t)((r[2] >> 2) & 0x03);  // CS10
    levels[10] = (tsm12_level_t)((r[2] >> 4) & 0x03);  // CS11
    levels[11] = (tsm12_level_t)((r[2] >> 6) & 0x03);  // CS12
    
    // DEBUG WORKAROUND: Nếu OUTPUT1 = 0x00 nhưng OUTPUT3 có giá trị ở CS11/CS12,
    // có thể CS1/CS2 được map vào đây do hardware issue hoặc configuration sai
    // Thử workaround: nếu OUTPUT1 = 0x00 và OUTPUT3 có giá trị, 
    // có thể CS1 = CS11 (levels[10]) và CS2 = CS12 (levels[11])
    // NHƯNG: chỉ áp dụng nếu OUTPUT1 thực sự = 0x00 và OUTPUT3 có giá trị
    // Và chỉ override levels[0] và levels[1] nếu chúng = 0
    if (r[0] == 0x00 && r[2] != 0x00) {
        // Có thể CS1/CS2 ở OUTPUT3? Thử map tạm thời
        // CS11 (levels[10]) -> CS1 (levels[0]) nếu levels[0] = 0
        // CS12 (levels[11]) -> CS2 (levels[1]) nếu levels[1] = 0
        if (levels[0] == 0 && levels[10] != 0) {
            levels[0] = levels[10];
        }
        if (levels[1] == 0 && levels[11] != 0) {
            levels[1] = levels[11];
        }
    }

    return ESP_OK;
}

// ========= CORE INIT =========

static esp_err_t tsm12_core_init(void)
{
    esp_err_t err;

    // EN: TCH_EN active LOW → kéo LOW để enable
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << TSM12_EN_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,  // đã có điện trở ngoài
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);

    // Tạo transition rõ ràng
    gpio_set_level((gpio_num_t)TSM12_EN_GPIO, 1);   // disable
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level((gpio_num_t)TSM12_EN_GPIO, 0);   // enable
    log_i("TSM12_EN_GPIO set LOW (enabled - active LOW)");

    // Chờ chip ổn định nguồn
    vTaskDelay(pdMS_TO_TICKS(100));

    // INT: input, pull-up
    io_conf.pin_bit_mask = (1ULL << TSM12_INT_GPIO);
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&io_conf);

    // I2C
    err = tsm12_i2c_init_if_needed();
    if (err != ESP_OK) {
        log_e("I2C init failed after enabling TSM12");
        return err;
    }

    vTaskDelay(pdMS_TO_TICKS(50));

    // Test đọc CTRL1 để chắc chắn I2C ok
    uint8_t ctrl1 = 0;
    err = tsm12_read_regs(TSM12_REG_CTRL1, &ctrl1, 1);
    if (err != ESP_OK) {
        log_e("Test read CTRL1 fail: %s (addr=0x%02X)", esp_err_to_name(err), TSM12_I2C_ADDR);
        log_e("Check: 1) I2C address 2) EN GPIO 3) SDA/SCL wiring");
        return err;
    }
    log_i("I2C communication OK - CTRL1 initial = 0x%02X", ctrl1);

    // ==== Sequence init theo tài liệu tham khảo ====
    log_i("Starting TSM12 initialization sequence...");

    // Step 1: CTRL2 = 0x0F (SLEEP=1, SRST=1, reset)
    err = tsm12_write_reg(TSM12_REG_CTRL2, 0x0F);
    if (err != ESP_OK) {
        log_e("Write CTRL2=0x0F fail: %s", esp_err_to_name(err));
        return err;
    }
    vTaskDelay(pdMS_TO_TICKS(10));

    // Step 2: CTRL2 = 0x07 (intermediate step)
    err = tsm12_write_reg(TSM12_REG_CTRL2, 0x07);
    if (err != ESP_OK) {
        log_e("Write CTRL2=0x07 fail: %s", esp_err_to_name(err));
        return err;
    }
    vTaskDelay(pdMS_TO_TICKS(10));

    // Step 3: Set Sensitivity cho 4 channels (CS1-CS4)
    // Thử nhiều giá trị sensitivity khác nhau cho CS1, CS2
    // Theo tài liệu: 0x00=HIGH, 0x44=MID, 0x55=LOW, 0xEE=VERY_LOW
    log_i("Setting sensitivity: CS1-CS2 thử nhiều giá trị, CS3-CS4=MID(0x44)");
    
    // CS1: Thử HIGH sensitivity (0x00) - cao nhất
    tsm12_write_reg(TSM12_REG_SENS1, 0x00);
    vTaskDelay(pdMS_TO_TICKS(5));
    
    // CS2: Thử HIGH sensitivity (0x00) - cao nhất
    tsm12_write_reg(TSM12_REG_SENS2, 0x00);
    vTaskDelay(pdMS_TO_TICKS(5));
    
    // CS3, CS4: MID sensitivity (0x44) - đã hoạt động tốt
    tsm12_write_reg(TSM12_REG_SENS3, 0x44);
    vTaskDelay(pdMS_TO_TICKS(5));
    tsm12_write_reg(TSM12_REG_SENS4, 0x44);
    vTaskDelay(pdMS_TO_TICKS(10));
    
    // Đọc lại sensitivity để verify
    uint8_t sens_read[4] = {0};
    if (tsm12_read_regs(TSM12_REG_SENS1, sens_read, 4) == ESP_OK) {
        log_i("Sensitivity readback: CS1=0x%02X, CS2=0x%02X, CS3=0x%02X, CS4=0x%02X",
              sens_read[0], sens_read[1], sens_read[2], sens_read[3]);
    }

    // Step 4: CTRL1 configuration
    // Theo tài liệu tham khảo: 0x88 = Normal mode (Interrupt on middle/high, fast mode, First Touch Control)
    uint8_t ctrl1_val = 0x88;  // Theo tài liệu tham khảo
    err = tsm12_write_reg(TSM12_REG_CTRL1, ctrl1_val);
    if (err != ESP_OK) {
        log_e("Write CTRL1=0x%02X fail: %s", ctrl1_val, esp_err_to_name(err));
        return err;
    }
    log_i("CTRL1 set to 0x%02X (normal mode)", ctrl1_val);

    // Step 5: CH_HOLD_1, CH_HOLD_2 = 0x00
    err = tsm12_write_reg(TSM12_REG_CH_HOLD1, 0x00);
    if (err != ESP_OK) {
        log_e("Write CH_HOLD1=0x00 fail: %s", esp_err_to_name(err));
        return err;
    }
    tsm12_write_reg(TSM12_REG_CH_HOLD2, 0x00);
    vTaskDelay(pdMS_TO_TICKS(5));

    // Step 6: REF_RST_1, REF_RST_2 = 0x00
    err = tsm12_write_reg(TSM12_REG_REF_RST1, 0x00);
    if (err != ESP_OK) {
        log_e("Write REF_RST1=0x00 fail: %s", esp_err_to_name(err));
        return err;
    }
    tsm12_write_reg(TSM12_REG_REF_RST2, 0x00);
    vTaskDelay(pdMS_TO_TICKS(5));

    // Step 7: CTRL2 = 0x03 (Final: SLEEP=0, SRST=0, normal operation)
    err = tsm12_write_reg(TSM12_REG_CTRL2, 0x03);
    if (err != ESP_OK) {
        log_e("Write CTRL2=0x03 fail: %s", esp_err_to_name(err));
        return err;
    }
    log_i("CTRL2 set to 0x03 (normal operation)");

    // Cho thời gian calibrate
    log_i("Waiting for sensor calibration...");
    vTaskDelay(pdMS_TO_TICKS(300));

    // Verify registers
    uint8_t ctrl1_rb = 0, ctrl2_rb = 0;
    if (tsm12_read_regs(TSM12_REG_CTRL1, &ctrl1_rb, 1) == ESP_OK) {
        log_i("CTRL1 readback = 0x%02X (expect 0x%02X)", ctrl1_rb, ctrl1_val);
    }
    if (tsm12_read_regs(TSM12_REG_CTRL2, &ctrl2_rb, 1) == ESP_OK) {
        log_i("CTRL2 readback = 0x%02X (expect 0x03)", ctrl2_rb);
    }

    // Đọc OUTPUT để verify
    uint8_t out_test[3] = {0};
    if (tsm12_read_regs(TSM12_REG_OUTPUT1, out_test, 3) == ESP_OK) {
        log_i("OUTPUT1-3 initial: 0x%02X 0x%02X 0x%02X", out_test[0], out_test[1], out_test[2]);
    }

    log_i("TSM12 core init done");
    return ESP_OK;
}

// ========= TASK =========

static void tsm12_touch_led_task(void *arg)
{
    tsm12_level_t levels[12];
    bool last_state[TOUCH_CHANNEL_COUNT] = {false, false, false, false};
    uint32_t cnt = 0;

    log_i("Touch-LED task started");

    while (1) {
        esp_err_t err = tsm12_read_all_levels(levels);
        if (err != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(TOUCH_POLL_INTERVAL_MS));
            continue;
        }

        cnt++;
        
        // Debug: Log raw OUTPUT values để xem CS1, CS2 có thay đổi không
        // Đọc raw OUTPUT để debug (đã đọc trong tsm12_read_all_levels, nhưng cần raw để log)
        // Tối ưu: lưu raw values từ lần đọc trước
        static uint8_t last_raw[3] = {0xFF, 0xFF, 0xFF};  // Init với giá trị khác để log lần đầu
        uint8_t raw_out[3] = {0};
        esp_err_t raw_err = tsm12_read_regs(TSM12_REG_OUTPUT1, raw_out, 3);
        if (raw_err == ESP_OK) {
            // Log khi CS1 hoặc CS2 có thay đổi (so với lần trước) hoặc có giá trị != 0
            uint8_t cs1_val = (raw_out[0] >> 0) & 0x03;
            uint8_t cs2_val = (raw_out[0] >> 2) & 0x03;
            uint8_t cs1_last = (last_raw[0] >> 0) & 0x03;
            uint8_t cs2_last = (last_raw[0] >> 2) & 0x03;
            
            // Log khi có thay đổi hoặc có giá trị != 0
            if (cs1_val != cs1_last || cs2_val != cs2_last || cs1_val != 0 || cs2_val != 0) {
                log_i("DEBUG CS1/CS2: OUTPUT1=0x%02X -> CS1=%d (was %d), CS2=%d (was %d) | Full: [0x%02X,0x%02X,0x%02X]", 
                      raw_out[0], cs1_val, cs1_last, cs2_val, cs2_last, 
                      raw_out[0], raw_out[1], raw_out[2]);
            }
            
            // Log khi OUTPUT3 có giá trị khác 0 (có thể CS1/CS2 ở đây?)
            if (raw_out[2] != 0 || raw_out[2] != last_raw[2]) {
                uint8_t cs9_val = (raw_out[2] >> 0) & 0x03;
                uint8_t cs10_val = (raw_out[2] >> 2) & 0x03;
                uint8_t cs11_val = (raw_out[2] >> 4) & 0x03;
                uint8_t cs12_val = (raw_out[2] >> 6) & 0x03;
                log_i("DEBUG OUTPUT3: 0x%02X -> CS9=%d, CS10=%d, CS11=%d, CS12=%d | Levels[8-11]=[%d,%d,%d,%d]",
                      raw_out[2], cs9_val, cs10_val, cs11_val, cs12_val,
                      levels[8], levels[9], levels[10], levels[11]);
            }
            
            // Lưu giá trị hiện tại
            last_raw[0] = raw_out[0];
            last_raw[1] = raw_out[1];
            last_raw[2] = raw_out[2];
        }
        
        if (cnt % 40 == 0) {   // ~2s log 1 lần
            if (raw_err == ESP_OK) {
                log_i("Levels[0-3]: [%d,%d,%d,%d] | Levels[8-11]: [%d,%d,%d,%d] | Raw: [0x%02X,0x%02X,0x%02X]", 
                      levels[0], levels[1], levels[2], levels[3],
                      levels[8], levels[9], levels[10], levels[11],
                      raw_out[0], raw_out[1], raw_out[2]);
            } else {
                log_i("Levels[0-3]: [%d,%d,%d,%d] ...", levels[0], levels[1], levels[2], levels[3]);
            }
        }

        for (int i = 0; i < TOUCH_CHANNEL_COUNT; ++i) {
            bool is_touched  = (levels[i] != TSM12_LEVEL_NONE);
            bool was_touched = last_state[i];
            uint8_t led_ch   = s_touch_to_led_map[i];

            if (is_touched && !was_touched) {
                // Log raw values khi phát hiện touch để debug
                if (raw_err == ESP_OK) {
                    log_i("Touch %d PRESSED (lvl=%d) -> LED %d ON | Raw: [0x%02X,0x%02X,0x%02X] | All levels: [%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d]",
                          i, levels[i], led_ch,
                          raw_out[0], raw_out[1], raw_out[2],
                          levels[0], levels[1], levels[2], levels[3],
                          levels[4], levels[5], levels[6], levels[7],
                          levels[8], levels[9], levels[10], levels[11]);
                } else {
                    log_i("Touch %d PRESSED (lvl=%d) -> LED %d ON", i, levels[i], led_ch);
                }
                et6034a_set_led(led_ch, LED_BRIGHTNESS_ON);
            } else if (!is_touched && was_touched) {
                log_i("Touch %d RELEASED -> LED %d OFF", i, led_ch);
                et6034a_set_led(led_ch, LED_BRIGHTNESS_OFF);
            }

            last_state[i] = is_touched;
        }
        
        // Kiểm tra nếu có touch ở channels 8-11 (CS9-CS12) - có thể CS1/CS2 ở đây?
        for (int i = 8; i < 12; ++i) {
            if (levels[i] != TSM12_LEVEL_NONE) {
                static bool last_state_high[4] = {false, false, false, false};
                bool is_touched = (levels[i] != TSM12_LEVEL_NONE);
                bool was_touched = last_state_high[i - 8];
                
                if (is_touched && !was_touched) {
                    log_i("WARNING: High channel %d (CS%d) detected touch (lvl=%d) | Raw: [0x%02X,0x%02X,0x%02X]",
                          i, i + 1, levels[i], raw_out[0], raw_out[1], raw_out[2]);
                }
                last_state_high[i - 8] = is_touched;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(TOUCH_POLL_INTERVAL_MS));
    }
}

// ========= API: gọi từ main =========

esp_err_t tsm12_init_with_led(void)
{
    if (s_task_started) {
        log_w("tsm12_init_with_led already called");
        return ESP_OK;
    }

    esp_err_t err;

    // 1. Init LED driver (nếu đã init nơi khác thì ESP_ERR_INVALID_STATE -> bỏ qua)
    err = et6034a_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        log_e("et6034a_init fail: %s", esp_err_to_name(err));
        return err;
    }

    // 2. Init TSM12
    err = tsm12_core_init();
    if (err != ESP_OK) {
        return err;
    }

    // 3. Tắt hết LED
    err = et6034a_set_all(0);
    if (err != ESP_OK) {
        log_w("et6034a_set_all(0) fail: %s", esp_err_to_name(err));
    }

    // 4. Tạo task đọc touch + điều khiển LED
    BaseType_t ret = xTaskCreate(
        tsm12_touch_led_task,
        "tsm12_touch_led",
        4096,
        NULL,
        5,
        &s_task_handle);

    if (ret != pdPASS) {
        log_e("Create task fail");
        s_task_handle = NULL;
        return ESP_FAIL;
    }

    s_task_started = true;
    log_i("TSM12 touch-LED started");
    return ESP_OK;
}
