/**
 ******************************************************************************
 * @file    UartTouch.h
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/

#ifndef __UART_TOUCH_H
#define __UART_TOUCH_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/uart.h"
#include "hlw8012.h"

/* Exported types ------------------------------------------------------------*/
typedef enum 
{
    WIFI_STATE_TO_MCU_DISCONNECT = 0,
    WIFI_STATE_TO_MCU_CONNECT,
    WIFI_STATE_TO_MCU_CONFIG,
    WIFI_STATE_TO_MCU_CONFIG_CONNECT
} state_wifi_to_mcu;

typedef struct
{
    uint32_t pulse;
    uint32_t wh;
} infoGetPowerMcu;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define UART_NUM_VOICE  UART_NUM_1
#define DYNAMIC_PW_LEN  8
#define NUM_SOCKET      2

/* Exported functions ------------------------------------------------------- */
void UartTouch_Init();
void uartVoice_sendMcuInfo();
void uartVoice_sendMeassage(char* str);
void UART_requestBslPassword();
void uartVoice_sendLockTouch(uint8_t state);
void uartVoice_sendConfirmEnergy(uint8_t state);
void uartVoice_sendGetEnergy();
void uartVoice_needUpdateAllParam();
void uartVoice_resetAllStateSocket();

#endif /*__UART_TOUCH_H*/
