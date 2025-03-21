/**
 ******************************************************************************
 * @file    hlw8012.h
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/

#ifndef __APPS_HLW8012_H
#define __APPS_HLW8012_H

/* Includes ------------------------------------------------------------------*/
#include "stdint.h"
#include "stdbool.h"

/* Exported macro ------------------------------------------------------------*/
#define THRESHOLD_ADR       0x1820

#define UPPER_THRESHOLD     2
#define LOWER_THRESHOLD     3

/* Exported functions ------------------------------------------------------- */
void hlw8012_initPin();
uint32_t hlw8012_getEnergy_pulseCnt();
void hlw8012_resetEnergy();
void Flash_setStateThreshold(bool state);
void Flash_setThreshold(uint32_t value);
void hlw8012_task();

#endif /* __APPS_HLW8012_H */
