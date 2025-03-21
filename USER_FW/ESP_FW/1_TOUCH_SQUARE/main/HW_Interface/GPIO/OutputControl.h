/**
 ******************************************************************************
 * @file    OutputControl.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __OUTPUT_CONTROL_H
#define __OUTPUT_CONTROL_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    COLOR_NONE = 0,
    COLOR_BLUE,
    COLOR_GREEN,
    COLOR_RED,
    COLOR_YELLOW,
    COLOR_PINK,
    COLOR_CYAN,
    COLOR_WHITE
} led_color;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define LED_RED         GPIO_NUM_15
#define LED_GREEN       GPIO_NUM_14
#define LED_BLUE        GPIO_NUM_27
#define LED_SWITCH      GPIO_NUM_4

#define RELAY_CTL       GPIO_NUM_12
#define LOCK_MANUAL     GPIO_NUM_22
#define RELAY_STATUS    GPIO_NUM_23

/* Exported functions ------------------------------------------------------- */
void GPIO_Initialize();

void Out_setLed(gpio_num_t gpio, uint8_t state);
void Out_setLockManual(uint8_t state);
void Out_setRelay(gpio_num_t gpio, uint8_t state);
void Out_setAllLed_RGB(uint8_t state);
void Out_setLedSwitch(int8_t percent);
void Out_setLedSwitchFade(int8_t percent, uint32_t time);
void Out_setLedColor(uint8_t color);

void Out_ledWaitConnect();
void Out_ledFailConnect();
void Out_ledAddUser();
void Out_ledHardReset();

#endif /*__OUTPUT_CONTROL_H*/