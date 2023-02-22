#ifndef MY_CRON_JOB_H_
#define MY_CRON_JOB_H_

#include "stdint.h"
#include "cJSON.h"
#include "stdbool.h"

extern "C" {
#define MAX_NUM_CRONJOB 10
#define MAC_LEN_CHAR_JOB 30
#define MAX_CMD_IN_ONE_JOB 1
/*

*/
typedef struct 
{
    uint8_t isActive;
    char job[MAC_LEN_CHAR_JOB];
} old_one_job_t;

typedef struct 
{
    uint8_t numJob;
    old_one_job_t jobList[MAX_NUM_CRONJOB];
} old_my_jobs_t;



typedef struct 
{
    uint8_t lid;
    uint8_t state;
} one_cmd_t;
typedef struct 
{
    uint8_t isActive;
    char job[MAC_LEN_CHAR_JOB];
    uint8_t numCmd;
    one_cmd_t cmds[MAX_CMD_IN_ONE_JOB];
} one_job_t;

typedef struct 
{
    uint8_t numJob;
    one_job_t jobList[MAX_NUM_CRONJOB];
} my_jobs_t;

void test_cronjob_cmd(uint8_t cmd);
void test_cron_job_task();
void myCronJob_init();
void myCronJob_start();
void myCronJob_scheduleAllJob();
bool myCronJob_getJobCallback(cJSON* jobObject);
void cron_job_reportJobCurrent(int job_idx);
void cron_job_reportAllJob();

}
#endif
