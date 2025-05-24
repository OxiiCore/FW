#include "oxii_button_led.h"
#include "oxii_version.h"

#if defined(OXII_SOCKET_M2_V1)
#include "oxii_socket_gpio.h"
#elif defined(OXII_SWITCH_V4)
#include "oxii_switch_uart.h"
#else
#error "Please define DEVICE TYPE in oxii_version.h"
#endif



void oxii_button_led_init(void)
{
#if defined(OXII_SOCKET_M2_V1)
    oxii_socket_gpio_init();
#elif defined(OXII_SWITCH_V4)
    oxii_switch_uart_init();
#endif
}

oxii_button_command_t oxii_button_led_get_command(void)
{
#if defined(OXII_SOCKET_M2_V1)
    return oxii_socket_gpio_get_command();
#elif defined(OXII_SWITCH_V4)
    return oxii_switch_uart_get_command();
#endif
}

void oxii_button_led_set_state(uint8_t button_id, uint8_t button_state)
{
#if defined(OXII_SOCKET_M2_V1)
    oxii_socket_gpio_set_socket_state(button_id, button_state);
#elif defined(OXII_SWITCH_V4)
    oxii_switch_uart_set_state(button_id, button_state);
#endif
}

void oxii_button_led_lock(bool is_lock)
{
#if defined(OXII_SOCKET_M2_V1)
    oxii_socket_gpio_lock_touch(is_lock);
#elif defined(OXII_SWITCH_V4)
    oxii_switch_uart_lock(is_lock);
#endif
}