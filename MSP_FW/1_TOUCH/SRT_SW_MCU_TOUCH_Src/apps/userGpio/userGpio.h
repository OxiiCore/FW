/**
 ******************************************************************************
 * @file    userGpio.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __APPS_USER_GPIO_H
#define __APPS_USER_GPIO_H

/* Includes ------------------------------------------------------------------*/
#include "gpio.h"

/* Exported macro ------------------------------------------------------------*/
#define PORT_RELAY_1     GPIO_PORT_P1
#define PIN_RELAY_1     GPIO_PIN6
#define PORT_RELAY_2     GPIO_PORT_P1
#define PIN_RELAY_2     GPIO_PIN5
#define PORT_LED_BTN_1       GPIO_PORT_P1
#define PIN_LED_BTN_1       GPIO_PIN2

#define CF_PORT    GPIO_PORT_P1
#define CF_PIN     GPIO_PIN1

#define ZCR_PORT    GPIO_PORT_P1
#define ZCR_PIN     GPIO_PIN0

/* Exported functions ------------------------------------------------------- */
void userGpio_init();

#endif /* __APPS_USER_GPIO_H */
