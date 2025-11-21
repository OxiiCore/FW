#include "tsm12.h"

#include "driver/i2c.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "et6034a.h"   // driver LED bạn đã làm

// ====== LOG ======
static const char *TAG = "TSM12_TOUCH_LED";

#ifndef DISABLE_LOG_ALL
#define TSM12_LOG_ON
#endif

#ifdef TSM12_LOG_ON
#define log_info(fmt, ...)   ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define log_error(fmt, ...)  ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#define log_warn(fmt, ...)   ESP_LOGW(TAG, fmt, ##__VA_ARGS__)
#else
#define log_info(fmt, ...)
#define log_error(fmt, ...)
#define log_warn(fmt, ...)
#endif

// ====== HW CONFIG (theo schematic của bạn) ======

// I2C dùng chung với ET6034A
#define TSM12_I2C_PORT       I2C_NUM_0
#define TSM12_I2C_SDA_GPIO   3       // ESP_IO3_SDA
#define TSM12_I2C_SCL_GPIO   10      // ESP_IO10_SCL
#define TSM12_I2C_FREQ_HZ    400000  // 400 kHz

// Chân enable & interrupt
#define TSM12_EN_GPIO        0       // TCH_EN (I2C_EN) - active LOW
#define TSM12_INT_GPIO       1       // TCH_INT (nếu dùng sau này)

// Địa chỉ 7-bit (ID_SEL = 0 -> datasheet ghi 0xD0 write -> 0x68 7-bit)
// Nếu bạn scan thấy địa chỉ khác thì đổi ở đây (ví dụ 0x78).
#define TSM12_I2C_ADDR       0x68

// ====== Register map (theo tài liệu TS12/TSM12) ======

// Sensor level register (nếu cần tinh chỉnh sensitivity)
#define TSM12_REG_SENS1      0x02
#define TSM12_REG_SENS2      0x03
#define TSM12_REG_SENS3      0x04
#define TSM12_REG_SENS4      0x05

// Control / status
#define TSM12_REG_CTRL1      0x08
#define TSM12_REG_CTRL2      0x09
#define TSM12_REG_OUTPUT1    0x10
#define TSM12_REG_OUTPUT2    0x11
#define TSM12_REG_OUTPUT3    0x12

// Additional registers (from register dump analysis)
#define TSM12_REG_00         0x00  // Device ID/Control register?
#define TSM12_REG_01         0x01  // Device ID/Config register?
#define TSM12_REG_0A         0x0A
#define TSM12_REG_0B         0x0B
#define TSM12_REG_0C         0x0C
#define TSM12_REG_0D         0x0D
#define TSM12_REG_0E         0x0E
#define TSM12_REG_0F         0x0F

// ====== Touch -> LED mapping ======
#define TOUCH_CHANNEL_COUNT   4       // dùng SENS1..SENS4
#define LED_BRIGHTNESS_ON     0x7F    // sáng max
#define LED_BRIGHTNESS_OFF    0x00
#define TOUCH_POLL_INTERVAL_MS 50     // đọc 20 lần/s

// Map kênh touch (0..3) -> kênh LED (0..15 của ET6034A)
static const uint8_t s_touch_to_led_map[TOUCH_CHANNEL_COUNT] = {
    0,  // Touch 0 -> LED ch0 (LED_R1)
    1,  // Touch 1 -> LED ch1 (LED_G1) hoặc chỉnh theo ý bạn
    2,  // Touch 2 -> LED ch2
    3   // Touch 3 -> LED ch3
};

// ====== Static state ======
static bool s_i2c_inited     = false;
static bool s_touch_task_created = false;
static TaskHandle_t s_touch_task_handle = NULL;

// ====== Low-level I2C helpers ======

static esp_err_t tsm12_i2c_init_if_needed(void)
{
    if (s_i2c_inited) {
        return ESP_OK;
    }

    // I2C driver đã được install bởi ET6034A (cùng bus I2C_NUM_0)
    // Chỉ cần config parameters, không cần install lại driver
    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = TSM12_I2C_SDA_GPIO;
    conf.scl_io_num = TSM12_I2C_SCL_GPIO;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = TSM12_I2C_FREQ_HZ;
    conf.clk_flags = 0;

    // Chỉ config parameters (driver đã được install bởi ET6034A)
    esp_err_t err = i2c_param_config(TSM12_I2C_PORT, &conf);
    if (err != ESP_OK) {
        log_error("i2c_param_config failed: %s", esp_err_to_name(err));
        return err;
    }

    // Thử install driver, nếu đã có thì OK (reuse)
    err = i2c_driver_install(TSM12_I2C_PORT, conf.mode, 0, 0, 0);
    if (err == ESP_ERR_INVALID_STATE || err == ESP_FAIL) {
        // Driver đã được install bởi module khác (et6034a) - đây là trường hợp bình thường
        log_info("I2C driver already installed by ET6034A, reusing shared bus");
        s_i2c_inited = true;
        return ESP_OK;
    }
    if (err != ESP_OK) {
        log_error("i2c_driver_install failed: %s", esp_err_to_name(err));
        return err;
    }

    s_i2c_inited = true;
    log_info("I2C initialized for TSM12 (SDA=%d, SCL=%d)", TSM12_I2C_SDA_GPIO, TSM12_I2C_SCL_GPIO);
    return ESP_OK;
}

static esp_err_t tsm12_write_reg(uint8_t reg, const uint8_t *data, size_t len)
{
    uint8_t buf[1 + 8];
    if (len > sizeof(buf) - 1) {
        return ESP_ERR_INVALID_ARG;
    }

    buf[0] = reg;
    for (size_t i = 0; i < len; ++i) {
        buf[1 + i] = data[i];
    }

    return i2c_master_write_to_device(
        TSM12_I2C_PORT,
        TSM12_I2C_ADDR,
        buf,
        len + 1,
        pdMS_TO_TICKS(50));
}

static esp_err_t tsm12_read_reg(uint8_t reg, uint8_t *data, size_t len)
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

// Debug: Test I2C address khác (0x78)
static bool tsm12_test_alternative_address(uint8_t test_addr)
{
    log_info("Testing alternative I2C address: 0x%02X", test_addr);
    uint8_t reg = TSM12_REG_CTRL1;
    uint8_t test_val = 0;
    esp_err_t err = i2c_master_write_read_device(
        TSM12_I2C_PORT,
        test_addr,
        &reg,
        1,
        &test_val,
        1,
        pdMS_TO_TICKS(50));
    if (err == ESP_OK) {
        log_info("SUCCESS: Can read from address 0x%02X, CTRL1 = 0x%02X", test_addr, test_val);
        return true;
    } else {
        log_info("FAILED: Cannot read from address 0x%02X: %s", test_addr, esp_err_to_name(err));
        return false;
    }
}

// Debug: Đọc tất cả registers để kiểm tra
static void tsm12_dump_all_registers(void)
{
    log_info("=== TSM12 Register Dump ===");
    for (uint8_t reg = 0x00; reg <= 0x12; reg++) {
        uint8_t val = 0;
        esp_err_t err = tsm12_read_reg(reg, &val, 1);
        if (err == ESP_OK) {
            log_info("Reg 0x%02X = 0x%02X (%d)", reg, val, val);
        } else {
            log_warn("Reg 0x%02X read failed: %s", reg, esp_err_to_name(err));
        }
        vTaskDelay(pdMS_TO_TICKS(10));  // Delay nhỏ giữa các lần đọc
    }
    log_info("=== End Register Dump ===");
}

// Đọc toàn bộ OUTPUT1..3 và convert thành 12 channel level
static esp_err_t tsm12_read_all_levels(tsm12_level_t levels[12])
{
    if (!levels) return ESP_ERR_INVALID_ARG;

    uint8_t out_regs[3] = {0};
    esp_err_t err = tsm12_read_reg(TSM12_REG_OUTPUT1, out_regs, 3);
    if (err != ESP_OK) {
        log_error("Read OUTPUT1-3 failed: %s", esp_err_to_name(err));
        return err;
    }

    uint8_t r1 = out_regs[0];
    uint8_t r2 = out_regs[1];
    uint8_t r3 = out_regs[2];

    // Mỗi kênh 2 bit (LSB first)
    levels[0]  = (tsm12_level_t)((r1 >> 0) & 0x03); // CS1
    levels[1]  = (tsm12_level_t)((r1 >> 2) & 0x03); // CS2
    levels[2]  = (tsm12_level_t)((r1 >> 4) & 0x03); // CS3
    levels[3]  = (tsm12_level_t)((r1 >> 6) & 0x03); // CS4

    levels[4]  = (tsm12_level_t)((r2 >> 0) & 0x03); // CS5
    levels[5]  = (tsm12_level_t)((r2 >> 2) & 0x03); // CS6
    levels[6]  = (tsm12_level_t)((r2 >> 4) & 0x03); // CS7
    levels[7]  = (tsm12_level_t)((r2 >> 6) & 0x03); // CS8

    levels[8]  = (tsm12_level_t)((r3 >> 0) & 0x03); // CS9
    levels[9]  = (tsm12_level_t)((r3 >> 2) & 0x03); // CS10
    levels[10] = (tsm12_level_t)((r3 >> 4) & 0x03); // CS11
    levels[11] = (tsm12_level_t)((r3 >> 6) & 0x03); // CS12

    return ESP_OK;
}

// ====== Init TSM12 core (không dính LED) ======

static esp_err_t tsm12_core_init(void)
{
    esp_err_t err;

    // QUAN TRỌNG: Enable GPIO TRƯỚC khi init I2C (theo schematic: TCH_EN active LOW)
    // EN GPIO: output, kéo LOW để enable I2C block
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << TSM12_EN_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,  // Disable internal pull-up vì đã có external 10K
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    
    // Set HIGH trước (disable), sau đó set LOW (enable) để đảm bảo có transition
    gpio_set_level((gpio_num_t)TSM12_EN_GPIO, 1); // disable trước
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level((gpio_num_t)TSM12_EN_GPIO, 0); // enable
    log_info("TSM12_EN_GPIO set to LOW (enabled)");
    
    // Chờ chip power up và ổn định (theo schematic có nhiều capacitor)
    vTaskDelay(pdMS_TO_TICKS(100));

    // INT GPIO: input, có pull-up (theo schematic có external 10K pull-up)
    io_conf.pin_bit_mask = (1ULL << TSM12_INT_GPIO);
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;  // Enable internal pull-up (có thể dùng external)
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&io_conf);

    // Init I2C SAU KHI đã enable chip
    err = tsm12_i2c_init_if_needed();
    if (err != ESP_OK) {
        log_error("I2C init failed after enabling TSM12");
        return err;
    }
    
    // Chờ thêm một chút để I2C bus ổn định
    vTaskDelay(pdMS_TO_TICKS(50));
    
    // Test I2C communication: thử đọc một register bất kỳ
    uint8_t test_val = 0;
    err = tsm12_read_reg(TSM12_REG_CTRL1, &test_val, 1);
    if (err != ESP_OK) {
        log_error("I2C test read failed: %s - Check I2C address and connections", esp_err_to_name(err));
        log_warn("Expected I2C address: 0x%02X (7-bit) / 0x%02X (8-bit write)", 
                 TSM12_I2C_ADDR, TSM12_I2C_ADDR << 1);
        return err;
    }
    log_info("I2C communication OK - read CTRL1 = 0x%02X", test_val);

    // Đọc Reg 0x00 và 0x01 trước khi config (có thể là device ID)
    uint8_t reg00_val = 0, reg01_val = 0;
    if (tsm12_read_reg(TSM12_REG_00, &reg00_val, 1) == ESP_OK) {
        log_info("Reg 0x00 (before config) = 0x%02X", reg00_val);
    }
    if (tsm12_read_reg(TSM12_REG_01, &reg01_val, 1) == ESP_OK) {
        log_info("Reg 0x01 (before config) = 0x%02X", reg01_val);
    }

    // Flow init cơ bản: CTRL2 = 0x0F -> delay -> 0x07
    uint8_t val = 0x0F;
    err = tsm12_write_reg(TSM12_REG_CTRL2, &val, 1);
    if (err != ESP_OK) {
        log_error("Write CTRL2(0x0F) failed: %s", esp_err_to_name(err));
        return err;
    }

    vTaskDelay(pdMS_TO_TICKS(5));

    val = 0x07;
    err = tsm12_write_reg(TSM12_REG_CTRL2, &val, 1);
    if (err != ESP_OK) {
        log_error("Write CTRL2(0x07) failed: %s", esp_err_to_name(err));
        return err;
    }
    
    // Thử config Reg 0x00 - có thể là control register để enable output
    // Giữ nguyên bit 7 (0xC0 -> 0x80 hoặc 0xC0) và set các bit khác
    // Thử set = 0x80 (clear bit 6, giữ bit 7)
    uint8_t reg00_config = 0x80;
    log_info("Trying to config Reg 0x00 = 0x%02X (may enable output)", reg00_config);
    tsm12_write_reg(TSM12_REG_00, &reg00_config, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    
    // Đọc lại để verify
    uint8_t reg00_read = 0;
    if (tsm12_read_reg(TSM12_REG_00, &reg00_read, 1) == ESP_OK) {
        log_info("Reg 0x00 (after config) = 0x%02X", reg00_read);
    }

    // Enable các channel touch (CTRL1: bit 0-3 enable CS1-CS4, bit 4-7 enable CS5-CS8, ...)
    // Enable 4 channel đầu tiên (CS1-CS4) = 0x0F
    val = 0x0F;
    err = tsm12_write_reg(TSM12_REG_CTRL1, &val, 1);
    if (err != ESP_OK) {
        log_error("Write CTRL1(0x0F) failed: %s", esp_err_to_name(err));
        return err;
    }
    log_info("TSM12 CTRL1 set to 0x0F (enable CS1-CS4)");

    // Config sensitivity cho 4 channels (nếu cần)
    // Sensitivity registers: giá trị càng cao = sensitivity càng cao
    // Thử set sensitivity cao để dễ phát hiện touch
    uint8_t sens_val = 0x7F;  // Max sensitivity
    log_info("Setting sensitivity for CS1-CS4 to 0x%02X", sens_val);
    tsm12_write_reg(TSM12_REG_SENS1, &sens_val, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    tsm12_write_reg(TSM12_REG_SENS2, &sens_val, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    tsm12_write_reg(TSM12_REG_SENS3, &sens_val, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    tsm12_write_reg(TSM12_REG_SENS4, &sens_val, 1);
    vTaskDelay(pdMS_TO_TICKS(10));

    // Chờ sensor calibrate sau khi enable channels (cần thời gian để sensor ổn định)
    log_info("Waiting for sensor calibration...");
    vTaskDelay(pdMS_TO_TICKS(1000));  // Tăng delay lên 1000ms để sensor có thời gian calibrate đầy đủ
    
    // Theo schematic: P_CDEG hardware = 111 (all 3V3), nhưng note nói "P_CFEG(2:0)=011"
    // Có thể cần config qua I2C register. Thử đọc các registers xung quanh để tìm P_CDEG config
    log_info("Checking for P_CDEG configuration registers...");
    // Reg 0x06-0x07 có giá trị 0xBB - có thể liên quan đến P_CDEG hoặc sensitivity cho CS5-8
    uint8_t reg06_val = 0, reg07_val = 0;
    if (tsm12_read_reg(0x06, &reg06_val, 1) == ESP_OK && 
        tsm12_read_reg(0x07, &reg07_val, 1) == ESP_OK) {
        log_info("Reg 0x06 = 0x%02X, Reg 0x07 = 0x%02X (may be SENS5-8 or P_CDEG config)", reg06_val, reg07_val);
    }
    
    // Thử config các registers 0x0A-0x0D (có thể cần để enable output)
    // Từ register dump: 0x0A=0xFE, 0x0B=0x0F, 0x0C=0xFE, 0x0D=0x0F
    // Có thể cần set các registers này để enable output
    log_info("Configuring additional registers (0x0A-0x0D)...");
    uint8_t reg_0a_val = 0x0F;  // Thử enable tất cả bits
    tsm12_write_reg(TSM12_REG_0A, &reg_0a_val, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    
    uint8_t reg_0b_val = 0x0F;
    tsm12_write_reg(TSM12_REG_0B, &reg_0b_val, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    
    uint8_t reg_0c_val = 0x0F;
    tsm12_write_reg(TSM12_REG_0C, &reg_0c_val, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    
    uint8_t reg_0d_val = 0x0F;
    tsm12_write_reg(TSM12_REG_0D, &reg_0d_val, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    
    log_info("Additional registers configured");

    // Đọc lại để verify CTRL1 và CTRL2
    uint8_t read_val = 0;
    err = tsm12_read_reg(TSM12_REG_CTRL1, &read_val, 1);
    if (err == ESP_OK) {
        log_info("TSM12 CTRL1 read back: 0x%02X (expected 0x0F)", read_val);
    } else {
        log_error("TSM12 read CTRL1 failed: %s", esp_err_to_name(err));
    }
    
    err = tsm12_read_reg(TSM12_REG_CTRL2, &read_val, 1);
    if (err == ESP_OK) {
        log_info("TSM12 CTRL2 read back: 0x%02X (expected 0x07)", read_val);
    } else {
        log_error("TSM12 read CTRL2 failed: %s", esp_err_to_name(err));
    }

    // Dump tất cả registers để debug (bao gồm sensitivity)
    log_info("Reading sensitivity registers:");
    for (uint8_t sens_reg = TSM12_REG_SENS1; sens_reg <= TSM12_REG_SENS4; sens_reg++) {
        uint8_t sens_read = 0;
        if (tsm12_read_reg(sens_reg, &sens_read, 1) == ESP_OK) {
            log_info("SENS%d = 0x%02X", sens_reg - TSM12_REG_SENS1 + 1, sens_read);
        }
    }
    
    // Đọc GPIO states
    int en_level = gpio_get_level((gpio_num_t)TSM12_EN_GPIO);
    int int_level = gpio_get_level((gpio_num_t)TSM12_INT_GPIO);
    log_info("GPIO states: EN=%d (should be 0), INT=%d", en_level, int_level);
    
    // Test alternative I2C address (0x78) nếu address hiện tại không hoạt động
    log_info("Testing alternative I2C address 0x78 (ID_SEL=1)...");
    tsm12_test_alternative_address(0x78);
    
    // IMPORTANT: Dump tất cả registers để debug - LOG NÀY QUAN TRỌNG!
    log_info("========================================");
    log_info("=== FULL REGISTER DUMP - CHECK THIS ===");
    log_info("========================================");
    tsm12_dump_all_registers();
    log_info("========================================");

    // Thử đọc OUTPUT registers để verify I2C hoạt động và chip đã sẵn sàng
    // Đọc nhiều lần để xem có thay đổi không (sensor có thể cần thời gian)
    for (int retry = 0; retry < 3; retry++) {
        uint8_t test_out[3] = {0};
        err = tsm12_read_reg(TSM12_REG_OUTPUT1, test_out, 3);
        if (err == ESP_OK) {
            log_info("TSM12 OUTPUT1-3 (retry %d): 0x%02X 0x%02X 0x%02X", retry+1, test_out[0], test_out[1], test_out[2]);
            // Decode và log 4 channel đầu tiên
            log_info("TSM12 CS1-4 levels: CS1=%d, CS2=%d, CS3=%d, CS4=%d",
                     (test_out[0] >> 0) & 0x03,
                     (test_out[0] >> 2) & 0x03,
                     (test_out[0] >> 4) & 0x03,
                     (test_out[0] >> 6) & 0x03);
            if (retry < 2) {
                vTaskDelay(pdMS_TO_TICKS(100));  // Chờ giữa các lần đọc
            }
        } else {
            log_error("TSM12 read OUTPUT1-3 failed (retry %d): %s", retry+1, esp_err_to_name(err));
            if (retry == 2) {
                return err;  // Return error nếu không đọc được OUTPUT sau 3 lần thử
            }
        }
    }

    log_info("TSM12 core init done - sensor ready, waiting for touch input...");
    log_warn("NOTE: If OUTPUT registers are always 0x00, check:");
    log_warn("  1. Touch pads are connected to CS1-CS4 pins (via 470R resistors per schematic)");
    log_warn("  2. Try touching pads directly");
    log_warn("  3. Check hardware connections (continuity test)");
    log_warn("  4. Verify touch pads (CS301-CS304) are properly connected");
    log_warn("  5. According to schematic: P_CDEG hardware=111, but note says 011 - may need I2C config");
    return ESP_OK;
}

// ====== Touch + LED task ======

static void tsm12_touch_led_task(void *arg)
{
    tsm12_level_t levels[12];
    bool last_state[TOUCH_CHANNEL_COUNT] = {false, false, false, false};
    uint32_t read_count = 0;
    uint32_t error_count = 0;

    log_info("TSM12 touch-LED task started");

    while (1) {
        esp_err_t err = tsm12_read_all_levels(levels);
        if (err != ESP_OK) {
            error_count++;
            if (error_count % 20 == 0) {  // Log mỗi 20 lần lỗi (1 giây)
                log_error("Read touch levels failed (count=%lu): %s", error_count, esp_err_to_name(err));
            }
            vTaskDelay(pdMS_TO_TICKS(TOUCH_POLL_INTERVAL_MS));
            continue;
        }

        read_count++;
        
        // Log mỗi 100 lần đọc thành công (5 giây) để debug - bao gồm raw values
        if (read_count % 100 == 0) {
            // Đọc raw OUTPUT để xem có thay đổi không
            uint8_t raw_out[3] = {0};
            esp_err_t raw_err = tsm12_read_reg(TSM12_REG_OUTPUT1, raw_out, 3);
            if (raw_err == ESP_OK) {
                log_info("Touch levels: [%d,%d,%d,%d] | Raw: [0x%02X,0x%02X,0x%02X] (read_count=%lu)", 
                         levels[0], levels[1], levels[2], levels[3],
                         raw_out[0], raw_out[1], raw_out[2], read_count);
                
                // Nếu vẫn là 0x00 sau nhiều lần đọc, có thể có vấn đề
                if (read_count == 100 && raw_out[0] == 0x00 && raw_out[1] == 0x00 && raw_out[2] == 0x00) {
                    log_warn("========================================");
                    log_warn("WARNING: All OUTPUT registers are 0x00");
                    log_warn("Sensor may not be working properly!");
                    log_warn("========================================");
                    
                    // Đọc lại CTRL1 và CTRL2 để verify
                    uint8_t ctrl1_val = 0, ctrl2_val = 0;
                    if (tsm12_read_reg(TSM12_REG_CTRL1, &ctrl1_val, 1) == ESP_OK) {
                        log_info("CTRL1 current value: 0x%02X", ctrl1_val);
                    }
                    if (tsm12_read_reg(TSM12_REG_CTRL2, &ctrl2_val, 1) == ESP_OK) {
                        log_info("CTRL2 current value: 0x%02X", ctrl2_val);
                    }
                    // Đọc sensitivity để verify
                    log_warn("Reading sensitivity registers for debugging:");
                    for (uint8_t sens_reg = TSM12_REG_SENS1; sens_reg <= TSM12_REG_SENS4; sens_reg++) {
                        uint8_t sens_read = 0;
                        if (tsm12_read_reg(sens_reg, &sens_read, 1) == ESP_OK) {
                            log_warn("SENS%d = 0x%02X", sens_reg - TSM12_REG_SENS1 + 1, sens_read);
                        }
                    }
                    // Đọc GPIO interrupt pin
                    int int_level = gpio_get_level((gpio_num_t)TSM12_INT_GPIO);
                    log_warn("INT GPIO (pin %d) level: %d (1=no interrupt, 0=interrupt)", TSM12_INT_GPIO, int_level);
                    // Đọc EN GPIO để verify
                    int en_level = gpio_get_level((gpio_num_t)TSM12_EN_GPIO);
                    log_warn("EN GPIO (pin %d) level: %d (should be 0=enabled)", TSM12_EN_GPIO, en_level);
                    
                    // Thử đọc lại một lần nữa với delay
                    log_warn("Re-reading OUTPUT after 100ms delay...");
                    vTaskDelay(pdMS_TO_TICKS(100));
                    uint8_t retest_out[3] = {0};
                    if (tsm12_read_reg(TSM12_REG_OUTPUT1, retest_out, 3) == ESP_OK) {
                        log_warn("OUTPUT1-3 retest: 0x%02X 0x%02X 0x%02X", retest_out[0], retest_out[1], retest_out[2]);
                    }
                    
                    // Dump tất cả registers để debug
                    log_warn("=== DUMPING ALL REGISTERS FOR DEBUG ===");
                    tsm12_dump_all_registers();
                    log_warn("=== END REGISTER DUMP ===");
                    
                    // Phân tích register dump
                    log_warn("Register Analysis:");
                    log_warn("  Reg 0x00 = 0xC0 (Device ID/Status?)");
                    log_warn("  Reg 0x01 = 0x68 (Device ID/Config?)");
                    log_warn("  Reg 0x08 = 0x0F (CTRL1 - CS1-4 enabled)");
                    log_warn("  Reg 0x09 = 0x07 (CTRL2)");
                    log_warn("  Reg 0x0A-0x0D have non-zero values - may need config");
                    log_warn("  Reg 0x10-0x12 = 0x00 (OUTPUT - always zero!)");
                    
                    log_error("HARDWARE CHECK REQUIRED:");
                    log_error("1. Verify touch pads are connected to CS1-CS4 pins on TSM12");
                    log_error("2. Check continuity between touch pads and TSM12 chip");
                    log_error("3. Try touching pads directly (not through PCB traces)");
                    log_error("4. Verify I2C address is correct (currently 0x68)");
                    log_error("5. Check if sensor needs different initialization sequence");
                }
            } else {
                log_info("Touch levels: [%d,%d,%d,%d] (read_count=%lu)", 
                         levels[0], levels[1], levels[2], levels[3], read_count);
            }
        }

        for (int i = 0; i < TOUCH_CHANNEL_COUNT; ++i) {
            bool is_touched  = (levels[i] != TSM12_LEVEL_NONE);
            bool was_touched = last_state[i];

            uint8_t led_ch = s_touch_to_led_map[i];

            // Nhấn: NONE -> có chạm => LED ON
            if (is_touched && !was_touched) {
                log_info("*** Touch %d pressed, level=%d -> LED %d ON ***", i, levels[i], led_ch);
                esp_err_t led_err = et6034a_set_led(led_ch, LED_BRIGHTNESS_ON);
                if (led_err != ESP_OK) {
                    log_error("Failed to set LED %d ON: %s", led_ch, esp_err_to_name(led_err));
                } else {
                    log_info("LED %d turned ON successfully", led_ch);
                }
            }
            // Nhả: có chạm -> NONE => LED OFF
            else if (!is_touched && was_touched) {
                log_info("*** Touch %d released -> LED %d OFF ***", i, led_ch);
                esp_err_t led_err = et6034a_set_led(led_ch, LED_BRIGHTNESS_OFF);
                if (led_err != ESP_OK) {
                    log_error("Failed to set LED %d OFF: %s", led_ch, esp_err_to_name(led_err));
                } else {
                    log_info("LED %d turned OFF successfully", led_ch);
                }
            }
            // Log khi có touch nhưng không thay đổi state (giữ nút)
            else if (is_touched && was_touched && levels[i] > 0) {
                // Chỉ log mỗi 50 lần để tránh spam
                if (read_count % 50 == 0 && i == 0) {
                    log_info("Touch %d held, level=%d", i, levels[i]);
                }
            }

            last_state[i] = is_touched;
        }

        vTaskDelay(pdMS_TO_TICKS(TOUCH_POLL_INTERVAL_MS));
    }
}

// ====== API chính: gọi từ main ======

esp_err_t tsm12_init_with_led(void)
{
    esp_err_t err;

    if (s_touch_task_created) {
        log_warn("TSM12 touch-LED already started");
        return ESP_OK;
    }

    // 1. Init LED driver
    err = et6034a_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        log_error("et6034a_init failed: %s", esp_err_to_name(err));
        return err;
    }

    // 2. Init TSM12 core
    err = tsm12_core_init();
    if (err != ESP_OK) {
        return err;
    }

    // 3. Tắt hết LED lúc bắt đầu
    err = et6034a_set_all(0);
    if (err != ESP_OK) {
        log_warn("et6034a_set_all(0) failed: %s", esp_err_to_name(err));
    } else {
        log_info("All LEDs turned off");
    }

    // 4. Tạo task
    BaseType_t ret = xTaskCreate(
        tsm12_touch_led_task,
        "tsm12_touch_led",
        4096,
        NULL,
        5,
        &s_touch_task_handle
    );

    if (ret != pdPASS) {
        log_error("Failed to create tsm12_touch_led task");
        s_touch_task_handle = NULL;
        return ESP_FAIL;
    }

    s_touch_task_created = true;
    log_info("TSM12 touch-LED module started");
    return ESP_OK;
}
