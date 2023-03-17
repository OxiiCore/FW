/*
 * userGpio.h
 *
 *  Created on: May 6, 2022
 *      Author: tranq
 *      Editor: NguyenTienHung
 */

#ifndef APPS_USERGPIO_USERGPIO_H_
#define APPS_USERGPIO_USERGPIO_H_

#include "gpio.h"

#define SHCP_PORT   GPIO_PORT_P1
#define SHCP_PIN    GPIO_PIN2

#define STCP_PORT   GPIO_PORT_P1
#define STCP_PIN    GPIO_PIN3

#define DS_PORT     GPIO_PORT_P1
#define DS_PIN      GPIO_PIN1

#define ZCR_PORT    GPIO_PORT_P1
#define ZCR_PIN     GPIO_PIN0


void userGpio_init();
#endif /* APPS_USERGPIO_USERGPIO_H_ */
