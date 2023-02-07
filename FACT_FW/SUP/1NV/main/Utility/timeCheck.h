
#ifndef APPS_TIMER_TIMECHECK_H_
#define APPS_TIMER_TIMECHECK_H_

#include "Global.h"

extern "C" {

#define NAME_BEGIN_ACTIVE_DEVICE "begin_act"
#define NAME_END_ACTIVE_DEVICE "end_act"
#define NAME_WAIT_TIME_ACTIVE "wait_act"
#define NAME_SAVE_TIME_ACTIVE "time_act"
#define KEY_ACTIVE_DEVICE "act_dev"

typedef struct 
{
	uint8_t second;
	uint8_t minute;
	uint32_t hour;
} infoDataActiveDevice_t;

uint32_t elapsedTime(uint32_t newTime,uint32_t oldTime);
bool timeIsAfter(uint32_t newTime,uint32_t oldTime);
void timerIrTestFactoryStart();
void timerIrTestFactoryStop();
void timerActiveDeviceStart();
void timerActiveDeviceStop();
void timerIrSendCmdStart();
void timerIrSendCmdStop();
void timerBleBlinkLedStart();
void timerBleBlinkLedStop();
void activeDevice(void* arg);
void updateInfoActiveDevice();
void Flash_loadDataActiveDevice();
void Flash_saveBeginActive();
void Flash_saveEndActived();
void Flash_saveWaitTimeActive();
void Flash_saveTimeActived();
void irCountTimeSendCmd(void* arg);
bool checIrSendCommand();

}

#endif /* APPS_TIMER_TIMECHECK_H_ */
