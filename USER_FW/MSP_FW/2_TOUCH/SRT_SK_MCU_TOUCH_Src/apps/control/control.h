/**
 ******************************************************************************
 * @file    control.h
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/

#ifndef __APPS_CONTROL_H
#define __APPS_CONTROL_H

/* Includes ------------------------------------------------------------------*/
#include "stdbool.h"
#include "button.h"

/* Exported types ------------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define BEGIN_ADR   0x1800
#define END_ADR     0x18FF

/* Exported functions ------------------------------------------------------- */
void checkInfoSocket();
void Flash_setStateLocktouch(bool state);
void control_updateSocketToEsp();
void control_task();

#endif /* __APPS_CONTROL_H */
