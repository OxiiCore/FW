/**
 ******************************************************************************
 * @file    uartMcu.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __APP_UART_MCU_H
#define __APP_UART_MCU_H

/* Includes ------------------------------------------------------------------*/
#include <stdbool.h>
#include <stdint.h>
#include "r_sci_uart.h"

/* Exported macro ------------------------------------------------------------*/
#define PRO_CALL_SWITCH "locateSwitch"

/* Exported functions ------------------------------------------------------- */
void uartMcu_Init(void);
void uartMcu_Task(void);
void uartMcu_SendFrame(uint8_t *frame, uint16_t len);
void uartMcu_SendMessage(char* str);
void uartMcu_sendCallSwitch(uint8_t state);

#endif /* __APP_UART_MCU_H */
