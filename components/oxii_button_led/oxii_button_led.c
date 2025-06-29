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

void oxii_button_led_set_command(uint8_t button_id, uint8_t button_state, bool is_action_switch)
{
#if defined(OXII_SOCKET_M2_V1)
    // TODO: Implement for socket if needed
    (void)button_id;
    (void)button_state;
#elif defined(OXII_SWITCH_V4)
    oxii_switch_uart_set_command(button_id, button_state, is_action_switch);
#endif
}

void oxii_button_led_set_command_combined(uint8_t button_id_mask, uint8_t button_state_mask, bool is_action_switch)
{
#if defined(OXII_SOCKET_M2_V1)
    // TODO: Implement for socket if needed
    (void)button_id_mask;
    (void)button_state_mask;
#elif defined(OXII_SWITCH_V4)
    oxii_switch_uart_set_command_combined(button_id_mask, button_state_mask, is_action_switch);
#endif
}

void oxii_button_led_set_switch_state(uint8_t button_id, uint8_t button_state)
{
#if defined(OXII_SOCKET_M2_V1)
    (void)button_id;
    oxii_socket_gpio_set_socket_state(button_state);
#elif defined(OXII_SWITCH_V4)
    oxii_switch_uart_set_switch_state(button_id, button_state);
#endif
}

uint8_t oxii_button_led_get_max_button(void)
{
#if defined(OXII_SOCKET_M2_V1)
    return 1;
#elif defined(OXII_SWITCH_V4)
    return oxii_switch_uart_get_max_switch();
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

void oxii_button_led_get_switch_state(void)
{
#if defined(OXII_SOCKET_M2_V1)

#elif defined(OXII_SWITCH_V4)
    oxii_switch_uart_get_switch_state();
#endif
}
void oxii_button_led_set_led_indicator(oxii_led_indicator_t indicator)
{
#if defined(OXII_SOCKET_M2_V1)
    oxii_socket_gpio_start_blink(indicator);
#elif defined(OXII_SWITCH_V4)
    oxii_led_rgb_set_color_by_indicator(indicator);
#endif
}
// void oxii_button_led_set_led_indicator(bool is_on)
// {
// #if defined(OXII_SOCKET_M2_V1)
//     oxii_socket_gpio_lock_touch(is_lock);
// #elif defined(OXII_SWITCH_V4)
//     oxii_switch_uart_lock(is_lock);
// #endif
// }