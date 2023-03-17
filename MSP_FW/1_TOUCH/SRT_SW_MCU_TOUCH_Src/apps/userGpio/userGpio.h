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


void userGpio_init();
#endif /* APPS_USERGPIO_USERGPIO_H_ */
