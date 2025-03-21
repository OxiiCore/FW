/**
 ******************************************************************************
 * @file    OutputControl.h
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/

#ifndef __OUTPUT_CONTROL_H
#define __OUTPUT_CONTROL_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/gpio.h"
#include "driver/ledc.h"

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    COLOR_NONE = 0,
    COLOR_RED,
    COLOR_BLUE,
} led_color;

typedef enum
{
    LED_STATUS_RED_1 = 0,
    LED_STATUS_BLUE_1,
    LED_STATUS_RED_2,
    LED_STATUS_BLUE_2,
    LED_STATUS_RED_3,
    LED_STATUS_BLUE_3,
} led_status;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define LED_RED_PWM         GPIO_NUM_32

#define LED_RED_1           GPIO_NUM_33
#define LED_GREEN_1         GPIO_NUM_25
#define LED_BLUE_1          GPIO_NUM_26

#define LED_RED_2           GPIO_NUM_27
#define LED_GREEN_2         GPIO_NUM_14
#define LED_BLUE_2          GPIO_NUM_13

#define LED_RED_3           GPIO_NUM_4
#define LED_GREEN_3         GPIO_NUM_39
#define LED_BLUE_3          GPIO_NUM_17

#define BUTTON_1            GPIO_NUM_36

/* Exported functions ------------------------------------------------------- */
void GPIO_Initialize();

void Out_setLedColor(uint8_t color);
void Out_ledStart();
void Out_ledWaitConnect();
void Out_ledFailConnect();
void Out_ledHardReset();

#endif /*__OUTPUT_CONTROL_H*/