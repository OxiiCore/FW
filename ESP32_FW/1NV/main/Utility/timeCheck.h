/**
 ******************************************************************************
 * @file    timeCheck.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __TIME_CHECK_H
#define __TIME_CHECK_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include <time.h>
#include <sys/time.h>

extern "C" {

/* Exported types ------------------------------------------------------------*/
#define MAX_SCHEDULE_SETTING 10
#define MIN_CHAR_IN_TIME 3
#define MAX_CHAR_IN_TIME 12
#define MAX_SCH_IN_ONE_TIME 4

typedef struct 
{
	uint8_t second;
	uint8_t minute;
	uint32_t hour;
} infoDataActiveDevice_t;

typedef struct 
{
	uint8_t id;
	uint8_t state;
} listId_t;

typedef struct 
{
	uint8_t second;
	uint8_t minute;
	uint8_t hour;
	char dayOfMonth[MIN_CHAR_IN_TIME];
	char month[MIN_CHAR_IN_TIME];
	char dayOfWeek[MAX_CHAR_IN_TIME];
	uint8_t stateActive;
	uint8_t numCommand;
	listId_t myListId[MAX_SCH_IN_ONE_TIME];
} timeSetting_t;

typedef struct 
{
	uint8_t totalJob;
	timeSetting_t myTimeSetting[MAX_SCHEDULE_SETTING];
} schedule_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define NAME_BEGIN_ACTIVE_DEVICE 	"begin_act"
#define NAME_END_ACTIVE_DEVICE 		"end_act"
#define NAME_WAIT_TIME_ACTIVE 		"wait_act"
#define NAME_SAVE_TIME_ACTIVE 		"time_act"
#define KEY_ACTIVE_DEVICE 			"act_dev"

/* Exported functions ------------------------------------------------------- */
void timerIrTestFactoryStart();
void timerIrTestFactoryStop();
void timerActiveDeviceStart();
void timerActiveDeviceStop();
void myScheduleStart();
void myScheduleStop();
void activeDevice(void* arg);
void mySheduleExecute(void* arg);
void Flash_loadDataActiveDevice();
bool Flash_saveBeginActive();
bool Flash_saveEndActived();
bool Flash_saveWaitTimeActive();
bool Flash_saveTimeActived();

uint32_t elapsedTime(uint32_t newTime,uint32_t oldTime);
bool timeIsAfter(uint32_t newTime,uint32_t oldTime);
void updateInfoActiveDevice();
void setStatePowerDaily(bool state);

}

#endif /* __TIME_CHECK_H */
