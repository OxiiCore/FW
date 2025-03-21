/**
 ******************************************************************************
 * @file    control.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __APPS_CONTROL_H
#define __APPS_CONTROL_H

/* Includes ------------------------------------------------------------------*/
#include "stdbool.h"
#include "button.h"

/* Exported types ------------------------------------------------------------*/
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

typedef enum
{
    ALWAY_OFF,
    ALWAY_ON
} stateMode;

/* Exported macro ------------------------------------------------------------*/
#define BEGIN_ADR 0x1800
#define END_ADR 0x18FF

/* Exported functions ------------------------------------------------------- */
void checkInfoSwitch();
void Flash_setStateMode(uint8_t value);
void Flash_setStateSwitch(bool state, uint8_t btId, uint8_t adr);
void Flash_setStateLocktouch(bool state);
void control_task();
void control_checkControlRelay();
void control_turnRelay(relay_idx_t relayIdx, bool isOn);
void control_turnLedBtn(led_idx_t ledIdx, bool isOn);
void control_resetTimeZcd(void);
void control_buttonToggetSetRelay(btn_id_t btn);
void control_espSetSwitchState(uint8_t id, uint8_t state);  //id 1,2,3,4
void control_setNeedUpAllSwitch();
void control_initStateOutput();
// void control_setErrorBlink(bool ledIsOn, bool blueOn);
void control_callSwitch(bool state);

#endif /* __APPS_CONTROL_H */
