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
uint8_t write_stateSwitch[BUTTON_NUM] = {0,0,0,0};
uint8_t write_stateLocktouch = 0;
uint8_t *read_modeSwitch = BEGIN_ADR;
uint8_t *read_stateSwitch[BUTTON_NUM] = {BEGIN_ADR + 2,BEGIN_ADR + 4,BEGIN_ADR + 6,BEGIN_ADR + 8};
uint8_t *read_stateLocktouch = BEGIN_ADR + 10;

void checkInfoSwitch()
{
    uint8_t i, j;
    mode_switch = *read_modeSwitch;
    if (mode_switch > 2)
    {
        Flash_setStateMode(2);
        for (i = 0; i < BUTTON_NUM; i++)
        {
            Flash_setStateSwitch(false, i, i*2 + 2);
        }
        Flash_setStateLocktouch(false);
    }

    switch (mode_switch)
    {
        case ALWAY_OFF:
            for (j = 0; j < BUTTON_NUM; j++)
            {
                control_espSetSwitchState(j + 1, 0);
            }
            break;
        case ALWAY_ON:
            for (j = 0; j < BUTTON_NUM; j++)
            {
                control_espSetSwitchState(j + 1, 1);
            }
            break;
        default:
            for (j = 0; j < BUTTON_NUM; j++)
            {
                control_espSetSwitchState(j + 1, *read_stateSwitch[j]);
            }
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

void Flash_setStateSwitch(bool state, uint8_t btId, uint8_t adr)
{
    write_stateSwitch[btId] = (uint8_t)state;
    FRAMCtl_write8(&write_stateSwitch[btId], BEGIN_ADR + adr, sizeof(write_stateSwitch[btId]));
}

void Flash_setStateLocktouch(bool state)
{
    write_stateLocktouch = (uint8_t)state;
    FRAMCtl_write8(&write_stateLocktouch, BEGIN_ADR + 10, sizeof(write_stateLocktouch));
}

