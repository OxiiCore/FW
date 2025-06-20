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
typedef struct
{
    int8_t cook1_level;
    uint16_t cook1_power;
    uint16_t cook1_temp;
    int8_t cook1_error;
} cook1_state_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define UART_NUM_COOK_1         UART_NUM_1

/* Exported functions ------------------------------------------------------- */
void Uart_Cook_1_Initialize();
void uartCook1_sendCook1Level(int8_t val, bool ack);
void uartCook1_sendCook1Power(uint16_t val, bool ack);
void uartCook1_sendCook1Temp(uint16_t val, bool ack);
void uartCook1_sendLockTouch(bool state);
void uartCook1_sendCountDown(uint32_t val);
void uartCook1_resetCountDown(bool state);
void uartCook1_sendGetData();
void uartCook1_sendGetError();

#endif /*__UART_COOK_1_H*/

