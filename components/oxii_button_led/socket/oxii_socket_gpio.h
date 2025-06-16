#pragma once

#include "oxii_button_led.h"
#include "driver/gpio.h"

// Sử dụng chip AM01B; Hiện tại viết cho HW mã Socket M2-V1
/* Exported macro ------------------------------------------------------------*/
#define OXII_SOCKET_1_LED_BLUE          GPIO_NUM_26
#define OXII_SOCKET_1_LED_RED           GPIO_NUM_25

#define OXII_SOCKET_2_LED_BLUE          GPIO_NUM_32
#define OXII_SOCKET_2_LED_RED           GPIO_NUM_33

#define OXII_SOCKET_1_RELAY             GPIO_NUM_13
#define OXII_SOCKET_2_RELAY             GPIO_NUM_4

#define OXII_SOCKET_1_BUTTON            GPIO_NUM_14
#define BUTTON_CTRL_SOCKET              GPIO_NUM_27


void oxii_socket_gpio_init(void);
oxii_button_command_t oxii_socket_gpio_get_command(void);
void oxii_socket_gpio_set_socket_state(bool socket_state);
void oxii_socket_gpio_lock_touch(bool is_lock);

// LED Blink API (chỉ cho Button 1)
void oxii_socket_gpio_start_blink(oxii_led_indicator_t indicator);

