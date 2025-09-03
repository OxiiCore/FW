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
#define MODEL_RA_VOICE_4_NUT_VER_4       5      // Hình Vuông
#define MODEL_RA_VOICE_1_NUT_VER_4       6      // Hình Vuông

#define MAX_NUM_DATA                    256

/* Exported types ------------------------------------------------------------*/
typedef struct
{
    uint8_t Data[MAX_NUM_DATA];
    uint8_t Byte;
    uint8_t Index;
    uint8_t State;
    bool bUartDataWriting;
} buffer_t;

/* Exported functions ------------------------------------------------------- */
void espUart_sendResetToEsp();
void espUart_sendMeassage(char* str);
void espUart_ProcessFrame(uint8_t* data, uint16_t length);
void espUart_Task(void);

#endif /* __APP_ESP_UART_H */
