/**
 ******************************************************************************
 * @file    Uart_Cook_2.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

 #ifndef __UART_COOK_2_H
 #define __UART_COOK_2_H
 
 /* Includes ------------------------------------------------------------------*/
 #include "Global.h"
 #include "driver/uart.h"
 
 /* Exported types ------------------------------------------------------------*/
 /* Exported constants --------------------------------------------------------*/
 /* Exported macro ------------------------------------------------------------*/
 #define UART_NUM_COOK_2         UART_NUM_2
 
 /* Exported functions ------------------------------------------------------- */
void Uart_Cook_2_Initialize();
void uartCook2_sendCook2State(uint8_t state, bool ack);
void uartCook2_sendLockTouch(bool state);
void uartCook2_sendGetData();
 
 #endif /*__UART_COOK_2_H*/
 
 