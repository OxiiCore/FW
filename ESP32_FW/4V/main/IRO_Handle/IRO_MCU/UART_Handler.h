/**
 ******************************************************************************
 * @file    UART_Handler.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __UART_HANDLER_H
#define __UART_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/uart.h"
#include "soc/uart_struct.h"
#include "string.h"
#include "cJSON.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
#define MAX_FRAME_SEND_MCU 200
typedef struct 
{
	char buf[MAX_FRAME_SEND_MCU];
} bufSend_t;

/* Exported constants --------------------------------------------------------*/
static const int RX_BUF_SIZE = 512;

/* Exported macro ------------------------------------------------------------*/
#define RXD_PIN (GPIO_NUM_25)
#define TXD_PIN (GPIO_NUM_26)

/* Exported functions --------------------------------------------------------*/
void UART_releaseUart();
void UART_Init(void);
void UART_SendCmd(char *command);
void UART_CreateReceiveTask();
void UART_ProcessCmd(uint8_t *data_rcv, uint16_t length);
void UART_needUpdateAllParam();
void UART_sendToQueueToSend(char* buf);
void UART_SendVoiceCmd(uint16_t cmdIndex);
void UART_sendRightNow(char* buf);

}

#endif /*__UART_HANDLER_H*/