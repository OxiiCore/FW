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

extern "C" {

/* Exported types ------------------------------------------------------------*/
#define MAX_NUM_CRONJOB 10
#define MAX_LEN_CHAR_JOB 30
#define MAX_CMD_IN_ONE_JOB 4

#define MAX_POWER_DAILY_HOUR 12
#define MAX_POWER_DAILY_DAY 3

typedef struct 
{
    uint8_t lid;
    uint8_t state;
} one_cmd_t;

typedef struct 
{
    uint8_t isActive;
    char job[MAX_LEN_CHAR_JOB];
    uint8_t numCmd;
    one_cmd_t cmds[MAX_CMD_IN_ONE_JOB];
} one_job_t;

typedef struct 
{
    uint8_t numJob;
    one_job_t jobList[MAX_NUM_CRONJOB];
} my_jobs_t;

typedef struct
{
    char time[20] = "none";
    uint32_t power = 0;
} jobPowerDaily;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#if ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_4_NUT))
    #define NUM_CMD_ARRAY 4
#elif ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_1_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_1_NUT))
	#define NUM_CMD_ARRAY 1
#endif

/* Exported functions ------------------------------------------------------- */ 
void myCronJob_init();
void myCronJob_copyOldData();
void myCronJob_resetSeconds();
void myCronJob_resetPower();
void myCronJob_sendDataPowerDaily();
bool myCronJob_checkSchNoRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_checkAlwayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_checkWeekDayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_findWeekday(char *timeWday, uint8_t day);
void myCronJob_reportJobCurrent(int job_idx);
void myCronJob_reportAllJob();
void myCronJob_logMyJobs();
bool myCronJob_getJobCallback(cJSON* jobObject);
bool myCronJob_savePowerHourNoConfirm(char* time, uint32_t power);
bool myCronJob_savePowerDayNoConfirm(char* time, uint32_t power);
bool myCronJob_resetPowerDailyInStore();

}

#endif /*__MY_CRONJOB_H*/
