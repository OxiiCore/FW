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
#define NUM_CMD_ARRAY 1

/* Exported functions ------------------------------------------------------- */ 
void Schedule_Initialize();
void myCronJobBleMesh_resetNoRepeat();
void myCronJob_getJobCallbackBleMesh(cJSON* jobObject);
void myCronJob_creatTaskScheduleBleMesh();
void myCronJob_reportStatusConfigSchedule(uint8_t act, uint8_t index, uint8_t status);

}

#endif /*__MY_CRONJOB_H*/
