#ifndef MY_CRON_JOB_H_
#define MY_CRON_JOB_H_

#include "stdint.h"
#include "cJSON.h"
#include "stdbool.h"

extern "C" {

#define MAX_LEN_CHAR_JOB 30

void myCronJob_init();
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
