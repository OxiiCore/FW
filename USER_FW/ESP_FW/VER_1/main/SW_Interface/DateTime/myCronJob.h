/**
 ******************************************************************************
 * @file    myCronJob.h
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/

#ifndef __MY_CRONJOB_H
#define __MY_CRONJOB_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "cJSON.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define MAX_LEN_CHAR_JOB 30
#define NUM_CMD_ARRAY 1

/* Exported functions ------------------------------------------------------- */ 
void Schedule_Initialize();
void myCronJob_resetSeconds();
bool myCronJob_checkSchNoRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_checkAlwayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_checkWeekDayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_findWeekday(char *timeWday, uint8_t day);
void myCronJob_reportJobCurrent(int job_idx);
void myCronJob_reportAllJob();
void myCronJob_logMyJobs();
bool myCronJob_getJobCallback(cJSON* jobObject);

#endif /*__MY_CRONJOB_H*/
