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
#define LED_INDICATE    GPIO_NUM_2

#define DK_RES          GPIO_NUM_12
#define DK_MD           GPIO_NUM_13

#define HMI_RES         GPIO_NUM_26
#define HMI_MD          GPIO_NUM_27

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