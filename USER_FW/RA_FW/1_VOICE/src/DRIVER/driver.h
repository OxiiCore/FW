/**
 ******************************************************************************
 * @file    driver.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __DRIVER_DRIVER_H
#define __DRIVER_DRIVER_H

/* Includes ------------------------------------------------------------------*/
#include "r_ioport.h"

/* Exported macro ------------------------------------------------------------*/
#define PIN_RELAY_1         BSP_IO_PORT_02_PIN_13
#define PIN_RELAY_2         BSP_IO_PORT_04_PIN_02
#define PIN_RELAY_3         BSP_IO_PORT_04_PIN_01
#define PIN_RELAY_4         BSP_IO_PORT_04_PIN_00

#define PIN_LED_BTN_1       BSP_IO_PORT_00_PIN_15
#define PIN_LED_BTN_2       BSP_IO_PORT_04_PIN_09
#define PIN_LED_BTN_3       BSP_IO_PORT_05_PIN_01
#define PIN_LED_BTN_4       BSP_IO_PORT_02_PIN_10

#define PIN_RST_ESP         BSP_IO_PORT_00_PIN_14

#define HAL_Delay(ms)       R_BSP_SoftwareDelay(ms, BSP_DELAY_UNITS_MILLISECONDS);

/* Exported functions ------------------------------------------------------- */
void driver_init();

#endif /* __DRIVER_DRIVER_H */
