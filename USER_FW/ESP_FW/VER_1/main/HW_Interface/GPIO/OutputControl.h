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
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define BUTTON_1            GPIO_NUM_32
#define BUTTON_2            GPIO_NUM_33
#define BUTTON_3            GPIO_NUM_25
#define BUTTON_4            GPIO_NUM_26

/* Exported functions ------------------------------------------------------- */
void GPIO_Initialize();

void Out_ledWaitConnect();
void Out_ledFailConnect();
void Out_ledHardReset();

void Out_setButton(gpio_num_t gpio_num);
void Out_processDoor(char *cmd);

#endif /*__OUTPUT_CONTROL_H*/