#include "door.h"

extern const struct gpio_dt_spec button_1;
void FINGER_Power();
void FINGER_Init();
void FINGER_Power_off();
void INT_button_task();