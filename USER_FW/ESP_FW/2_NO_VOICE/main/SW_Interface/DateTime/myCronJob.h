/**
 ******************************************************************************
 * @file    myCronJob.h
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/

#ifndef __MY_CRONJOB_H
#define __MY_CRONJOB_H

/* Includes ------------------------------------------------------------------*/
#include "cJSON.h"
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define MAX_LEN_CHAR_JOB 30
#define NUM_CMD_ARRAY 2

/* Exported functions ------------------------------------------------------- */ 
void myCronJob_init();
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

#endif /*__MY_CRONJOB_H*/
