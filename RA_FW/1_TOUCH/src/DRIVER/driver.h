/*
 * driver.h
 *
 *  Created on: Nov 6, 2021
 *      Author: TranQuangThai
 */

#ifndef DRIVER_DRIVER_H_
#define DRIVER_DRIVER_H_
#include "r_ioport.h"


#define PIN_RELAY_1     BSP_IO_PORT_02_PIN_13
#define PIN_RELAY_2     BSP_IO_PORT_04_PIN_02
#define PIN_RELAY_3     BSP_IO_PORT_04_PIN_01
#define PIN_RELAY_4     BSP_IO_PORT_04_PIN_00

#define PIN_LED_BTN_1       BSP_IO_PORT_00_PIN_15
#define PIN_LED_BTN_2       BSP_IO_PORT_04_PIN_09
#define PIN_LED_BTN_3       BSP_IO_PORT_05_PIN_01
#define PIN_LED_BTN_4       BSP_IO_PORT_02_PIN_10



#define PIN_RST_ESP   BSP_IO_PORT_00_PIN_14







#define HAL_Delay(ms)     R_BSP_SoftwareDelay(ms, BSP_DELAY_UNITS_MILLISECONDS);

void driver_init();

#endif /* DRIVER_DRIVER_H_ */
