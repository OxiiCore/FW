/**
 ******************************************************************************
 * @file    Smarthome_HT_Gateway_W\main\template\header_file.h
 * @author  Makipos Co.,LTD.
 * @version 1.0
 * @date    Sep 25, 2017
 * @brief   
 * @history
 ******************************************************************************/


#ifndef __UART_VOICE_H
#define __UART_VOICE_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/uart.h"

extern "C" {
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define UART_NUM_VOICE UART_NUM_1

#define DYNAMIC_PW_LEN  8

#define NAMESPACE_DATA_POWER "data_power"
#define KEY_DATA_POWER "power_mcu"

/* Exported types ------------------------------------------------------------*/
enum {
    WIFI_STATE_TO_MCU_DISCONNECT = 0,
    WIFI_STATE_TO_MCU_CONNECT,
    WIFI_STATE_TO_MCU_CONFIG,
    WIFI_STATE_TO_MCU_CONFIG_CONNECT
};

typedef struct
{
    uint32_t pulse = 0;
    uint32_t wh = 0;
}infoGetPowerMcu;

/* Exported functions ------------------------------------------------------- */
void UartVoice_Init();
void UartVoice_updateFirmVer();
void uartVoice_sendWifiState();
void uartVoice_sendTestEn();
void uartVoice_sendRaInfo();
void uartVoice_sendMeassage(char* str);
void UART_requestBslPassword();
void uartVoice_sendSwitchState(uint8_t id, uint8_t state);
void uartVoice_sendCallSwitch(uint8_t id, uint8_t state);
void uartVoice_sendLockTouch(uint8_t state);
void uartVoice_sendStateMode(uint8_t state);
void uartVoice_sendBlinkError(uint8_t state, uint8_t blueOn);
void uartVoice_sendConfirmEnergy(uint8_t state);
void uartVoice_sendGetEnergy();
void uartVoice_needUpdateAllParam();
void uartVoice_sendToggleSwitchState(uint8_t id);
void uartVoice_sendAllSwitchState(uint8_t state);
}
#endif /* __UART_VOICE_H */

