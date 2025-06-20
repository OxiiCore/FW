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
 typedef struct
{
    int8_t cook2_level;
    uint16_t cook2_power;
    uint16_t cook2_temp;
    int8_t cook2_error;
} cook2_state_t;

 /* Exported constants --------------------------------------------------------*/
 /* Exported macro ------------------------------------------------------------*/
 #define UART_NUM_COOK_2         UART_NUM_2
 
 /* Exported functions ------------------------------------------------------- */
void Uart_Cook_2_Initialize();
void uartCook2_sendCook2Level(int8_t val, bool ack);
void uartCook2_sendCook2Power(uint16_t val, bool ack);
void uartCook2_sendCook2Temp(uint16_t val, bool ack);
void uartCook2_sendLockTouch(bool state);
void uartCook2_sendCountDown(uint32_t val);
void uartCook2_resetCountDown(bool state);
void uartCook2_sendGetData();
void uartCook2_sendGetError();
 
 #endif /*__UART_COOK_2_H*/
 
 