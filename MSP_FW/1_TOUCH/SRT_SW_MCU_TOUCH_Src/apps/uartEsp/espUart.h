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
#define MAX_NUM_DATA 256

#define MODEL_MSP_4_NUT     1
#define MODEL_MSP_1_NUT     2

#define PRO_CONTROL_PROPERTIES "CP"

#define PRO_SWITCH "W_SWITCH"
#define PRO_LOCK_TOUCH "lock_touch"
#define PRO_STATE_MODE "STATE_MODE"

#define PRO_CALL_SWITCH "locateSwitch"
#define PRO_BUTTON_TOUCH "BT_TOUCH"
#define PRO_ERR_BLINK "W_ERR_BLINK"

#define PRO_ENERGY "f_pwrSwitch"
#define PRO_ENERGY_CONFIRM "f_pwrCfSwitch"
#define PRO_GET_ENERGY "GET_ENERGY"
#define PRO_INFO_THRESHOLD "INFO_THRESHOLD"
#define PRO_SET_THRESHOLD "SET_THRESHOLD"

#define PRO_MCU_INFO "MCU2_INFO"
#define PRO_GET_IO "GET_IO"
#define PRO_WIFI_STATE "WIFI_STATE"
#define PRO_BSL_PASSWORD "BSL_PW"
#define PRO_MCU_RESET "MCU2_RESET"
#define PRO_WIFI_CONFIG "Wifi_conf"

#define GPIO_PORT_UCA0TXD       GPIO_PORT_P2
#define GPIO_PIN_UCA0TXD        GPIO_PIN0
#define GPIO_FUNCTION_UCA0TXD   GPIO_PRIMARY_MODULE_FUNCTION
#define GPIO_PORT_UCA0RXD       GPIO_PORT_P2
#define GPIO_PIN_UCA0RXD        GPIO_PIN1
#define GPIO_FUNCTION_UCA0RXD   GPIO_PRIMARY_MODULE_FUNCTION

/* Exported types ------------------------------------------------------------*/
typedef struct
{
    uint8_t Data[MAX_NUM_DATA];
    uint8_t Byte;
    uint8_t Index;
    uint8_t State;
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
void espUart_sendLocateSwitch(uint8_t id, uint8_t state);
void espUart_sendButtonTouch(uint8_t id, uint8_t state);
void espUart_sendLockTouch(uint8_t state);
void espUart_sendStateMode(uint8_t state);
void espUart_sendInfoThreshold(uint8_t state, uint32_t info_threshold);
void espUart_sendEnergyRaw(uint32_t pulse_cnt);
void espUart_sendMeassage(char* str);
void espUart_ProcessFrame(uint8_t* data, uint16_t length);
void espUart_Task(void);
void espUart_Init(void);

#endif /* __APP_ESP_UART_H */
