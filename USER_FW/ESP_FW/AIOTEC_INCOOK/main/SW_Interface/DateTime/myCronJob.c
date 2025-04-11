/**
 ******************************************************************************
 * @file    myCronJob.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "myCronJob.h"
#include "FlashHandler.h"
#include "timeCheck.h"
#include "ProtocolHandler.h"
#include "MqttHandler.h"
#include "Uart_Cook_1.h"
#include "Uart_Cook_2.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "My_Cronjob"

#ifndef DISABLE_LOG_ALL
#define MY_CRONJOB_LOG_INFO_ON
#endif

#ifdef MY_CRONJOB_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern uint8_t step_cook_mode[MAX_NUM_CMD_ARRAY];
extern struct tm timeLocal;
extern schedule_t mySchedule;
extern schCountDown_t myJobCountDown;
extern cookerMode_t myCookMode[MAX_NUM_CMD_ARRAY];

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void My_CronJob_Initialize()
{
    // FlashHandler_getMyJobsInStore();
    FlashHandler_getJobCountDownInStore();
    FlashHandler_getCookerModeInStore();
    myCronJob_resetParam();
}

void myCronJob_resetParam()
{
    // for (uint8_t rst_sch = 0; rst_sch < mySchedule.totalJob; rst_sch++)
	// {
	// 	mySchedule.myTimeSetting[rst_sch].second = 0;
	// }

    // FlashHandler_saveMyJobsInStore(); 
    FlashHandler_saveJobCountDownInStore();
    FlashHandler_saveCookerModeInStore();
    log_warning("Reset Param Success");
    // myCronJob_logMyJobs();
    myCronJob_logJobCountDown();
    myCronJob_logCookerMode();
}

bool myCronJob_checkSchNoRepeat(char *timeMday, char *timeMonth, char *timeWday)
{
    if ((strcmp(timeMday, "?") == 0) || (strcmp(timeMday, "*") == 0)) return false;
    else if ((strcmp(timeMonth, "?") == 0) || (strcmp(timeMonth, "*") == 0)) return false;
    else if (strcmp(timeWday, "?") != 0) return false;
    else return true;
}

bool myCronJob_checkAlwayRepeat(char *timeMday, char *timeMonth, char *timeWday)
{
    if ((strcmp(timeMday, "*") == 0) && (strcmp(timeMonth, "*") == 0) && (strcmp(timeWday, "*") == 0)) return true;
    else return false;
}

bool myCronJob_checkWeekDayRepeat(char *timeMday, char *timeMonth, char *timeWday)
{
    if (strcmp(timeMday, "?") != 0) return false;
    else if (strcmp(timeMonth, "*") != 0) return false;
    else if ((strcmp(timeWday, "?") == 0) || (strcmp(timeWday, "*") == 0)) return false;
    else return true;
}

bool myCronJob_findWeekday(char *timeWday, uint8_t day)
{
    char *find_weekday = NULL;
    char find_day[10];
    sprintf(find_day,"%d", day);
    find_weekday = strstr(timeWday, find_day);
    if (find_weekday == NULL) 
    {
        log_warning("Day: %s Weekday_Setting: %s Result: NULL", find_day, timeWday);
        return false;
    }
    else 
    {
        log_warning("Day: %s Weekday_Setting: %s Result: %s", find_day, timeWday, find_weekday);
        return true;
    }
}

void myCronJob_reportJobCurrent(int job_idx)
{
    char bufJob[150] = "";
    if (job_idx == -1)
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
        for (uint8_t cnt_cmd = 0; cnt_cmd < mySchedule.myTimeSetting[job_idx].numCommand; cnt_cmd++)
        {
            sprintf(bufSub,"{\"lid\":%d,\"d\":%d},", mySchedule.myTimeSetting[job_idx].myListId[cnt_cmd].id, mySchedule.myTimeSetting[job_idx].myListId[cnt_cmd].state);
            strcat(bufJob, bufSub);
        }
        bufJob[strlen(bufJob) - 1] = '\0'; //remove ','
        strcat(bufJob, "]}}");
    }
    MQTT_PublishDataCommon(bufJob, PRO_CODE_F_JOBCURRENT);
}

void myCronJob_reportJobCountDownCurrent(uint8_t countdown_idx)
{
    char job[200] = "";
    sprintf(job, "{\"d\":{\"r\":0,\"id\":%d,\"v\":%d,\"c\":%lld,\"t\":%ld}}", countdown_idx+1, 
                                                                            myJobCountDown.job_countDown[countdown_idx].value, 
                                                                            myJobCountDown.job_countDown[countdown_idx].time_set, 
                                                                            myJobCountDown.job_countDown[countdown_idx].time_run);
    MQTT_PublishDataCommon(job, PRO_CODE_COUNTDOWN_CURRENT);

    myJobCountDown.job_countDown[countdown_idx].state = 0;
    myJobCountDown.job_countDown[countdown_idx].value = 0;
    myJobCountDown.job_countDown[countdown_idx].time_set = 0;
    myJobCountDown.job_countDown[countdown_idx].time_run = 0;
    FlashHandler_saveJobCountDownInStore();

    myCronJob_reportAllJobCountDown();
}

void myCronJob_reportCookerModeCurrent(uint8_t cook_mode_idx)
{
    char job[200] = "", buf_sub[50] = "";
    sprintf(job, "{\"d\":{\"r\":0,\"id\":%d,\"v\":[", cook_mode_idx+1);
    for (uint8_t cnt_1 = 0; cnt_1 < myCookMode[cook_mode_idx].num_cmd; cnt_1++)
    {
        sprintf(buf_sub, "%d,", myCookMode[cook_mode_idx].value[cnt_1]);
        strncat(job, buf_sub, strlen(buf_sub));
    }
    job[strlen(job) - 1] = ']'; //replace ',' => ']'
    sprintf(buf_sub, ",\"c\":%lld,\"t\":[", myCookMode[cook_mode_idx].time_set);
    strncat(job, buf_sub, strlen(buf_sub));
    for (uint8_t cnt_2 = 0; cnt_2 < myCookMode[cook_mode_idx].num_cmd; cnt_2++)
    {
        sprintf(buf_sub, "%ld,", myCookMode[cook_mode_idx].time_run[cnt_2]);
        strncat(job, buf_sub, strlen(buf_sub));
    }
    job[strlen(job) - 1] = ']'; //replace ',' => ']'
    strcat(job, "}}");
    MQTT_PublishDataCommon(job, PRO_CODE_COOK_MODE_CURRENT);

    myCookMode[cook_mode_idx].state = 0;
    myCookMode[cook_mode_idx].num_cmd = 0;
    myCookMode[cook_mode_idx].time_set = 0;
    for (uint8_t i = 0; i < MAX_CMD_COOKER_MODE; i++)
    {
        myCookMode[cook_mode_idx].value[i] = 0;
        myCookMode[cook_mode_idx].time_run[i] = 0;
    }
    FlashHandler_saveCookerModeInStore();

    myCronJob_reportAllCookerMode();
}

void myCronJob_reportAllJob()
{
    char *bufMainJob = (char*)calloc(1500, 1);
    if (mySchedule.totalJob == 0)
    {
        strcpy(bufMainJob,"{\"d\":{\"total\":0,\"sch\":[]}}");
    }
    else 
    {
        sprintf(bufMainJob,"{\"d\":{\"total\":%d,\"sch\":[", mySchedule.totalJob);
        char bufSubJob[150] = "";
        for (uint8_t cnt_job = 0; cnt_job < mySchedule.totalJob; cnt_job++) 
        {
            sprintf(bufSubJob,"{\"e\":%d,\"j\":\"0-1 %d %d %s %s %s\",\"d\":[", mySchedule.myTimeSetting[cnt_job].stateActive,
                                                                                mySchedule.myTimeSetting[cnt_job].minute,
                                                                                mySchedule.myTimeSetting[cnt_job].hour,
                                                                                mySchedule.myTimeSetting[cnt_job].dayOfMonth,
                                                                                mySchedule.myTimeSetting[cnt_job].month,
                                                                                mySchedule.myTimeSetting[cnt_job].dayOfWeek);
            char bufSub[25] = "";
            for (uint8_t cnt_cmd = 0; cnt_cmd < mySchedule.myTimeSetting[cnt_job].numCommand; cnt_cmd++)
            {
                sprintf(bufSub,"{\"lid\":%d,\"d\":%d},", mySchedule.myTimeSetting[cnt_job].myListId[cnt_cmd].id, mySchedule.myTimeSetting[cnt_job].myListId[cnt_cmd].state);
                strcat(bufSubJob, bufSub);
            }
            bufSubJob[strlen(bufSubJob) - 1] = '\0'; //remove ','
            strcat(bufSubJob, "]},");
            strcat(bufMainJob, bufSubJob);
        }
        bufMainJob[strlen(bufMainJob) - 1] = '\0'; //remove ','
        strcat(bufMainJob, "]}}");
    }
    MQTT_PublishDataCommon(bufMainJob, PRO_CODE_F_CRONJOB_SETTING);
    free(bufMainJob);
}

void myCronJob_reportAllJobCountDown()
{
    char job[250] = "", buf_main[100] = "";

    sprintf(job, "{\"d\":[");

    for (uint8_t cnt_job = 0; cnt_job < MAX_NUM_CMD_ARRAY; cnt_job++) 
    {
        if (myJobCountDown.job_countDown[cnt_job].state == 0) 
        {
            sprintf(buf_main, "{\"r\":0,\"id\":%d,\"v\":0,\"c\":0,\"t\":0},", cnt_job+1);
        }
        else 
        {
            sprintf(buf_main, "{\"r\":1,\"id\":%d,\"v\":%d,\"c\":%lld,\"t\":%ld},", cnt_job+1, 
                                                                                myJobCountDown.job_countDown[cnt_job].value, 
                                                                                myJobCountDown.job_countDown[cnt_job].time_set, 
                                                                                myJobCountDown.job_countDown[cnt_job].time_run);
        }
        strncat(job, buf_main, strlen(buf_main));
    }

    job[strlen(job) - 1] = '\0'; //remove ','
    strcat(job, "]}");

    MQTT_PublishDataCommon(job, PRO_CODE_COUNTDOWN_SETTING);
}

void myCronJob_reportAllCookerMode()
{
    char job[250] = "", buf_main[100] = "", buf_sub[50] = "";

    sprintf(job, "{\"d\":[");

    for (uint8_t cnt_job = 0; cnt_job < MAX_NUM_CMD_ARRAY; cnt_job++) 
    {
        if (myCookMode[cnt_job].state == 0) 
        {
            sprintf(buf_main, "{\"r\":0,\"id\":%d,\"v\":[],\"c\":0,\"t\":[]},", cnt_job+1);
        }
        else 
        {
            sprintf(buf_main, "{\"r\":1,\"id\":%d,\"v\":[", cnt_job+1);
            for (uint8_t cnt_1 = 0; cnt_1 < myCookMode[cnt_job].num_cmd; cnt_1++)
            {
                sprintf(buf_sub, "%d,", myCookMode[cnt_job].value[cnt_1]);
                strncat(buf_main, buf_sub, strlen(buf_sub));
            }
            buf_main[strlen(buf_main) - 1] = ']'; //replace ',' => ']'
            sprintf(buf_sub, ",\"c\":%lld,\"t\":[", myCookMode[cnt_job].time_set);
            strncat(buf_main, buf_sub, strlen(buf_sub));
            for (uint8_t cnt_2 = 0; cnt_2 < myCookMode[cnt_job].num_cmd; cnt_2++)
            {
                sprintf(buf_sub, "%ld,", myCookMode[cnt_job].time_run[cnt_2]);
                strncat(buf_main, buf_sub, strlen(buf_sub));
            }
            buf_main[strlen(buf_main) - 1] = ']'; //replace ',' => ']'
            strcat(buf_main, "},");
        }
        strncat(job, buf_main, strlen(buf_main));
    }

    job[strlen(job) - 1] = '\0'; //remove ','
    strcat(job, "]}");

    MQTT_PublishDataCommon(job, PRO_CODE_COOK_MODE_SETTING);
}

void myCronJob_logMyJobs()
{
    printf(" Log Job Info: %d Jobs\n", mySchedule.totalJob);
    if (mySchedule.totalJob > 0)
    {
        for (uint8_t i = 0; i < mySchedule.totalJob; i++)
        {
            printf("  Job.%d \"%d %d %d %s %s %s\" [Act:%d-Cmd:%d]:\n", i, mySchedule.myTimeSetting[i].second,
                                                                                mySchedule.myTimeSetting[i].minute,
                                                                                mySchedule.myTimeSetting[i].hour,
                                                                                mySchedule.myTimeSetting[i].dayOfMonth,
                                                                                mySchedule.myTimeSetting[i].month,
                                                                                mySchedule.myTimeSetting[i].dayOfWeek,
                                                                                mySchedule.myTimeSetting[i].stateActive,
                                                                                mySchedule.myTimeSetting[i].numCommand);
            for (uint8_t j = 0; j < mySchedule.myTimeSetting[i].numCommand; j++)
            {
                printf("   [%d] - ID: %d State: %d\n", i, mySchedule.myTimeSetting[i].myListId[j].id, mySchedule.myTimeSetting[i].myListId[j].state);
            }
            printf("\n");
        } 
    }
}   

void myCronJob_logJobCountDown()
{
    printf(" Log Job Countdown Info: \n");
    for (uint8_t i = 0; i < MAX_NUM_CMD_ARRAY; i++)
    {
        printf("  Id: %d, Value: %d, Run: %d, Time_Set: %lld, Time_Run: %ld\n", i+1, 
                                                                                myJobCountDown.job_countDown[i].value,
                                                                                myJobCountDown.job_countDown[i].state, 
                                                                                myJobCountDown.job_countDown[i].time_set, 
                                                                                myJobCountDown.job_countDown[i].time_run);
    }
}

void myCronJob_logCookerMode()
{
    printf(" Log Cooker Mode Info: \n");
    for (uint8_t i = 0; i < MAX_NUM_CMD_ARRAY; i++)
    {
        printf("  Id: %d, Num_Cmd: %d, Run: %d, Time_Set: %lld\n", i+1, myCookMode[i].num_cmd, myCookMode[i].state, myCookMode[i].time_set);
        for (uint8_t j = 0; j < myCookMode[i].num_cmd; j++)
        {
            printf("   Step: %d, Value: %d, Time_Run: %ld\n", j+1, myCookMode[i].value[j], myCookMode[i].time_run[j]);
        }
    }
}

bool myCronJob_getJobCallback(cJSON* jobObject)
{
    char *second = NULL, *minute = NULL, *hour = NULL, *dayOfWeek = NULL, *dayOfMonth = NULL, *month = NULL;
    char  job[MAX_LEN_CHAR_JOB];

    if (cJSON_HasObjectItem(jobObject, "total") && cJSON_HasObjectItem(jobObject, "sch"))
    {
        int8_t total = cJSON_GetObjectItem(jobObject, "total")->valueint;
        if (total > MAX_SCHEDULE_SETTING) 
        {
            return false;
        }
        cJSON* sch = cJSON_GetObjectItem(jobObject, "sch");
        uint8_t size_sch = cJSON_GetArraySize(sch);
        if (size_sch == total)
        {
            if (total >= 0)
            {
                for (uint8_t i = 0; i < total; i++)
                {
                    cJSON* item = cJSON_GetArrayItem(sch, i);
                    if (cJSON_HasObjectItem(item, "e") && cJSON_HasObjectItem(item, "j") && cJSON_HasObjectItem(item, "d"))
                    {
                        mySchedule.myTimeSetting[i].stateActive = cJSON_GetObjectItem(item, "e")->valueint;
                        strcpy(job, cJSON_GetObjectItem(item, "j")->valuestring);
                        if ((strlen(job) > MAX_LEN_CHAR_JOB - 1) || (strlen(job) == 0)) 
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

                        cJSON* arrayCmd = cJSON_GetObjectItem(item, "d");
                        if (arrayCmd->type != cJSON_Array)
                        {
                            return false;
                        }
                        uint8_t numCmd = cJSON_GetArraySize(arrayCmd);
                        if (numCmd == 0 || numCmd > MAX_NUM_CMD_ARRAY)
                        {
                            return false;
                        }
                        mySchedule.myTimeSetting[i].numCommand = numCmd;
                        for (uint8_t cmdIdx = 0; cmdIdx < numCmd; cmdIdx++)
                        {
                            cJSON* itemCmd = cJSON_GetArrayItem(arrayCmd, cmdIdx);
                            if (cJSON_HasObjectItem(itemCmd, "lid") && cJSON_HasObjectItem(itemCmd, "d"))
                            {
                                uint8_t lid = cJSON_GetObjectItem(itemCmd, "lid")->valueint;
                                uint8_t state = cJSON_GetObjectItem(itemCmd, "d")->valueint;
                                mySchedule.myTimeSetting[i].myListId[cmdIdx].id = lid;
                                mySchedule.myTimeSetting[i].myListId[cmdIdx].state = state;
                            }   
                        }
                    }
                    else return false;
                }
                for (uint8_t j = total; j < MAX_SCHEDULE_SETTING; j++)
                {
                    mySchedule.myTimeSetting[j].stateActive = 0;
                    mySchedule.myTimeSetting[j].numCommand = 0;
                    mySchedule.myTimeSetting[j].second = 0;
                    mySchedule.myTimeSetting[j].minute = 0;
                    mySchedule.myTimeSetting[j].hour = 0;
                    strcpy(mySchedule.myTimeSetting[j].dayOfMonth, "");
                    strcpy(mySchedule.myTimeSetting[j].month, "");
                    strcpy(mySchedule.myTimeSetting[j].dayOfWeek, "");
                    for (uint8_t k = 0; k < MAX_NUM_CMD_ARRAY; k++)
                    {
                        mySchedule.myTimeSetting[j].myListId[k].id = 0;
                        mySchedule.myTimeSetting[j].myListId[k].state = 0;
                    }
                }
                mySchedule.totalJob = total;

                if (FlashHandler_saveMyJobsInStore())
                {
                    myCronJob_logMyJobs(); 
                    sendStatusCronjob(1);
                    return true;  
                }
            }
            else return false;
        }
    }
    return false;
}

bool myCronJob_countDownCallback(cJSON* jobObject)
{
    if (cJSON_IsObject(jobObject))
    {
        // check format job trước khi ghi dữ liệu
        if (cJSON_HasObjectItem(jobObject, "r") && cJSON_HasObjectItem(jobObject, "id") && cJSON_HasObjectItem(jobObject, "v") && cJSON_HasObjectItem(jobObject, "c") && cJSON_HasObjectItem(jobObject, "t"))
        {
            uint8_t id_check = cJSON_GetObjectItem(jobObject, "id")->valueint;
            uint8_t value_check = cJSON_GetObjectItem(jobObject, "v")->valueint;

            if ((id_check < 1) || (id_check > 2) || (value_check != 0))
            {
                log_error("Setting countdown invalid");
                return false;
            }
            else
            {
                // sau khi check job ok ghi lại dữ liệu
                uint8_t state_write = cJSON_GetObjectItem(jobObject, "r")->valueint;                
                uint8_t id_write = cJSON_GetObjectItem(jobObject, "id")->valueint;
                time_t time_run_write = cJSON_GetObjectItem(jobObject, "t")->valueint;

                switch (id_write)
                {
                    case INCOOK_1:
                        if (state_write) uartCook1_sendCountDown(time_run_write);
                        else uartCook1_resetCountDown(true);
                        break;
                    case INCOOK_2:
                        if (state_write) uartCook2_sendCountDown(time_run_write);
                        else uartCook2_resetCountDown(true);
                        break;
                }
                return true;
            }
        }
        else
        {
            log_error("Setting countdown invalid");
            return false;
        }
    }
    else
    {
        log_error("Setting countdown invalid");
        return false;
    }

    return false;
}

bool myCronJob_cookerModeCallback(cJSON* jobObject)
{
    if (cJSON_IsObject(jobObject))
    {
        // check format job trước khi ghi dữ liệu
        if (cJSON_HasObjectItem(jobObject, "r") && cJSON_HasObjectItem(jobObject, "id") && cJSON_HasObjectItem(jobObject, "v") && cJSON_HasObjectItem(jobObject, "c") && cJSON_HasObjectItem(jobObject, "t"))
        {
            cJSON* value_obj = cJSON_GetObjectItem(jobObject, "v");
            cJSON* time_obj = cJSON_GetObjectItem(jobObject, "t");

            if (!cJSON_IsArray(value_obj) || !cJSON_IsArray(time_obj))
            {
                log_error("Setting cooker mode invalid");
                return false;
            }
            else 
            {
                uint8_t id_check = cJSON_GetObjectItem(jobObject, "id")->valueint;
                uint8_t value_size = cJSON_GetArraySize(value_obj);
                uint8_t time_size = cJSON_GetArraySize(time_obj);

                if ((id_check < 1) || (id_check > 2) || (value_size > MAX_CMD_COOKER_MODE) || (time_size > MAX_CMD_COOKER_MODE) || (value_size != time_size) || (value_size == 0) || (time_size == 0))
                {
                    log_error("Setting cooker mode invalid");
                    return false;
                }
                else
                {
                    // sau khi check job ok ghi lại dữ liệu
                    uint8_t state_write = cJSON_GetObjectItem(jobObject, "r")->valueint;
                    uint8_t id_write = cJSON_GetObjectItem(jobObject, "id")->valueint;
                    uint64_t time_set_write = cJSON_GetObjectItem(jobObject, "c")->valuedouble;

                    myCookMode[id_write-1].num_cmd = value_size;
                    myCookMode[id_write-1].state = state_write;
                    myCookMode[id_write-1].time_set = time_set_write;

                    for (uint8_t i = 0; i < myCookMode[id_check-1].num_cmd; i++)
                    {
                        myCookMode[id_write-1].value[i] = cJSON_GetArrayItem(value_obj, i)->valueint;
                        myCookMode[id_write-1].time_run[i] = cJSON_GetArrayItem(time_obj, i)->valueint;
                    }
                    
                    if (FlashHandler_saveCookerModeInStore())
                    {
                        myCronJob_logCookerMode();
                        sendStatusCronjobCookerMode(1);
                        step_cook_mode[id_write-1] = 0;
                        switch (id_write)
                        {
                            case INCOOK_1:
                                uartCook1_resetCountDown(true);
                                break;
                            case INCOOK_2:
                                uartCook2_resetCountDown(true);
                                break;
                        }
                        return true;
                    }
                    else
                    {
                        log_error("Job cooker mode save fail");
                        return false;
                    }
                }
            }
        }
        else
        {
            log_error("Setting cooker mode invalid");
            return false;
        }
    }
    else
    {
        log_error("Setting cooker mode invalid");
        return false;
    }

    return false;
}

/***********************************************/