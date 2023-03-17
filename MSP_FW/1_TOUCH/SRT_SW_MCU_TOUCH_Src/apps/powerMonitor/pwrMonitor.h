/*
 * pwrMonitor.h
 *
 *  Created on: Sep 13, 2021
 *      Author: TranQuangThai
 *      Editor: NguyenTienHung
 */

#ifndef APPS_CONTROL_PWRMONITOR_H_
#define APPS_CONTROL_PWRMONITOR_H_
#include "stdint.h"
#define MAX_DAILY_PWR_SAVE 15
#define FLASH_ADDRESS_PWR_SAVE        0x1840    //
typedef struct
{
    uint8_t date;   //
    uint8_t month;
    uint8_t year;   //00-255 : 2000-2255
} mytime_t;

typedef struct
{
    mytime_t lastTimeNotUpdate;
    uint8_t numDailyNotUpdate;
    uint32_t pwrDaily[MAX_DAILY_PWR_SAVE];  //
    uint32_t pwrUnknowDate;                 //
} pwrMonitor_save_t;

void pwrMonitor_init();
void pwrMonitor_powerUpdateOk();
void pwrMonitor_savePower();
void pwrMonitor_calPowerConsume();
void pwrMonitor_updateTime(uint8_t date, uint8_t month, uint8_t year);
#endif /* APPS_CONTROL_PWRMONITOR_H_ */
