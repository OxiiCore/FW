/**
 ******************************************************************************
 * @file    UartRadar.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __UART_RADAR_H
#define __UART_RADAR_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/uart.h"
#include "driver/gpio.h"

/* Exported types ------------------------------------------------------------*/
typedef struct
{
    bool human_detect;
    bool state_detect;
    uint16_t range;
} data_radar_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define UART_NUM_RADAR      UART_NUM_1

/* Exported functions ------------------------------------------------------- */
void Radar_Initialize();

#endif /*__UART_RADAR_H*/

