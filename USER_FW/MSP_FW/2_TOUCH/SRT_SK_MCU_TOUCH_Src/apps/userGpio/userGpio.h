/**
 ******************************************************************************
 * @file    userGpio.h
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/

#ifndef __APPS_USER_GPIO_H
#define __APPS_USER_GPIO_H

/* Includes ------------------------------------------------------------------*/
#include "gpio.h"

/* Exported macro ------------------------------------------------------------*/
#define CF_PORT             GPIO_PORT_P1
#define CF_PIN              GPIO_PIN1

#define ZCR_PORT            GPIO_PORT_P1
#define ZCR_PIN             GPIO_PIN0

/* Exported functions ------------------------------------------------------- */
void userGpio_init();

#endif /* __APPS_USER_GPIO_H */
