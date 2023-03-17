/*
 * pwrMonitor.c
 *
 *  Created on: Sep 13, 2021
 *      Author: TranQuangThai
 *      Editor: NguyenTienHung
 */
#include "pwrMonitor.h"
#include "stdbool.h"
#include "framctl.h"
#include "string.h"
#include "hlw8012.h"
pwrMonitor_save_t pwrMonitor = {
                                .lastTimeNotUpdate = {
                                       0,0,0
                                },
                                .numDailyNotUpdate = 0,
                                .pwrDaily = {0},
                                .pwrUnknowDate = 0
};
extern uint32_t g_sysTime;
bool isHadTime = false;
extern bool needSendPwrMonitor; //send to esp to update

void pwrMonitor_init()
{
    pwrMonitor_save_t pwrGet;
    //get all param in flash
    memcpy((uint8_t*)&pwrGet,(uint8_t*)(FLASH_ADDRESS_PWR_SAVE),sizeof(pwrMonitor_save_t));
    if(pwrGet.lastTimeNotUpdate.date == 0xFF)
    {
        FRAMCtl_write8((uint8_t*)&pwrMonitor, (uint8_t*)(FLASH_ADDRESS_PWR_SAVE), sizeof(pwrMonitor_save_t));
    }
    else
    {
        pwrMonitor = pwrGet;
    }
}
//return -1 coi nhu qua so ngay
int pwrMonitor_getDeltaDate(mytime_t newDate, mytime_t oldDate)
{
    if(newDate.year == oldDate.year)
    {
        if(newDate.month == oldDate.month)
        {
            return newDate.date - oldDate.date;
        }
        else if(newDate.month == oldDate.month+1)        //chi tinh cach 1 thang thoi
        {
            if(oldDate.month == 2)
            {
                if(oldDate.year%4 == 0)
                {
                    return (newDate.date + 29 - oldDate.date);
                }
                else
                {
                    return (newDate.date + 28 - oldDate.date);
                }
            }
            else if(oldDate.month == 4 || oldDate.month == 6 || oldDate.month == 9 || oldDate.month == 11)
            {
                return (newDate.date + 30 - oldDate.date);
            }
            else
            {
                return (newDate.date + 31 - oldDate.date);
            }
        }
        else return -1;
    }
    else  if(newDate.year == oldDate.year + 1)
    {
        if(newDate.month == 1 && oldDate.month == 12)
        {
            return (newDate.date + 31 - oldDate.date);
        }
        else return -1;
    }
    else return -1;
}

void pwrMonitor_updateTime(uint8_t date, uint8_t month, uint8_t year)
{
    mytime_t mytime;
    mytime.date = date; mytime.month = month; mytime.year = year;

    uint8_t i = 0;
    if(pwrMonitor.numDailyNotUpdate < MAX_DAILY_PWR_SAVE)
    {
        for(i = pwrMonitor.numDailyNotUpdate; i < MAX_DAILY_PWR_SAVE; i++)
        {
            pwrMonitor.pwrDaily[i] = 0;
        }
    }

    //check voi delta currentTime va firsTime
    int deltaDate = pwrMonitor_getDeltaDate(mytime, pwrMonitor.lastTimeNotUpdate);
    if(deltaDate == 0)
    {
        if(pwrMonitor.numDailyNotUpdate == 0)
        {
            pwrMonitor.numDailyNotUpdate = 1;
        }
    }
    else if(deltaDate < 0 || deltaDate > MAX_DAILY_PWR_SAVE)
    {
        pwrMonitor.numDailyNotUpdate = 1;       //reset het, coi nhu tat ca pwr truoc do cong vao ngay dau tien
    }
    else
    {
        pwrMonitor.numDailyNotUpdate += (uint8_t)deltaDate;
    }
    if(pwrMonitor.numDailyNotUpdate > 0)
    {
        if(pwrMonitor.numDailyNotUpdate > MAX_DAILY_PWR_SAVE)       //truong hop luu qua MAX_DAILY_PWR_SAVE ngay thi bo di nhung ngay dau tien, lay MAX_DAILY_PWR_SAVE ngay gan nhat
        {
            uint8_t numDateRemove = pwrMonitor.numDailyNotUpdate - MAX_DAILY_PWR_SAVE;
            pwrMonitor.numDailyNotUpdate = MAX_DAILY_PWR_SAVE;
            uint32_t buftem[MAX_DAILY_PWR_SAVE];
            memset((uint8_t*)&buftem[0],0,MAX_DAILY_PWR_SAVE*4);
            memcpy((uint8_t*)&buftem[0], (uint8_t*)&(pwrMonitor.pwrDaily[0]) + numDateRemove*4, (MAX_DAILY_PWR_SAVE - numDateRemove)*4);
            memcpy((uint8_t*)&(pwrMonitor.pwrDaily[0]), (uint8_t*)&buftem[0], MAX_DAILY_PWR_SAVE*4);
        }
        pwrMonitor.pwrDaily[pwrMonitor.numDailyNotUpdate-1] += pwrMonitor.pwrUnknowDate; //cong pwr chua ro vao ngay hom nay
    }

    pwrMonitor.lastTimeNotUpdate = mytime;
    pwrMonitor.pwrUnknowDate = 0;
    FRAMCtl_write8((uint8_t*)&pwrMonitor, (uint8_t*)(FLASH_ADDRESS_PWR_SAVE), sizeof(pwrMonitor_save_t));
    isHadTime = true;
    needSendPwrMonitor = true;
}



void pwrMonitor_powerUpdateOk()
{
    uint32_t pwrCurrently = pwrMonitor.pwrDaily[pwrMonitor.numDailyNotUpdate-1];
    pwrMonitor.pwrDaily[0] = pwrCurrently;
    pwrMonitor.numDailyNotUpdate = 1;   //khong xoa ngay hom nay

    FRAMCtl_write8((uint8_t*)&pwrMonitor, (uint8_t*)(FLASH_ADDRESS_PWR_SAVE), sizeof(pwrMonitor_save_t));
}

extern bool g_ioTestEn;
uint32_t timeStartSaveEnergy = 0;
void pwrMonitor_calPowerConsume()
{
    if(g_ioTestEn)
    {
        return;
    }

    if((uint32_t)(g_sysTime - timeStartSaveEnergy) > 3600000)   //1 tieng luu 1 lan
    {
        timeStartSaveEnergy = g_sysTime;
        uint32_t energyWh = hlw8012_getEnergy_Ws()/3600;
        pwrMonitor.pwrUnknowDate += energyWh;
        hlw8012_resetEnergy();
        FRAMCtl_write8((uint8_t*)&pwrMonitor, (uint8_t*)(FLASH_ADDRESS_PWR_SAVE), sizeof(pwrMonitor_save_t));
    }
}
void pwrMonitor_savePower()
{
    timeStartSaveEnergy = g_sysTime;
    uint32_t energyWh = hlw8012_getEnergy_Ws()/3600;
    pwrMonitor.pwrUnknowDate += energyWh;
    hlw8012_resetEnergy();
    FRAMCtl_write8((uint8_t*)&pwrMonitor, (uint8_t*)(FLASH_ADDRESS_PWR_SAVE), sizeof(pwrMonitor_save_t));
}
