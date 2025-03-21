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

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    ALWAY_OFF = 0,
    ALWAY_ON = 1,
    RECOVER_STATE = 2,
} mode_start_t;

typedef enum
{
    STT_RELAY_1 = 0,
    MAX_STT_RELAY,
} relay_number_t;

typedef enum
{
    RELAY_OFF = 0,
    RELAY_ON = 1,
} state_relay_t;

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

#define TOUCH_1             GPIO_NUM_26

/* Exported functions ------------------------------------------------------- */
void Touch_Initialize();
void Touch_sendSwitchState(uint8_t id, uint8_t state, bool ack);
void Touch_sendLockTouch(uint8_t state);
void Touch_resetAllStateSwitch();

void Touch_setRelay(uint8_t relay, uint8_t state);
void Touch_toggleRelay(uint8_t touch);
void Touch_process();

#endif /*__TOUCH_H*/

