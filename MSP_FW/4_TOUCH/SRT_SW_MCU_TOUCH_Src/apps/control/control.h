/*
 * control.h
 *
 *  Created on: Apr 21, 2022
 *      Author: tranq
 *      Editor: NguyenTienHung
 */

#ifndef APP_CONTROL_SWITCH_CONTROL_H_
#define APP_CONTROL_SWITCH_CONTROL_H_
#include "stdbool.h"
#include "button.h"
typedef enum
{
    RELAY_IDX_1 = 0,
    RELAY_IDX_2,
    RELAY_IDX_3,
    RELAY_IDX_4,
    RELAY_IDX_NUM
} relay_idx_t;

typedef enum
{
    LED_IDX_1 = 0,
    LED_IDX_2,
    LED_IDX_3,
    LED_IDX_4,
    LED_IDX_NUM
} led_idx_t;
void control_task();
void control_checkControlRelay();
void control_turnRelay(relay_idx_t relayIdx, bool isOn);
void control_turnLedBtn(led_idx_t ledIdx, bool isOn);
void control_resetTimeZcd(void);
void control_buttonToggetSetRelay(btn_id_t btn);
void control_espSetSwitchState(uint8_t id, uint8_t state);  //id 1,2,3,4
void control_setNeedUpAllSwitch();
void control_initStateOutput();
void control_setErrorBlink(bool ledIsOn, bool blueOn);
void control_callSwitchFromEsp();
#endif /* APP_CONTROL_SWITCH_CONTROL_H_ */
