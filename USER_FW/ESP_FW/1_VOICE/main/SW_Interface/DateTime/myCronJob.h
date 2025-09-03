/**
 ******************************************************************************
 * @file    myCronJob.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __MY_CRONJOB_H
#define __MY_CRONJOB_H

/* Includes ------------------------------------------------------------------*/
#include "stdint.h"
#include "cJSON.h"
#include "stdbool.h"
#include "Global.h"
#include "timeCheck.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define MAX_LEN_CHAR_JOB 30

#if ((MODEL_VER_NUMBER == MODEL_VER_4_VOICE_4_TOUCH_SQUARE) || (MODEL_VER_NUMBER == MODEL_VER_4_NO_VOICE_4_TOUCH_SQUARE))
    #define NUM_CMD_ARRAY 4
#elif ((MODEL_VER_NUMBER == MODEL_VER_4_VOICE_1_TOUCH_SQUARE) || (MODEL_VER_NUMBER == MODEL_VER_4_NO_VOICE_1_TOUCH_SQUARE))
	#define NUM_CMD_ARRAY 1
#endif

/* Exported functions ------------------------------------------------------- */ 
void Schedule_Initialize();
void myCronJob_resetSeconds();
void myCronJobBleMesh_resetNoRepeat();
bool myCronJob_checkSchNoRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_checkAlwayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_checkWeekDayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_findWeekday(char *timeWday, uint8_t day);
void myCronJob_reportJobCurrent(int job_idx);
void myCronJob_reportJobCountDownCurrent(int job_idx);
void myCronJob_reportAllJob();
void myCronJob_reportAllJobCountDown();
void myCronJob_logMyJobs();
void myCronJob_logJobCountDown();
bool myCronJob_getJobCallback(cJSON* jobObject);
void myCronJob_getJobCallbackBleMesh(cJSON* jobObject);
bool myCronJob_countDownCallback(cJSON* jobObject);
void myCronJob_creatTaskScheduleBleMesh();
void myCronJob_reportStatusConfigSchedule(uint8_t act, uint8_t index, uint8_t status);
void myCronJob_resetPower();
void myCronJob_sendDataPowerDaily();
bool myCronJob_savePowerHourNoConfirm(char* time, uint32_t power);
bool myCronJob_savePowerDayNoConfirm(char* time, uint32_t power);
bool myCronJob_resetPowerDailyInStore();

}

#endif /*__MY_CRONJOB_H*/
