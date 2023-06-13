/**
 ******************************************************************************
 * @file    hlw8012.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __APPS_HLW8012_H
#define __APPS_HLW8012_H

/* Includes ------------------------------------------------------------------*/
#include "stdint.h"
#include "stdbool.h"

/* Exported macro ------------------------------------------------------------*/
#define THRESHOLD_ADR 0x1820

#define UPPER_THRESHOLD 2
#define LOWER_THRESHOLD 3

// Internal voltage reference value
// #define V_REF               2.43

// The factor of a 1mOhm resistor
// as per recomended circuit in datasheet
// A 1mOhm resistor allows a ~30A max measurement
// #define R_CURRENT           0.001

// This is the factor of a voltage divider of 6x 470K upstream and 1k downstream
// as per recomended circuit in datasheet
// #define R_VOLTAGE           2821

// Frequency of the HLW8012 internal clock
// #define F_OSC               3579000

/* 
 Maximum pulse with in microseconds
 If longer than this pulse width is reset to 0
 This value is purely experimental.
 Higher values allow for a better precission but reduce sampling rate and response speed to change
 Lower values increase sampling rate but reduce precission
 Values below 0.5s are not recommended since current and voltage output will have no time to stabilise
*/
// #define PULSE_TIMEOUT       2000000

/* Exported functions ------------------------------------------------------- */
void hlw8012_initPin();
uint32_t hlw8012_getEnergy_pulseCnt();
void hlw8012_resetEnergy();
void Flash_setStateThreshold(bool state);
void Flash_setThreshold(uint32_t value);
void hlw8012_task();

#endif /* __APPS_HLW8012_H */
