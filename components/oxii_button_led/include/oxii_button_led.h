#pragma once

/* Includes ------------------------------------------------------------------*/
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    OXII_BUTTON_ACTION_NONE = 0,
    OXII_BUTTON_ACTION_SWITCH,
    OXII_BUTTON_ACTION_HARD_RESET,
} oxii_button_action_t;

typedef struct {
    oxii_button_action_t action;
    uint8_t button_id;
    uint8_t button_state;
} oxii_button_command_t;

/* Exported functions ------------------------------------------------------- */
void oxii_button_led_init(void);

oxii_button_command_t oxii_button_led_get_command(void);
bool oxii_button_led_is_new_command(void);

void oxii_button_led_set_state(uint8_t button_id, uint8_t button_state);
void oxii_button_led_lock(bool is_lock);

#ifdef __cplusplus
}
#endif
