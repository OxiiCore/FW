#ifndef MY_CRON_JOB_H_
#define MY_CRON_JOB_H_

#include "stdint.h"
#include "cJSON.h"
#include "stdbool.h"
#include "Global.h"

extern "C" {

#define MAX_NUM_CRONJOB 10
#define MAX_LEN_CHAR_JOB 30
#define MAX_CMD_IN_ONE_JOB 4

#if ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_4_NUT))
    #define NUM_CMD_ARRAY 4
#elif ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_1_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_1_NUT))
	#define NUM_CMD_ARRAY 1
#endif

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

void myCronJob_init();
void copyDataOldCronjob();
void myCronJob_resetSeconds();
void cron_job_sendDataPowerDaily();
bool cron_job_checkSchNoRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool cron_job_checkAlwayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool cron_job_checkWeekDayRepeat(char *timeMday, char *timeMonth, char *timeWday);
bool cron_job_findWeekday(char *timeWday, uint8_t day);
void cron_job_reportJobCurrent(int job_idx);
void cron_job_reportAllJob();
void myCronJob_logMyJobs();
bool myCronJob_getJobCallback(cJSON* jobObject);

}
#endif
