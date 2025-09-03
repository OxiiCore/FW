/**
 ******************************************************************************
 * @file    UartTouch.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __UART_TOUCH_H
#define __UART_TOUCH_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/uart.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
typedef struct
{
    uint32_t pulse = 0;
    uint32_t wh = 0;
} infoGetPowerMcu;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define UART_NUM_TOUCH      UART_NUM_2
#define NUM_SWITCH_TOUCH    (1)

/* Exported functions ------------------------------------------------------- */
void Uart_Touch_Initialize();
void uartTouch_sendMeassage(char* str);
void uartTouch_requestBslPassword();
void uartTouch_sendSwitchState(uint8_t id, uint8_t state, bool ack);
void uartTouch_sendCallSwitch(uint8_t state);
void uartTouch_sendLockTouch(uint8_t state);
void uartTouch_sendStateMode(uint8_t state);
void uartTouch_sendMspInfo();
void uartTouch_sendConfirmEnergy(uint8_t state);
void uartTouch_sendGetEnergy();
void uartTouch_needUpdateAllParam();
void uartTouch_sendAllSwitchState(uint8_t state);
void uartTouch_updateStateVoiceCmd();
bool uartTouch_sendStateSum(uint8_t value);
void uartTouch_updateStateTouch(uint8_t id, uint8_t state);
void uartTouch_updateStateSwitch(uint8_t id, uint8_t state);
void uartTouch_setStateLabel(uint8_t label);
void uartTouch_setStateGroup(uint16_t group, uint8_t value);
void uartTouch_checkStateConnectMulti(uint8_t id, uint8_t value);
void uartTouch_setStateConnectMulti(uint16_t key, uint8_t value);
void uartTouch_setStateConnectMasterSlave(uint16_t key, uint8_t value);
void uartTouch_resetAllStateSwitch();
void uartTouch_updateButtonSum(uint8_t value);

}

#endif /*__UART_TOUCH_H*/

