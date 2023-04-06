/*
 * flashHandle.c
 *
 *  Created on: April 5, 2023
 *      Author: Hung
 */

#include "flashHande.h"
#include "control.h"
#include "button.h"
#include "framctl.h"
#include "espUart.h"

extern bool touchIsLock;
uint8_t mode_switch = 0;
uint8_t write_stateSwitch[BUTTON_NUM] = {0};
uint8_t write_stateLocktouch = 0;
uint8_t *read_modeSwitch = BEGIN_ADR;
uint8_t *read_stateSwitch = BEGIN_ADR + 2;
uint8_t *read_stateLocktouch = BEGIN_ADR + 4;

void checkInfoSwitch()
{
    mode_switch = *read_modeSwitch;
    if (mode_switch > 2)
    {
        Flash_setStateMode(2);
        Flash_setStateSwitch(false);
        Flash_setStateLocktouch(false);
    }

    switch (mode_switch)
    {
        case ALWAY_OFF:
            control_espSetSwitchState(1, 0);
            break;
        case ALWAY_ON:
            control_espSetSwitchState(1, 1);
            break;
        default:
            control_espSetSwitchState(1, *read_stateSwitch);
            touchIsLock = (bool)*read_stateLocktouch;
            break;
    }
}

void Flash_setStateMode(uint8_t value)
{
    mode_switch = value;
    FRAMCtl_write8(&mode_switch, BEGIN_ADR, sizeof(mode_switch));
    espUart_sendStateMode(mode_switch);
}

void Flash_setStateSwitch(bool state)
{
    write_stateSwitch[BTN_ID_1] = (uint8_t)state;
    FRAMCtl_write8(&write_stateSwitch[BTN_ID_1], BEGIN_ADR + 2, sizeof(write_stateSwitch));
}

void Flash_setStateLocktouch(bool state)
{
    write_stateLocktouch = (uint8_t)state;
    FRAMCtl_write8(&write_stateLocktouch, BEGIN_ADR + 4, sizeof(write_stateLocktouch));
}

