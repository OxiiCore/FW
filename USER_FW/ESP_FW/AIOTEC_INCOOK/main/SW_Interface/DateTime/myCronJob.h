/**
 ******************************************************************************
 * @file    myCronJob.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __MY_CRONJOB_H
#define __MY_CRONJOB_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define MAX_LEN_CHAR_JOB        30
#define MAX_CMD_COOKER_MODE     5
#define MAX_NUM_CMD_ARRAY       2

/* Exported functions ------------------------------------------------------- */ 
void My_CronJob_Initialize();
void myCronJob_resetParam();
bool myCronJob_checkSchNoRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_checkAlwayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_checkWeekDayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_findWeekday(char *timeWday, uint8_t day);
void myCronJob_reportJobCurrent(int job_idx);
void myCronJob_reportJobCountDownCurrent(uint8_t countdown_idx);
void myCronJob_reportCookerModeCurrent(uint8_t cook_mode_idx);
void myCronJob_reportAllJob();
void myCronJob_reportAllJobCountDown();
void myCronJob_reportAllCookerMode();
void myCronJob_logMyJobs();
void myCronJob_logJobCountDown();
void myCronJob_logCookerMode();
bool myCronJob_getJobCallback(cJSON* jobObject);
bool myCronJob_countDownCallback(cJSON* jobObject);
bool myCronJob_cookerModeCallback(cJSON* jobObject);

#endif /*__MY_CRONJOB_H*/
