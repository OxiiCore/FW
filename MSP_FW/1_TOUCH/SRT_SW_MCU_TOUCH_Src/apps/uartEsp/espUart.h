/*
 * espUart.h
 *
 *  Created on: Feb 23, 2022
 *      Author: tranq
 *      Editor: NguyenTienHung
 */

#ifndef APP_ESP_UART_ESPUART_H_
#define APP_ESP_UART_ESPUART_H_

#include "stdint.h"
#include "stdbool.h"

#define MAX_NUM_DATA 256

#define     MODEL_MSP_4_NUT      1
#define     MODEL_MSP_1_NUT      2

#define PRO_SWITCH "W_SWITCH"
#define PRO_LOCK_TOUCH "lock_touch"
#define PRO_ENERGY "f_pwrSwitch"
#define PRO_ENERGY_CONFIRM "f_pwrCfSwitch"
#define PRO_CALL_SWITCH "locateSwitch"
#define PRO_STATE_MODE "STATE_MODE"

#define PRO_BUTTON_TOUCH "BT_TOUCH"

#define PRO_ERR_BLINK "W_ERR_BLINK"

#define PRO_GET_ENERGY "GET_ENERGY"

#define GPIO_PORT_UCA0TXD       GPIO_PORT_P2
#define GPIO_PIN_UCA0TXD        GPIO_PIN0
#define GPIO_FUNCTION_UCA0TXD   GPIO_PRIMARY_MODULE_FUNCTION
#define GPIO_PORT_UCA0RXD       GPIO_PORT_P2
#define GPIO_PIN_UCA0RXD        GPIO_PIN1
#define GPIO_FUNCTION_UCA0RXD   GPIO_PRIMARY_MODULE_FUNCTION

typedef struct
{
    uint8_t Data[MAX_NUM_DATA];
    uint8_t Byte;
    uint8_t Index;
    uint8_t State;
} buffer_t;

enum {
    WIFI_STATE_TO_MCU_DISCONNECT = 0,
    WIFI_STATE_TO_MCU_CONNECT,
    WIFI_STATE_TO_MCU_CONFIG,
    WIFI_STATE_TO_MCU_CONFIG_CONNECT
};
void espUart_sendResetToEsp();
void espUart_sendWifiConfigToEsp();
void espUart_sendHardResetToEsp();
void espUart_sendSwitchState(uint8_t id, uint8_t state);
void espUart_sendLocateSwitch(uint8_t id, uint8_t state);
void espUart_sendButtonTouch(uint8_t id, uint8_t state);
void espUart_sendLockTouch(uint8_t state);
void espUart_sendStateMode(uint8_t state);
void espUart_sendEnergy(uint32_t wh);
void espUart_sendEnergyRaw(uint32_t pulse_cnt);
void espUart_sendMeassage(char* str);
void espUart_ProcessFrame(uint8_t* data, uint16_t length);
void espUart_Task(void);
void espUart_Init(void);
#endif /* APP_ESP_UART_ESPUART_H_ */
