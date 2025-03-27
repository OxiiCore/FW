/**
 ******************************************************************************
 * @file    Uart_Cook_1.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __UART_COOK_1_H
#define __UART_COOK_1_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/uart.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define UART_NUM_COOK_1         UART_NUM_1

/* Exported functions ------------------------------------------------------- */
void Uart_Cook_1_Initialize();
void uartCook1_sendCook1State(uint8_t state, bool ack);
void uartCook1_sendLockTouch(bool state);
void uartCook1_sendGetData();

#endif /*__UART_COOK_1_H*/

