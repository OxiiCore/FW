#pragma once

/* Includes ------------------------------------------------------------------*/
#include "driver/gpio.h"
#include "oxii_button_led.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported macro ------------------------------------------------------------*/
// Tag using in firmware, back end and front end
/* Communicate with MSP430 ---------------------------------------------------- */
#define OXII_TAG_SWITCH_WRITE        "W_SWITCH"       // Write switch: off/on
#define OXII_TAG_SWITCH_LOCK_TOUCH   "lock_touch"     // Lock touch
#define OXII_TAG_SWITCH_BLINK_BL     "locateSwitch"   // Blink backlight touch
#define OXII_TAG_SWITCH_RESTORE_MODE "STATE_MODE"     // 0: always off, 1: always on, 2: restore previous state

#define OXII_UART_TOUCH_PORT        UART_NUM_2
#define OXII_UART_TOUCH_BAUDRATE    115200
#define OXII_UART_TOUCH_RXD_PIN     GPIO_NUM_27
#define OXII_UART_TOUCH_TXD_PIN     GPIO_NUM_26

typedef enum
{
    OXII_LED_RGB_COLOR_OFF = 0,
    OXII_LED_RGB_COLOR_BLUE,
    OXII_LED_RGB_COLOR_GREEN,
    OXII_LED_RGB_COLOR_RED,
    OXII_LED_RGB_COLOR_YELLOW,
    OXII_LED_RGB_COLOR_PINK,
    OXII_LED_RGB_COLOR_CYAN,
    OXII_LED_RGB_COLOR_WHITE,
    OXII_LED_RGB_COLOR_ON_ALL,
} oxii_led_rgb_color_t;

/* Exported functions ------------------------------------------------------- */
void oxii_switch_uart_init(void);

oxii_button_command_t oxii_switch_uart_get_command(void);

// Đồng bộ 1 nút với giá trị on/off của nó
void oxii_switch_uart_set_command(uint8_t button_id, uint8_t button_state, bool is_action_switch);

// Đồng bộ nhiều nút cùng lúc (tối ưu cho voice control)
void oxii_switch_uart_set_command_combined(uint8_t button_id_mask, uint8_t button_state_mask, bool is_action_switch);

void oxii_led_rgb_set_color(oxii_led_rgb_color_t color);
void oxii_switch_uart_set_switch_state(uint8_t switch_id, uint8_t switch_state);
void oxii_switch_uart_lock(bool is_lock);
void oxii_switch_uart_reset_msp430(void);
void oxii_switch_uart_blink_back_light(bool is_blink);
void oxii_switch_uart_get_switch_state(void);
uint8_t oxii_switch_uart_get_max_switch(void);
void oxii_led_rgb_set_color_by_indicator(oxii_led_indicator_t indicator);

#ifdef __cplusplus
}
#endif