/**
 ******************************************************************************
 * @file    espUart.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __APP_ESP_UART_H
#define __APP_ESP_UART_H

/* Includes ------------------------------------------------------------------*/
#include "stdint.h"
#include "stdbool.h"

/* Exported macro ------------------------------------------------------------*/
#define     MODEL_RA_VOICE_4_NUT_VER2 3
#define     MODEL_RA_VOICE_1_NUT_VER2 4

#define MAX_NUM_DATA 256

#define PRO_SWITCH "W_SWITCH"
#define PRO_LOCK_TOUCH "lock_touch"

/* Exported types ------------------------------------------------------------*/
typedef struct
{
    uint8_t Data[MAX_NUM_DATA];
    uint8_t Byte;
    uint8_t Index;
    uint8_t State;
    bool bUartDataWriting;
} buffer_t;

enum 
{
    WIFI_STATE_TO_MCU_DISCONNECT = 0,
    WIFI_STATE_TO_MCU_CONNECT,
    WIFI_STATE_TO_MCU_CONFIG,
    WIFI_STATE_TO_MCU_CONFIG_CONNECT
};

/* Exported functions ------------------------------------------------------- */
void espUart_sendResetToEsp();
void espUart_sendWifiConfigToEsp();
void espUart_sendSwitchState(uint8_t id, uint8_t state);
void espUart_sendLockTouch(uint8_t state);
void espUart_sendMeassage(char* str);
void espUart_ProcessFrame(uint8_t* data, uint16_t length);
void espUart_Task(void);

#endif /* __APP_ESP_UART_H */
