#include "tsm12.h"

#include "driver/i2c.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "et6034a.h"   // driver LED
#include "hc595.h"     // driver relay
#include "gateway_config.h"  // hardreset function
#include "MqttHandler.h"
#include "FlashHandler.h" 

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
#define TOUCH_HOLD_TIME_MS       5000  // 5 giây để gọi hardreset

// RGB LED channels
#define RGB_LED_R    8   // LED R (màu đỏ)
#define RGB_LED_G    9   // LED G (màu xanh lá)
#define RGB_LED_B    10  // LED B (màu xanh dương)
#define RGB_COLOR_DURATION_MS  1000  // Thời gian hiển thị mỗi màu khi khởi động

typedef struct {
    uint8_t ch_red;
    uint8_t ch_green;   
} led_pair_t;

static const led_pair_t s_touch_led_pair[TOUCH_CHANNEL_COUNT] = {
    { 4, 5 },   // Touch 0 (CS1) -> LED4 (R3), LED5 (G3)
    { 6, 7 },   // Touch 1 (CS2) -> LED6 (R4), LED7 (G4)
    { 0, 1 },   // Touch 2 (CS3) -> LED0 (R1), LED1 (G1)
    { 2, 3 }    // Touch 3 (CS4) -> LED2 (R2), LED3 (G2)
};

static bool s_i2c_inited   = false;
static bool s_task_started = false;
static TaskHandle_t s_task_handle = NULL;
static TaskHandle_t s_rgb_task_handle = NULL;
static bool s_rgb_hardreset_mode = false;  // Flag để tạm dừng chuyển màu khi hardreset
static bool s_touch_locked = false;  // Nếu true thì không xử lý touch
static bool s_switch_states[TOUCH_CHANNEL_COUNT] = {false, false, false, false};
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
    
    if (r[0] == 0x00 && r[2] != 0x00) {
        if (levels[0] == 0 && levels[10] != 0) {
            levels[0] = levels[10];
            // Clear CS11 sau khi map để tránh nhầm lẫn
            levels[10] = (tsm12_level_t)0;
        }
        if (levels[1] == 0 && levels[11] != 0) {
            levels[1] = levels[11];
            // Clear CS12 sau khi map để tránh nhầm lẫn
            levels[11] = (tsm12_level_t)0;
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

// ========= RGB LED COLOR CYCLE TASK =========

static void tsm12_rgb_color_cycle_task(void *arg)
{
    log_i("RGB LED color cycle task started");
    
    uint8_t color_index = 0;
    const uint8_t color_count = 7;
    
    while (1) {
        // Nếu đang ở chế độ hardreset, tạm dừng chuyển màu
        if (s_rgb_hardreset_mode) {
            vTaskDelay(pdMS_TO_TICKS(100));  // Chờ ngắn rồi kiểm tra lại
            continue;
        }
        
        // Chuyển màu theo vòng lặp
        switch (color_index) {
            case 0:  // Đỏ (R=ON, G=OFF, B=OFF)
                et6034a_set_led(RGB_LED_R, LED_BRIGHTNESS_ON);
                et6034a_set_led(RGB_LED_G, LED_BRIGHTNESS_OFF);
                et6034a_set_led(RGB_LED_B, LED_BRIGHTNESS_OFF);
                break;
            case 1:  // Xanh lá (R=OFF, G=ON, B=OFF)
                et6034a_set_led(RGB_LED_R, LED_BRIGHTNESS_OFF);
                et6034a_set_led(RGB_LED_G, LED_BRIGHTNESS_ON);
                et6034a_set_led(RGB_LED_B, LED_BRIGHTNESS_OFF);
                break;
            case 2:  // Xanh dương (R=OFF, G=OFF, B=ON)
                et6034a_set_led(RGB_LED_R, LED_BRIGHTNESS_OFF);
                et6034a_set_led(RGB_LED_G, LED_BRIGHTNESS_OFF);
                et6034a_set_led(RGB_LED_B, LED_BRIGHTNESS_ON);
                break;
            case 3:  // Vàng (R=ON, G=ON, B=OFF)
                et6034a_set_led(RGB_LED_R, LED_BRIGHTNESS_ON);
                et6034a_set_led(RGB_LED_G, LED_BRIGHTNESS_ON);
                et6034a_set_led(RGB_LED_B, LED_BRIGHTNESS_OFF);
                break;
            case 4:  // Tím (R=ON, G=OFF, B=ON)
                et6034a_set_led(RGB_LED_R, LED_BRIGHTNESS_ON);
                et6034a_set_led(RGB_LED_G, LED_BRIGHTNESS_OFF);
                et6034a_set_led(RGB_LED_B, LED_BRIGHTNESS_ON);
                break;
            case 5:  // Cyan/Xanh lơ (R=OFF, G=ON, B=ON)
                et6034a_set_led(RGB_LED_R, LED_BRIGHTNESS_OFF);
                et6034a_set_led(RGB_LED_G, LED_BRIGHTNESS_ON);
                et6034a_set_led(RGB_LED_B, LED_BRIGHTNESS_ON);
                break;
            case 6:  // Trắng (R=ON, G=ON, B=ON)
                et6034a_set_led(RGB_LED_R, LED_BRIGHTNESS_ON);
                et6034a_set_led(RGB_LED_G, LED_BRIGHTNESS_ON);
                et6034a_set_led(RGB_LED_B, LED_BRIGHTNESS_ON);
                break;
        }
        
        // Chuyển sang màu tiếp theo
        color_index = (color_index + 1) % color_count;
        
        // Đợi trước khi chuyển màu tiếp theo
        vTaskDelay(pdMS_TO_TICKS(RGB_COLOR_DURATION_MS));
    }
}

// ========= TASK =========

static void tsm12_touch_led_task(void *arg)
{
    tsm12_level_t levels[12];
    bool last_state[TOUCH_CHANNEL_COUNT] = {false, false, false, false};
    // Khởi tạo từ trạng thái đã lưu (thay vì tất cả false)
    bool led_on[TOUCH_CHANNEL_COUNT];
    for(int i = 0; i < TOUCH_CHANNEL_COUNT; i++) {
        led_on[i] = s_switch_states[i];  // Khởi tạo từ trạng thái đã lưu
    }
    TickType_t hold_start_time[TOUCH_CHANNEL_COUNT] = {0, 0, 0, 0};  // Thời gian bắt đầu giữ nút
    bool hold_triggered[TOUCH_CHANNEL_COUNT] = {false, false, false, false};  // Đã gọi hardreset chưa

    log_i("Touch-LED task started");

    while (1) {
        esp_err_t err = tsm12_read_all_levels(levels);
        if (err != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(TOUCH_POLL_INTERVAL_MS));
            continue;
        }

        // Đọc raw values để debug
        uint8_t raw_out[3] = {0};
        tsm12_read_regs(TSM12_REG_OUTPUT1, raw_out, 3);

        TickType_t current_time = xTaskGetTickCount();

        for (int i = 0; i < TOUCH_CHANNEL_COUNT; ++i) {
            bool is_touched  = (levels[i] != TSM12_LEVEL_NONE);
            bool was_touched = last_state[i];

            if (is_touched && !was_touched) {
                if(s_touch_locked)
                {
                    log_i("Touch %d (CS%d) disable", i, i+1);
                    continue;
                }
                hold_start_time[i] = current_time;
                hold_triggered[i] = false;  // Reset flag
                
                led_on[i] = !led_on[i]; // toggle trạng thái
                s_switch_states[i] = led_on[i];  // Cập nhật biến static

                uint8_t ch_r = s_touch_led_pair[i].ch_red;
                uint8_t ch_g = s_touch_led_pair[i].ch_green;

                // Debug: Log tất cả levels và raw values để kiểm tra mapping
                // log_i("Touch %d (CS%d) detected (lvl=%d) -> LED R%d/G%d | All levels: [%d,%d,%d,%d] | Raw: [0x%02X,0x%02X,0x%02X]",
                //       i, i+1, levels[i], ch_r, ch_g, levels[0], levels[1], levels[2], levels[3],
                //       raw_out[0], raw_out[1], raw_out[2]);

                if (led_on[i]) {
                    // log_i("  -> STATE=ON (GREEN) | Setting LED%d=ON, LED%d=OFF, Relay%d=ON", ch_g, ch_r, i + 1);
                    et6034a_set_led(ch_g, LED_BRIGHTNESS_ON);
                    et6034a_set_led(ch_r, LED_BRIGHTNESS_OFF);
                    hc595_set_relay(i, true);  // Relay ON
                } else {
                    // log_i("  -> STATE=OFF (RED) | Setting LED%d=ON, LED%d=OFF, Relay%d=OFF", ch_r, ch_g, i + 1);
                    et6034a_set_led(ch_r, LED_BRIGHTNESS_ON);
                    et6034a_set_led(ch_g, LED_BRIGHTNESS_OFF);
                    hc595_set_relay(i, false);  // Relay OFF
                }
                uint8_t switch_state;
                if (led_on[i]) {
                    switch_state = 1;
                } else {
                    switch_state = 0;
                }
                
                // Mapping switch physical → MQTT publish ID
                // Switch 1 (i=0, Touch 0, CS1) → publish id = 3
                // Switch 2 (i=1, Touch 1, CS2) → publish id = 1
                // Switch 3 (i=2, Touch 2, CS3) → publish id = 2
                // Switch 4 (i=3, Touch 3, CS4) → publish id = 4
                uint8_t switch_id;
                if (i == 0) {
                    switch_id = 3;  // Switch 1 → id 3
                }
                else if (i == 1) {
                    switch_id = 1;  // Switch 2 → id 1
                }
                else if (i == 2) {
                    switch_id = 2;  // Switch 3 → id 2
                }
                else if (i == 3) {
                    switch_id = 4;  // Switch 4 → id 4
                }
                else {
                    switch_id = i + 1;  // Default fallback
                }
                
                MQTT_PublishSwitchState(switch_id, switch_state);
                log_i("Published MQTT: Switch %d (Touch %d, CS%d) → publish id = %d, state = %d", i+1, i, i+1, switch_id, switch_state);
                
                // Lưu trạng thái vào flash
                s_switch_states[i] = led_on[i];
                uint8_t switch_states_array[4] = {
                    (uint8_t)(s_switch_states[0] ? 1 : 0),
                    (uint8_t)(s_switch_states[1] ? 1 : 0),
                    (uint8_t)(s_switch_states[2] ? 1 : 0),
                    (uint8_t)(s_switch_states[3] ? 1 : 0)
                };
                FlashHandler_saveSwitchState(switch_states_array);
                log_i("Saved switch state to flash: switch%d = %d", i + 1, switch_state);
            }
            // Xử lý khi đang giữ nút
            else if (is_touched && was_touched) {
                // Kiểm tra nếu đã giữ >= 5 giây và chưa gọi hardreset
                if (!hold_triggered[i] && hold_start_time[i] != 0) {
                    TickType_t hold_duration = current_time - hold_start_time[i];
                    if (hold_duration >= pdMS_TO_TICKS(TOUCH_HOLD_TIME_MS)) {
                        log_i("Touch %d (CS%d) held for 5 seconds - calling hardreset", i, i+1);
                        hold_triggered[i] = true;  // Đánh dấu đã gọi để tránh gọi nhiều lần
                        
                        s_rgb_hardreset_mode = true;
                        et6034a_set_led(RGB_LED_R, LED_BRIGHTNESS_ON);   // LED R (màu đỏ) ON
                        et6034a_set_led(RGB_LED_G, LED_BRIGHTNESS_ON);   // LED G (màu xanh lá) ON
                        et6034a_set_led(RGB_LED_B, LED_BRIGHTNESS_ON);  // LED B (màu xanh dương) ON
                        log_i("RGB LED: All colors ON (hardreset mode)");
                        GatewayConfig_hardResetInit();
                    }
                }
            }
            // Khi nhả nút - reset thời gian giữ
            else if (!is_touched && was_touched) {
                hold_start_time[i] = 0;
                hold_triggered[i] = false;
            }

            // Update last_state
            last_state[i] = is_touched;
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

    // 2. Init Relay driver (74HC595)
    err = hc595_init();
    if (err != ESP_OK) {
        log_e("hc595_init fail: %s", esp_err_to_name(err));
        return err;
    }

    // 3. Init TSM12
    err = tsm12_core_init();
    if (err != ESP_OK) {
        return err;
    }

    // 4. Khởi động: Áp dụng trạng thái theo STATE_MODE
    uint8_t state_mode = FlashHandler_getStateMode();
    uint8_t switch_states[4] = {0, 0, 0, 0};
    bool has_saved_state = FlashHandler_getSwitchState(switch_states);
    
    log_i("State mode: %d (%s), has_saved_state: %d", state_mode,
          state_mode == 0 ? "Always OFF" : 
          state_mode == 1 ? "Always ON" : "Recover state",
          has_saved_state);
    log_i("Switch states from flash: [%d,%d,%d,%d]", 
          switch_states[0], switch_states[1], switch_states[2], switch_states[3]);
    
    for (int i = 0; i < TOUCH_CHANNEL_COUNT; ++i) {
        uint8_t ch_r = s_touch_led_pair[i].ch_red;
        uint8_t ch_g = s_touch_led_pair[i].ch_green;
        
        // Xác định trạng thái ban đầu theo STATE_MODE
        bool initial_state = false;
        if (state_mode == 0) {
            // STATE_MODE = 0: Tất cả tắt
            initial_state = false;
            log_i("Switch %d: STATE_MODE=0 (Always OFF) -> OFF", i+1);
        } else if (state_mode == 1) {
            // STATE_MODE = 1: Tất cả bật
            initial_state = true;
            log_i("Switch %d: STATE_MODE=1 (Always ON) -> ON", i+1);
        } else {
            // STATE_MODE = 2: Khôi phục trạng thái cũ
            if (has_saved_state) {
                // Có dữ liệu đã lưu, khôi phục từ flash
                initial_state = (switch_states[i] == 1);
                log_i("Switch %d: STATE_MODE=2 (Recover), saved_state=%d -> %s", 
                      i+1, switch_states[i], initial_state ? "ON" : "OFF");
            } else {
                // Không có dữ liệu đã lưu, mặc định TẮT (không phải bật)
                initial_state = false;
                log_i("Switch %d: STATE_MODE=2 (Recover) but no saved state -> OFF (default)", i+1);
            }
        }
        
        // Lưu trạng thái vào biến static
        s_switch_states[i] = initial_state;
        
        // Áp dụng trạng thái lên LED và Relay
        if (initial_state) {
            // TRẠNG THÁI "BẬT" → LED XANH + RELAY ON
            et6034a_set_led(ch_g, LED_BRIGHTNESS_ON);
            et6034a_set_led(ch_r, LED_BRIGHTNESS_OFF);
            hc595_set_relay(i, true);  // Relay ON
        } else {
            // TRẠNG THÁI "TẮT" → LED ĐỎ + RELAY OFF
            et6034a_set_led(ch_r, LED_BRIGHTNESS_ON);
            et6034a_set_led(ch_g, LED_BRIGHTNESS_OFF);
            hc595_set_relay(i, false);  // Relay OFF
        }
    }
    log_i("Initial state applied: mode=%d, states=[%d,%d,%d,%d]", 
          state_mode, s_switch_states[0], s_switch_states[1], 
          s_switch_states[2], s_switch_states[3]);
    
    // Lưu trạng thái ban đầu vào flash (để đảm bảo có dữ liệu cho lần khởi động sau)
    uint8_t switch_states_array[4] = {
        (uint8_t)(s_switch_states[0] ? 1 : 0),
        (uint8_t)(s_switch_states[1] ? 1 : 0),
        (uint8_t)(s_switch_states[2] ? 1 : 0),
        (uint8_t)(s_switch_states[3] ? 1 : 0)
    };
    FlashHandler_saveSwitchState(switch_states_array);
    log_i("Saved initial switch states to flash: [%d,%d,%d,%d]", 
          switch_states_array[0], switch_states_array[1], 
          switch_states_array[2], switch_states_array[3]);

    // 5. Khởi tạo flag RGB hardreset mode
    s_rgb_hardreset_mode = false;

    // 6. Tạo task đọc touch + điều khiển LED
    BaseType_t ret = xTaskCreate(
        tsm12_touch_led_task,
        "tsm12_touch_led",
        4096,
        NULL,
        5,
        &s_task_handle);

    if (ret != pdPASS) {
        log_e("Create touch task fail");
        s_task_handle = NULL;
        return ESP_FAIL;
    }

    // 7. Tạo task chuyển màu LED RGB liên tục
    ret = xTaskCreate(
        tsm12_rgb_color_cycle_task,
        "tsm12_rgb_cycle",
        2048,
        NULL,
        4,  // Priority thấp hơn touch task
        &s_rgb_task_handle);

    if (ret != pdPASS) {
        log_e("Create RGB color cycle task fail");
        s_rgb_task_handle = NULL;
        // Không return lỗi vì đây là tính năng phụ
    } else {
        log_i("RGB LED color cycle task started");
    }

    s_task_started = true;
    log_i("TSM12 touch-LED started");
    return ESP_OK;
}
void tsm12_set_touch_lock(uint8_t state)
{
    s_touch_locked = (state == 1);
    log_i("Touch lock state changed: %s", s_touch_locked ? "LOCKED" : "UNLOCKED");
}