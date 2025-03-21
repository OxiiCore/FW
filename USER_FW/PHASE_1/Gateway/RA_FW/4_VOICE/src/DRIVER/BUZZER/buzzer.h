/**
 ******************************************************************************
 * @file    buzzer.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __DRIVER_BUZZER_H
#define __DRIVER_BUZZER_H

/* Includes ------------------------------------------------------------------*/
#include "stdint.h"
#include "stdbool.h"

/* Exported functions ------------------------------------------------------- */
void buzzer_init();
void buzzer_onTouch();
void buzzer_onSave();
void buzzer_taskOnTouch();
void buzzer_onRelease();
void buzzer_onInMs(uint16_t ms);
void buzzer_checkBuzzer();
void ledVoice_fade();
void ledVoice_setFade(bool isOn);

#endif /* __DRIVER_BUZZER_H */
