/**
 ******************************************************************************
 * @file    Touch.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __TOUCH_H
#define __TOUCH_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    SOCKET_1 = 1,
    SOCKET_2 = 2,
    SOCKET_MAX,
} socket_id_t;

typedef enum
{
    BT_STATE_RELEASE = 0,
    BT_STATE_PRESS,
    BT_STATE_HOLD,
} button_state_t;

typedef struct
{
    button_state_t state;
    uint32_t time_press;
} button_control_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define HOLD_TIME           (5000)

#define TOUCH_1             GPIO_NUM_14
#define TOUCH_2             GPIO_NUM_27

/* Exported functions ------------------------------------------------------- */
void Touch_Initialize();
void Touch_sendSocketState(uint8_t id, uint8_t state, bool ack);
void Touch_sendLockTouch(uint8_t state);
void Touch_sendStateMode(uint8_t state);
void Touch_sendAllSocketState(uint8_t state);
bool Touch_setStateSum(uint8_t value);
void Touch_resetAllStateSocket();
void Touch_updateButtonSum(uint8_t value);

void Touch_setRelay(uint8_t relay, uint8_t state);
void Touch_toggleRelay(uint8_t touch);
void Touch_setSocket(uint8_t socket, uint8_t state);
void Touch_process();

}

#endif /*__TOUCH_H*/

