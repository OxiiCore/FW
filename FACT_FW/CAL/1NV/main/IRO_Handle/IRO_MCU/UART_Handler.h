#ifndef UART_HANDLER_
#define UART_HANDLER_

#include "Global.h"
#include "driver/uart.h"
#include "soc/uart_struct.h"
#include "string.h"
#include "cJSON.h"
extern "C" {
static const int RX_BUF_SIZE = 512;

//se chuyen sang chi giao tiep jig

#define RXD_PIN (GPIO_NUM_25)
#define TXD_PIN (GPIO_NUM_26)

#define MAX_FRAME_SEND_MCU 200

#define UPPER_SPEC_CALIB 16000000
#define LOWER_SPEC_CALIB 8000000
#define TIME_CALIB 600000

typedef struct 
{
	char buf[MAX_FRAME_SEND_MCU];
} bufSend_t;

void UART_releaseUart();
void UART_Init(void);
void UART_SendCmd(char *command);
void UART_CreateReceiveTask();
void UART_ProcessCmd(uint8_t *data_rcv, uint16_t length);
void UART_needUpdateAllParam();
void UART_sendToQueueToSend(char* buf);
void UART_SendVoiceCmd(uint16_t cmdIndex);
void UART_sendRightNow(char* buf);
void UART_handleEndTestNG();
void UART_handleEndTestOK();

}
#endif