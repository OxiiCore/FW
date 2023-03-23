#include "myCronJob.h"
#include "Global.h"
#include "FlashHandle.h"
#include "MqttHandler.h"
#include "MKP_W_Protocol.h"
#include "UartVoice.h"
#include "timeCheck.h"

#ifndef DISABLE_LOG_ALL
#define CRONJOB_LOG_INFO_ON
#endif

#ifdef CRONJOB_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI("CRONJOB", format, ##__VA_ARGS__)
#define log_err(format, ...) ESP_LOGE("CRONJOB", format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_err(format, ...)
#endif

extern schedule_t mySchedule;
extern infoGetPowerMcu dataPowerMcu;

void myCronJob_init()
{
    FlashHandler_getMyJobsInStore();
    FlashHandler_getSizeMyJobs();
    myCronJob_resetSeconds();
}

void myCronJob_resetSeconds()
{
    for (uint8_t rst_sch = 0; rst_sch < mySchedule.totalJob; rst_sch++)
	{
		mySchedule.myTimeSetting[rst_sch].second = 0;
	}
	FlashHandler_saveMyJobsInStore();
	vTaskDelay(20/ portTICK_RATE_MS);
    myCronJob_logMyJobs();
}

void cron_job_sendDataPowerDaily()
{
    uartVoice_sendGetEnergy();
    vTaskDelay(5000/ portTICK_RATE_MS);
    dataPowerMcu.pulse = 0;
    dataPowerMcu.wh = 0;
    FlashHandler_savePowerInStore();
}

bool cron_job_checkSchNoRepeat(char *timeMday, char *timeMonth, char *timeWday)
{
    if ((strcmp(timeMday, "?") == 0) || (strcmp(timeMday, "*") == 0)) return false;
    else if ((strcmp(timeMonth, "?") == 0) || (strcmp(timeMonth, "*") == 0)) return false;
    else if (strcmp(timeWday, "?") != 0) return false;
    else return true;
}

bool cron_job_checkAlwayRepeat(char *timeMday, char *timeMonth, char *timeWday)
{
    if ((strcmp(timeMday, "*") == 0) && (strcmp(timeMonth, "*") == 0) && (strcmp(timeWday, "*") == 0)) return true;
    else return false;
}

bool cron_job_checkWeekDayRepeat(char *timeMday, char *timeMonth, char *timeWday)
{
    if (strcmp(timeMday, "?") != 0) return false;
    else if (strcmp(timeMonth, "*") != 0) return false;
    else if ((strcmp(timeWday, "?") == 0) || (strcmp(timeWday, "*") == 0)) return false;
    else return true;
}

bool cron_job_findWeekday(char *timeWday, uint8_t day)
{
    char *find_weekday = NULL;
    char find_day[10];
    sprintf(find_day,"%d", day);
    find_weekday = strstr(timeWday, find_day);
    if (find_weekday == NULL) {
        ESP_LOGW("CRONJOB", "Day: %s Weekday_Setting: %s Result: NULL", find_day, timeWday);
        return false;
    }
    else {
        ESP_LOGW("CRONJOB", "Day: %s Weekday_Setting: %s Result: %s", find_day, timeWday, find_weekday);
        return true;
    }
}

void cron_job_reportJobCurrent(int job_idx)
{
    char bufJob[150] = "";
    if(job_idx == -1)
    {
        strcpy(bufJob,"{\"d\":{}}");
    }
    else 
    {
        sprintf(bufJob,"{\"d\":{\"e\":%d,\"j\":\"0-1 %d %d %s %s %s\",\"d\":[", mySchedule.myTimeSetting[job_idx].stateActive, 
                                                                                mySchedule.myTimeSetting[job_idx].minute,
                                                                                mySchedule.myTimeSetting[job_idx].hour,
                                                                                mySchedule.myTimeSetting[job_idx].dayOfMonth,
                                                                                mySchedule.myTimeSetting[job_idx].month,
                                                                                mySchedule.myTimeSetting[job_idx].dayOfWeek);
        char bufSub[25] = "";
        sprintf(bufSub,"{\"lid\":%d,\"d\":%d},", mySchedule.myTimeSetting[job_idx].myListId.id, mySchedule.myTimeSetting[job_idx].myListId.state);
        strcat(bufJob, bufSub);
        bufJob[strlen(bufJob) - 1] = '\0'; //remove ','
        strcat(bufJob, "]}}");
    }
    MQTT_publishWithData(bufJob, PRO_CODE_F_JOBCURRENT);
}

void cron_job_reportAllJob()
{
    char bufMainJob[1500] = "";
    if(mySchedule.totalJob == 0)
    {
        strcpy(bufMainJob,"{\"d\":{\"total\":0,\"sch\":[]}}");
    }
    else 
    {
        sprintf(bufMainJob,"{\"d\":{\"total\":%d,\"sch\":[", mySchedule.totalJob);
        char bufSubJob[80] = "";
        for (uint8_t cnt_job = 0; cnt_job < mySchedule.totalJob; cnt_job++) 
        {
            sprintf(bufSubJob,"{\"e\":%d,\"j\":\"0-1 %d %d %s %s %s\",\"d\":[", mySchedule.myTimeSetting[cnt_job].stateActive,
                                                                                mySchedule.myTimeSetting[cnt_job].minute,
                                                                                mySchedule.myTimeSetting[cnt_job].hour,
                                                                                mySchedule.myTimeSetting[cnt_job].dayOfMonth,
                                                                                mySchedule.myTimeSetting[cnt_job].month,
                                                                                mySchedule.myTimeSetting[cnt_job].dayOfWeek);
            char bufSub[25] = "";
            sprintf(bufSub,"{\"lid\":%d,\"d\":%d},", mySchedule.myTimeSetting[cnt_job].myListId.id, mySchedule.myTimeSetting[cnt_job].myListId.state);
            strcat(bufSubJob, bufSub);
            bufSubJob[strlen(bufSubJob) - 1] = '\0'; //remove ','
            strcat(bufSubJob, "]},");
            strcat(bufMainJob, bufSubJob);
        }
        bufMainJob[strlen(bufMainJob) - 1] = '\0'; //remove ','
        strcat(bufMainJob, "]}}");
    }
    MQTT_publishWithData(bufMainJob, PRO_CODE_F_CRONJOB_SETTING);
}

void myCronJob_logMyJobs()
{
    printf("Log Job Info: %d Jobs\n", mySchedule.totalJob);
    if(mySchedule.totalJob > 0)
    {
        for (uint8_t i = 0; i < mySchedule.totalJob; i++)
        {
            printf("%d. \"%d %d %d %s %s %s\" (%d):\n", i, mySchedule.myTimeSetting[i].second,
                                                                        mySchedule.myTimeSetting[i].minute,
                                                                        mySchedule.myTimeSetting[i].hour,
                                                                        mySchedule.myTimeSetting[i].dayOfMonth,
                                                                        mySchedule.myTimeSetting[i].month,
                                                                        mySchedule.myTimeSetting[i].dayOfWeek,
                                                                        mySchedule.myTimeSetting[i].stateActive);
            printf("  [%d] - ID: %d State: %d\n", i, mySchedule.myTimeSetting[i].myListId.id, mySchedule.myTimeSetting[i].myListId.state);
            printf("\n");
        } 
    }
}   

bool myCronJob_getJobCallback(cJSON* jobObject)
{
    char *second = NULL, *minute = NULL, *hour = NULL, *dayOfWeek = NULL, *dayOfMonth = NULL, *month = NULL;
    char  job[MAX_LEN_CHAR_JOB];

    if(cJSON_HasObjectItem(jobObject, "total") && cJSON_HasObjectItem(jobObject, "sch"))
    {
        uint8_t total = cJSON_GetObjectItem(jobObject,"total")->valueint;
        if(total > MAX_SCHEDULE_SETTING) 
        {
            return false;
        }
        cJSON* sch = cJSON_GetObjectItem(jobObject,"sch");
        if(cJSON_GetArraySize(sch) == total)
        {
            if(total > 0)
            {
                for(uint8_t i = 0; i < total; i++)
                {
                    cJSON* item = cJSON_GetArrayItem(sch, i);
                    if(cJSON_HasObjectItem(item,"e") && cJSON_HasObjectItem(item,"j") && cJSON_HasObjectItem(item,"d"))
                    {
                        mySchedule.myTimeSetting[i].stateActive = cJSON_GetObjectItem(item, "e")->valueint;
                        strcpy(job, cJSON_GetObjectItem(item, "j")->valuestring);
                        if((strlen(job) > MAX_LEN_CHAR_JOB -1) || (strlen(job) == 0)) 
                        {
                            return false;
                        }
                        else 
                        {
                            second = strtok(job, " ");
                            if (second == NULL) return false;
                            else {
                                minute = strtok(NULL, " ");
                                if (minute == NULL) return false;
                                else {
                                    hour = strtok(NULL, " ");
                                    if (hour == NULL) return false;
                                    else {
                                        dayOfMonth = strtok(NULL, " ");
                                        if ((dayOfMonth == NULL) || (strlen(dayOfMonth) > MIN_CHAR_IN_TIME)) return false;
                                        else {
                                            month = strtok(NULL, " ");
                                            if ((month == NULL) || (strlen(month) > MIN_CHAR_IN_TIME)) return false;
                                            else {
                                                dayOfWeek = strtok(NULL, " ");
                                                if ((dayOfWeek == NULL) || (strlen(dayOfWeek) > MAX_CHAR_IN_TIME)) return false;
                                                else {
                                                    mySchedule.myTimeSetting[i].second = 0;
                                                    mySchedule.myTimeSetting[i].minute = atoi(minute);
                                                    mySchedule.myTimeSetting[i].hour = atoi(hour);
                                                    strcpy(mySchedule.myTimeSetting[i].dayOfMonth, dayOfMonth);
                                                    strcpy(mySchedule.myTimeSetting[i].month, month);
                                                    strcpy(mySchedule.myTimeSetting[i].dayOfWeek, dayOfWeek);
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }                       

                        cJSON* arrayCmd = cJSON_GetObjectItem(item,"d");
                        if(arrayCmd->type != cJSON_Array)
                        {
                            return false;
                        }
                        uint8_t numCmd = cJSON_GetArraySize(arrayCmd);
                        if(numCmd == 0 || numCmd > 1)
                        {
                            return false;
                        }
                        uint8_t cmdIdx = 0;
                        cJSON* itemCmd = cJSON_GetArrayItem(arrayCmd, cmdIdx);
                        if(cJSON_HasObjectItem(itemCmd, "lid") && cJSON_HasObjectItem(itemCmd, "d"))
                        {
                            mySchedule.myTimeSetting[i].myListId.id = cJSON_GetObjectItem(itemCmd, "lid")->valueint;
                            mySchedule.myTimeSetting[i].myListId.state = cJSON_GetObjectItem(itemCmd, "d")->valueint;
                        }   
                    }
                    else return false;
                }
                for(uint8_t j = total; j < MAX_SCHEDULE_SETTING; j++)
                {
                    mySchedule.myTimeSetting[j].stateActive = 0;
                    mySchedule.myTimeSetting[j].second = 0;
                    mySchedule.myTimeSetting[j].minute = 0;
                    mySchedule.myTimeSetting[j].hour = 0;
                    strcpy(mySchedule.myTimeSetting[j].dayOfMonth, "");
                    strcpy(mySchedule.myTimeSetting[j].month, "");
                    strcpy(mySchedule.myTimeSetting[j].dayOfWeek, "");
                    mySchedule.myTimeSetting[j].myListId.id = 0;
                    mySchedule.myTimeSetting[j].myListId.state = 0;
                }
                mySchedule.totalJob = total;

                if(FlashHandler_saveMyJobsInStore())
                {
                    myCronJob_logMyJobs(); 
                    PROTO_getCronJob(1);
                    return true;  
                }
            }
            else return false;
        }
    }
    return false;
}
