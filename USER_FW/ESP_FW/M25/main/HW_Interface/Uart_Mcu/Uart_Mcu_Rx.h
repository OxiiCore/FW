/**
 ******************************************************************************
 * @file    Uart_Mcu_Rx.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

 #ifndef __UART_MCU_RX_H
 #define __UART_MCU_RX_H
 
 /* Includes ------------------------------------------------------------------*/
 #include "Global.h"
 #include "driver/uart.h"
 
 /* Exported types ------------------------------------------------------------*/
 /* Exported constants --------------------------------------------------------*/
 /* Exported macro ------------------------------------------------------------*/
 #define UART_NUM_RX             UART_NUM_2
 
 /* Exported functions ------------------------------------------------------- */
 void Uart_Rx_Initialize();
 void uartRx_sendGetInfo();
 
 #endif /*__UART_MCU_RX_H*/
 
 