

#ifndef _DOOR_H_
#define _DOOR_H_

#ifdef __cplusplus
extern "C" {
#endif
#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/pm/pm.h>
#include <zephyr/pm/device.h>
#include <zephyr/pm/policy.h>

#include "gpio_door.h"
#include "key_pad.h"
#include "motor.h"
#include "led.h"
#include "led_app.h"
#include "mainfunctionlist_app.h"
#include "timebase.h"
#include "nvs_data.h"
#include "user_app.h"
#include "uart_dri.h"
#include "fingerprtint.h"
#include "fingerprint.h"
#include "fingerprint_dri.h"
#include "sum.h"
#include "global_fn.h"
#include "queue.h"
#include "audio.h"
extern bool button_pressed_flag_2;
extern bool reset_required;
// extern const struct device *const cons;

extern uint8_t g_FN_1;;// hoc van tay
extern bool g_FN_2 ;
extern bool g_KEY_1 ;
extern bool g_KEY_2 ;
extern struct gpio_dt_spec MOTOR_POWER;
#define u8 uint8_t

#ifdef __cplusplus
}
#endif

#endif /* _DOOR_H_ */
