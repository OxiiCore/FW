/**
 ******************************************************************************
 * @file    UartJig.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __UART_JIG_H
#define __UART_JIG_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/uart.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
#define MAX_FRAME_SEND_MCU      200

typedef struct 
{
	char buf[MAX_FRAME_SEND_MCU];
} bufSend_t;

/* Exported constants --------------------------------------------------------*/
static const int RX_BUF_SIZE = 512;

/* Exported macro ------------------------------------------------------------*/
#define UART_NUM_JIG      UART_NUM_0

#define JIG_RXD_PIN         (GPIO_NUM_36)
#define JIG_TXD_PIN         (GPIO_NUM_32)

#define UPPER_SPEC_CALIB        16000000
#define LOWER_SPEC_CALIB        8000000
#define TIME_CALIB              60000

#define TIME_OUT_IR             6000
#define TIME_OUT_CONFIG_WIFI    120000

/* Exported functions --------------------------------------------------------*/
void Uart_Jig_Release();
void Uart_Jig_Initialize();
void Uart_SendCmd(char *command);
void Uart_CreateReceiveTask();
void Uart_ProcessCmd(uint8_t *data_rcv, uint16_t length);
void Uart_SendVoiceCmd(int8_t cmdIndex);
void Uart_sendRightNow(char* buf);
void Uart_handleEndTestNG();
void Uart_handleEndTestOK();

}

#endif /*__UART_JIG_H*/