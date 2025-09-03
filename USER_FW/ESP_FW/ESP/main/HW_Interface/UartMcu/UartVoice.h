/**
 ******************************************************************************
 * @file    UartVoice.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __UART_VOICE_H
#define __UART_VOICE_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/uart.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define UART_NUM_VOICE      UART_NUM_1

/* Exported functions ------------------------------------------------------- */
void Uart_Voice_Initialize();
void uartVoice_sendRaInfo();
void uartVoice_sendMeassage(char* str);

}

#endif /*__UART_VOICE_H*/

