#ifndef OXII_UART_TOUCH_H
#define OXII_UART_TOUCH_H

/* Includes ------------------------------------------------------------------*/
#include "driver/gpio.h"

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

#define OXII_UART_TOUCH_CNT         1

typedef enum {
    OXII_TOUCH_ACTION_NONE = 0,
    OXII_TOUCH_ACTION_SWITCH,
    OXII_TOUCH_ACTION_HARD_RESET,
} oxii_touch_action_t;

typedef struct {
    oxii_touch_action_t action;
    uint8_t switch_id;
    uint8_t switch_state;
} oxii_touch_command_t;

/* Exported functions ------------------------------------------------------- */
void oxii_uart_touch_init();

oxii_touch_command_t oxii_uart_touch_get_action();

void oxii_uart_touch_set_switch_state(uint8_t switch_id, uint8_t switch_state);
void oxii_uart_touch_lock(bool is_lock);
void oxii_uart_reset_msp430(void);
void oxii_uart_touch_blink_back_light(bool is_blink);

#ifdef __cplusplus
}
#endif

#endif // OXII_UART_TOUCH_H 