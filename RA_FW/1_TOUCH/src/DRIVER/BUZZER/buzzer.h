/*
 * buzzer.h
 *
 *  Created on: Jun 25, 2021
 *      Author: TranQuangThai
 */

#ifndef APPS_USERGPIO_BUZZER_H_
#define APPS_USERGPIO_BUZZER_H_

#include "stdint.h"
#include "stdbool.h"
void buzzer_init();
void buzzer_onTouch();
void buzzer_onSave();
void buzzer_taskOnTouch();
void buzzer_onRelease();
void buzzer_onInMs(uint16_t ms);
void buzzer_checkBuzzer();
void ledVoice_fade();
void ledVoice_setFade(bool isOn);
#endif /* APPS_USERGPIO_BUZZER_H_ */
