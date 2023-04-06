/*
 * flashHandle.h
 *
 *  Created on: April 5, 2023
 *      Author: Hung
 */

#ifndef APP_FLASH_HANDLE_H_
#define APP_FLASH_HANDLE_H_

#include "stdint.h"
#include "stdbool.h"

#define BEGIN_ADR 0x1800
#define END_ADR 0x18FF

typedef enum
{
    ALWAY_OFF,
    ALWAY_ON
} stateMode;

void checkInfoSwitch();
void Flash_setStateMode(uint8_t value);
void Flash_setStateSwitch(bool state, uint8_t btId, uint8_t adr);
void Flash_setStateLocktouch(bool state);

#endif /* APP_FLASH_HANDLE_H_ */
