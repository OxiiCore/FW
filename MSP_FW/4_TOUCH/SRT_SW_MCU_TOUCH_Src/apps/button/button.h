/*
 * button.h
 *
 *  Created on: Jul 16, 2021
 *      Author: TranQuangThai
 *      Editor: NguyenTienHung
 */

#ifndef APPS_BUTTON_H_
#define APPS_BUTTON_H_
#include "stdint.h"
#include "stdbool.h"

#define HOLD_TIME1 1000
#define HOLD_TIME2 5000
#define HOLD_TIME3 15000
typedef enum
{
    BTN_STATE_RELEASE = 0,
    BTN_STATE_PRESS,
    BTN_STATE_HOLD1,
    BTN_STATE_HOLD2,
    BTN_STATE_HOLD3,
}BtnState_t;
typedef struct
{
    BtnState_t state;
    uint32_t timePress;
}BtnControl_t;
typedef enum
{
    BTN_ID_1 = 0,
    BTN_ID_2,
    BTN_ID_3,
    BTN_ID_4,
    BUTTON_NUM
} ButtonId_t;

typedef ButtonId_t btn_id_t;
void button_btnProcess();
void button_init();
void btn_setLockTouch(bool isLock);
bool btn_isLockTouch();
void btn_setUpLockTouch();
#endif /* APPS_BUTTON_H_ */
