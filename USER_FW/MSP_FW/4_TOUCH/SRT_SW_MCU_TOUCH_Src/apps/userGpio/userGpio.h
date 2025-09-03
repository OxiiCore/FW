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
#define SHCP_PORT   GPIO_PORT_P2
#define SHCP_PIN    GPIO_PIN5

#define STCP_PORT   GPIO_PORT_P2
#define STCP_PIN    GPIO_PIN6

#define DS_PORT     GPIO_PORT_P2
#define DS_PIN      GPIO_PIN4

#define ZCR_PORT    GPIO_PORT_P1
#define ZCR_PIN     GPIO_PIN0

/* Exported functions ------------------------------------------------------- */
void userGpio_init();

#endif /* __APPS_USER_GPIO_H */
