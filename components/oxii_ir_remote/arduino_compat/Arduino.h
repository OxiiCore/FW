#pragma once

// Undefine UNIT_TEST nếu nó được define
#ifdef UNIT_TEST
#undef UNIT_TEST
#endif

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string>  // C++ string
#include <vector>  // C++ vector

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "soc/gpio_sig_map.h"

#ifdef __cplusplus
#include "WString.h"

// Arduino Serial mock (C++)
struct SerialMock {
    template<typename T>
    void print(const T&) {}
    template<typename T>
    void println(const T&) {}
};
extern SerialMock Serial;

extern "C" {
#endif

// Arduino compatibility defines
#define HIGH 1
#define LOW 0
#define INPUT GPIO_MODE_INPUT
#define OUTPUT GPIO_MODE_OUTPUT
#define INPUT_PULLUP GPIO_MODE_INPUT
#define FALLING GPIO_INTR_NEGEDGE
#define RISING GPIO_INTR_POSEDGE

#define F_CPU 240000000UL
#define ARDUINO 200

// Arduino data types
typedef bool boolean;
typedef uint8_t byte;

// Arduino F() macro for flash string literals
// Trong ESP32, strings đã được tự động lưu trong flash, nên F() chỉ cần return pointer
#define F(string_literal) (string_literal)

// Arduino PROGMEM macros (cho compatibility)
#define PROGMEM
#define pgm_read_byte(addr) (*(const unsigned char *)(addr))
#define pgm_read_word(addr) (*(const unsigned short *)(addr))
#define pgm_read_dword(addr) (*(const unsigned long *)(addr))

// Arduino functions
unsigned long millis(void);
unsigned long micros(void);
void delay(unsigned long ms);
void delayMicroseconds(unsigned int us);
void yield(void);

// Pin functions
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t val);
int digitalRead(uint8_t pin);



#ifdef __cplusplus
}
#endif
