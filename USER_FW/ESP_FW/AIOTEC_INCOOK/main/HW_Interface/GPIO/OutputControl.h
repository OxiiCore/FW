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
    COLOR_RED,
    COLOR_PINK,
    COLOR_MAX,
} led_color;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define LED_RED         GPIO_NUM_33
#define LED_BLUE        GPIO_NUM_25

#define RES_COOK1        GPIO_NUM_26
#define MD_COOK1         GPIO_NUM_27

#define RES_COOK2        GPIO_NUM_19
#define MD_COOK2         GPIO_NUM_18

/* Exported functions ------------------------------------------------------- */
void GPIO_Initialize();

void Out_setLed(gpio_num_t gpio, uint8_t state);
void Out_setLedColor(uint8_t color);

void Out_ledWaitConnect();
void Out_ledFailConnect();
void Out_ledAddUser();
void Out_ledHardReset();

void Restart_Device(bool state);

#endif /*__OUTPUT_CONTROL_H*/