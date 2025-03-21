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
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define MAX_LEN_CHAR_JOB 30

#if ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_4_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_4_TOUCH_SQUARE_EW))
    #define NUM_CMD_ARRAY 4
#elif ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_1_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_1_TOUCH_SQAURE_EW))
	#define NUM_CMD_ARRAY 1
#endif

/* Exported functions ------------------------------------------------------- */ 
void myCronJob_init();
void myCronJob_resetSeconds();
bool myCronJob_checkSchNoRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_checkAlwayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_checkWeekDayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool myCronJob_findWeekday(char *timeWday, uint8_t day);
void myCronJob_reportJobCurrent(int job_idx);
void myCronJob_reportAllJob();
void myCronJob_logMyJobs();
bool myCronJob_getJobCallback(cJSON* jobObject);

}

#endif /*__MY_CRONJOB_H*/
