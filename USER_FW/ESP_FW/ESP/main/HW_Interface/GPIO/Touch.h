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
#include "driver/gpio.h"
#include "OutputControl.h"

extern "C" {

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
    STT_RELAY_2 = 1,
    STT_RELAY_3 = 2,
    STT_RELAY_4 = 3,
    MAX_STT_RELAY = 4,  // Hỗ trợ tối đa 4 relay
} relay_number_t;

typedef enum
{
    RELAY_OFF = 0,
    RELAY_ON = 1,
} state_relay_t;

// RELAY_CTL được định nghĩa trong OutputControl.h (GPIO_NUM_12)
// relay_control_t không cần thiết vì đã có RELAY_CTL từ OutputControl.h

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
#define HOLD_TIME           (5000)  // 5 giây để hard reset

// GPIO pin definitions theo sơ đồ nguyên lý:
// SEN1_OUT (từ IC AM01B touch controller) → ESP_IO26
// Có thể mở rộng thêm TOUCH_2, TOUCH_3, TOUCH_4
#define TOUCH_1             GPIO_NUM_26  // SEN1_OUT từ touch controller AM01B

/* Exported functions ------------------------------------------------------- */
void Touch_Initialize();
void Touch_process();

void Touch_setRelay(uint8_t relay, uint8_t state);
void Touch_toggleRelay(uint8_t touch);

// Các hàm callback để tích hợp với hệ thống
void Touch_sendSwitchState(uint8_t id, uint8_t state, bool ack);
void Touch_sendLockTouch(uint8_t state);
void Touch_sendStateMode(uint8_t state);
void Touch_resetAllStateSwitch();

// Getter functions
bool Touch_getSwitchState(uint8_t relay_id);
uint8_t Touch_getStateMode();

}

#endif /*__TOUCH_H*/

