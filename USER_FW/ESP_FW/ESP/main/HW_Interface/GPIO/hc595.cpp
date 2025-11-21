#include "hc595.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "rom/ets_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// ========= LOG =========
static const char *TAG = "HC595";

#ifndef DISABLE_LOG_ALL
#define HC595_LOG_ON
#endif

#ifdef HC595_LOG_ON
#define log_i(fmt, ...)   ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define log_e(fmt, ...)   ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#define log_w(fmt, ...)   ESP_LOGW(TAG, fmt, ##__VA_ARGS__)
#else
#define log_i(...)
#define log_e(...)
#define log_w(...)
#endif

// ========= GPIO CONFIG =========
// Theo schematic: SDAT=IO6, SCLK=IO4, SLCH=IO5
#define HC595_SDAT_GPIO   6   // Serial Data
#define HC595_SCLK_GPIO   4   // Shift Clock
#define HC595_SLCH_GPIO   5   // Latch Clock

// ========= STATE =========
static bool s_inited = false;
static uint8_t s_relay_states = 0x00;  // Bit 0-3: RLY1-RLY4

// ========= PRIVATE FUNCTIONS =========

static void hc595_clock_pulse(void)
{
    // Clock pulse: LOW -> HIGH -> LOW (rising edge shifts data)
    gpio_set_level((gpio_num_t)HC595_SCLK_GPIO, 0);
    ets_delay_us(5);  // Small delay (5us)
    gpio_set_level((gpio_num_t)HC595_SCLK_GPIO, 1);
    ets_delay_us(5);
    gpio_set_level((gpio_num_t)HC595_SCLK_GPIO, 0);
    ets_delay_us(5);
}

static void hc595_latch_pulse(void)
{
    // Latch pulse: HIGH -> LOW -> HIGH (rising edge latches to output)
    gpio_set_level((gpio_num_t)HC595_SLCH_GPIO, 1);
    ets_delay_us(5);
    gpio_set_level((gpio_num_t)HC595_SLCH_GPIO, 0);
    ets_delay_us(5);
    gpio_set_level((gpio_num_t)HC595_SLCH_GPIO, 1);
    ets_delay_us(5);
}

static void hc595_shift_byte(uint8_t data)
{
    // Shift out 8 bits, MSB first (bit 7 -> Q7, bit 6 -> Q6, ..., bit 0 -> Q0)
    // Vì relay 2,3,4 đã hoạt động với MSB first
    for (int i = 7; i >= 0; i--) {
        // Set data bit before clock
        gpio_set_level((gpio_num_t)HC595_SDAT_GPIO, (data >> i) & 0x01);
        ets_delay_us(5);
        
        // Clock pulse (rising edge shifts data)
        hc595_clock_pulse();
    }
}

static esp_err_t hc595_update_outputs(void)
{
    // 74HC595: Q0=RLY1, Q1=RLY2, Q2=RLY3, Q3=RLY4
    // Khi shift MSB first: bit 7 -> Q7, bit 6 -> Q6, ..., bit 0 -> Q0
    // Vậy relay_states: bit 0 = RLY1, bit 1 = RLY2, bit 2 = RLY3, bit 3 = RLY4
    
    // Vì relay 2,3,4 hoạt động nhưng relay 1 không, có thể bit 0 bị mất
    // Thử đảo mapping: bit 3 -> Q0 (RLY1), bit 2 -> Q1 (RLY2), bit 1 -> Q2 (RLY3), bit 0 -> Q3 (RLY4)
    // Nhưng điều này sẽ làm sai relay 2,3,4
    
    // Hoặc có thể cần shift LSB first thay vì MSB first cho bit 0
    // Thử: đảo bit order trong data trước khi shift
    
    uint8_t data = 0x00;
    
    // Map relay states: bit 0=RLY1, bit 1=RLY2, bit 2=RLY3, bit 3=RLY4
    // Với MSB first: bit 3 -> Q3, bit 2 -> Q2, bit 1 -> Q1, bit 0 -> Q0
    // Vì relay 2,3,4 hoạt động, có nghĩa là:
    // - bit 1 (RLY2) -> Q1 ✓
    // - bit 2 (RLY3) -> Q2 ✓
    // - bit 3 (RLY4) -> Q3 ✓
    // Nhưng bit 0 (RLY1) -> Q0 không hoạt động
    
    // Có thể Q0 bị lỗi hoặc cần đảo bit 0 với bit 3
    // Thử: đảo bit 0 và bit 3, giữ nguyên bit 1 và bit 2
    // bit 3 -> Q0 (RLY1), bit 1 -> Q1 (RLY2), bit 2 -> Q2 (RLY3), bit 0 -> Q3 (RLY4)
    data = ((s_relay_states & 0x08) >> 3) |  // RLY4 (bit 3) -> Q0 (bit 0)
           ((s_relay_states & 0x02) << 0) |  // RLY2 (bit 1) -> Q1 (bit 1) - giữ nguyên
           ((s_relay_states & 0x04) >> 1) |  // RLY3 (bit 2) -> Q2 (bit 2) - giữ nguyên
           ((s_relay_states & 0x01) << 3);   // RLY1 (bit 0) -> Q3 (bit 3)
    
    // Debug log
    log_i("HC595 update: relay_states=0x%02X (RLY1=%d, RLY2=%d, RLY3=%d, RLY4=%d), data=0x%02X (Q0=%d, Q1=%d, Q2=%d, Q3=%d)",
          s_relay_states,
          (s_relay_states >> 0) & 0x01,
          (s_relay_states >> 1) & 0x01,
          (s_relay_states >> 2) & 0x01,
          (s_relay_states >> 3) & 0x01,
          data,
          (data >> 0) & 0x01,
          (data >> 1) & 0x01,
          (data >> 2) & 0x01,
          (data >> 3) & 0x01);
    
    // Shift out data (MSB first: bit 7 -> Q7, bit 6 -> Q6, ..., bit 0 -> Q0)
    hc595_shift_byte(data);
    
    // Latch to output
    hc595_latch_pulse();
    
    return ESP_OK;
}

// ========= PUBLIC API =========

esp_err_t hc595_init(void)
{
    if (s_inited) {
        log_w("HC595 already initialized");
        return ESP_OK;
    }

    // Configure GPIO pins
    gpio_config_t io_conf = {};
    io_conf.pin_bit_mask = (1ULL << HC595_SDAT_GPIO) | 
                           (1ULL << HC595_SCLK_GPIO) | 
                           (1ULL << HC595_SLCH_GPIO);
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.intr_type = GPIO_INTR_DISABLE;

    esp_err_t err = gpio_config(&io_conf);
    if (err != ESP_OK) {
        log_e("GPIO config failed: %s", esp_err_to_name(err));
        return err;
    }

    // Set initial state: all LOW
    gpio_set_level((gpio_num_t)HC595_SDAT_GPIO, 0);
    gpio_set_level((gpio_num_t)HC595_SCLK_GPIO, 0);  // Clock idle LOW
    gpio_set_level((gpio_num_t)HC595_SLCH_GPIO, 1);  // Latch idle HIGH

    // Initialize all relays OFF
    s_relay_states = 0x00;
    hc595_update_outputs();

    s_inited = true;
    log_i("HC595 initialized (SDAT=%d, SCLK=%d, SLCH=%d)", 
          HC595_SDAT_GPIO, HC595_SCLK_GPIO, HC595_SLCH_GPIO);
    
    return ESP_OK;
}

esp_err_t hc595_set_relay(uint8_t relay_idx, bool state)
{
    if (!s_inited) {
        log_e("HC595 not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    if (relay_idx >= 4) {
        log_e("Invalid relay index: %d (must be 0-3)", relay_idx);
        return ESP_ERR_INVALID_ARG;
    }

    // Update state
    if (state) {
        s_relay_states |= (1 << relay_idx);
    } else {
        s_relay_states &= ~(1 << relay_idx);
    }

    // Update hardware
    esp_err_t err = hc595_update_outputs();
    if (err == ESP_OK) {
        log_i("Relay %d set to %s", relay_idx + 1, state ? "ON" : "OFF");
    }

    return err;
}

bool hc595_get_relay(uint8_t relay_idx)
{
    if (relay_idx >= 4) {
        return false;
    }
    return (s_relay_states >> relay_idx) & 0x01;
}

esp_err_t hc595_set_all(uint8_t relay_states)
{
    if (!s_inited) {
        log_e("HC595 not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    s_relay_states = relay_states & 0x0F;  // Only use bits 0-3
    return hc595_update_outputs();
}

esp_err_t hc595_test_all(void)
{
    if (!s_inited) {
        log_e("HC595 not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    log_i("HC595 test: Testing all relays one by one...");
    
    // Test each relay individually
    for (int i = 0; i < 4; i++) {
        log_i("Test: Setting relay %d ON, others OFF", i + 1);
        s_relay_states = (1 << i);  // Only this relay ON
        hc595_update_outputs();
        vTaskDelay(pdMS_TO_TICKS(500));
        
        log_i("Test: Setting relay %d OFF", i + 1);
        s_relay_states = 0x00;  // All OFF
        hc595_update_outputs();
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    
    // Test all ON
    log_i("Test: Setting all relays ON");
    s_relay_states = 0x0F;
    hc595_update_outputs();
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // Test all OFF
    log_i("Test: Setting all relays OFF");
    s_relay_states = 0x00;
    hc595_update_outputs();
    
    log_i("HC595 test completed");
    return ESP_OK;
}

