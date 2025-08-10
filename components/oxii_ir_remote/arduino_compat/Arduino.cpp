#include "Arduino.h"

#ifdef __cplusplus
SerialMock Serial;
extern "C" {
#endif

unsigned long millis(void) {
    return (unsigned long)(esp_timer_get_time() / 1000ULL);
}

unsigned long micros(void) {
    return (unsigned long)esp_timer_get_time();
}

void delay(unsigned long ms) {
    vTaskDelay(pdMS_TO_TICKS(ms));
}

void delayMicroseconds(unsigned int us) {
    if (us) {
        esp_rom_delay_us(us);
    }
}

void yield(void) {
    vTaskDelay(1);
}

void pinMode(uint8_t pin, uint8_t mode) {
    gpio_config_t io_conf = {};
    io_conf.pin_bit_mask = (1ULL << pin);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    io_conf.intr_type = GPIO_INTR_DISABLE;
    
    if (mode == OUTPUT) {
        io_conf.mode = GPIO_MODE_OUTPUT;
    } else if (mode == INPUT) {
        io_conf.mode = GPIO_MODE_INPUT;
    } else if (mode == INPUT_PULLUP) {
        io_conf.mode = GPIO_MODE_INPUT;
        io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    }
    
    gpio_config(&io_conf);
}

void digitalWrite(uint8_t pin, uint8_t val) {
    gpio_set_level((gpio_num_t)pin, val);
}

int digitalRead(uint8_t pin) {
    return gpio_get_level((gpio_num_t)pin);
}

}
