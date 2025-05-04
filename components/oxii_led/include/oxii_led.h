/**
 ******************************************************************************
 * @file    oxii_led.h
 * @author  OXII Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef OXII_LED_H
#define OXII_LED_H

/* Includes ------------------------------------------------------------------*/
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    OXII_LED_RGB_COLOR_OFF = 0,
    OXII_LED_RGB_COLOR_BLUE,
    OXII_LED_RGB_COLOR_GREEN,
    OXII_LED_RGB_COLOR_RED,
    OXII_LED_RGB_COLOR_YELLOW,
    OXII_LED_RGB_COLOR_PINK,
    OXII_LED_RGB_COLOR_CYAN,
    OXII_LED_RGB_COLOR_WHITE
} oxii_led_rgb_color_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define OXII_LED_RGB_RED_PIN      GPIO_NUM_13
#define OXII_LED_RGB_GREEN_PIN    GPIO_NUM_14
#define OXII_LED_RGB_BLUE_PIN     GPIO_NUM_15
#define OXII_LED_SWITCH_PIN       GPIO_NUM_33



/* Exported functions ------------------------------------------------------- */
void oxii_led_init();
void oxii_led_rgb_set_color(oxii_led_rgb_color_t color);
void oxii_led_switch_set_percent(uint8_t percent);

/* Callback functions ------------------------------------------------------- */


#ifdef __cplusplus
}
#endif

#endif /* __OXII_LED_RGB_H */