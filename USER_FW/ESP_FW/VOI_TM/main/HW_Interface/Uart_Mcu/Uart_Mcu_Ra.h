/**
 ******************************************************************************
 * @file    Uart_Mcu_Ra.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __UART_MCU_RA_H
#define __UART_MCU_RA_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/uart.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define UART_NUM_RA             UART_NUM_1

/* Exported functions ------------------------------------------------------- */
void Uart_Ra_Initialize();

#endif /*__UART_MCU_RA_H*/

