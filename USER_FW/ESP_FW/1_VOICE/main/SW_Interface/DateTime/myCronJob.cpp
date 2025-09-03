/**
 ******************************************************************************
 * @file    myCronJob.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "myCronJob.h"
#include "Global.h"
#include "FlashHandler.h"
#include "MqttHandler.h"
#include "SMT_Protocol.h"
#include "UartVoice.h"
#include "UartTouch.h"
#include "timeCheck.h"
#include "BLE_Mesh_handler.h"
#include "hlw8012.h"
#include "HTG_Utility.h"
#include "BLE_Mesh_flash.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "myCronJob"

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
extern char g_product_Id[PRODUCT_ID_LEN];
extern struct tm timeLocal;
extern schedule_t mySchedule;
extern schedule_ble_mesh_t mySchedule_mesh[MAX_SCHEDULE_SETTING];
extern schCountDown_t myJobCountDown;
extern infoGetPowerMcu dataPowerMcu;
extern jobPowerDaily powerDaily_hour[MAX_POWER_DAILY_HOUR], powerDaily_day[MAX_POWER_DAILY_DAY];

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool s_taskSchedule_bleMesh = false;
bool s_schedule_bleMesh = false;

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void Schedule_Initialize()
{
    // FlashHandler_getMyJobsInStore();
    // FlashHandler_getJobCountDownInStore();
    // myCronJob_resetSeconds();
    BLE_Mesh_loadInfoScheduleMesh();
    myCronJobBleMesh_resetNoRepeat();
}

void myCronJob_resetSeconds()
{
    for (uint8_t rst_sch = 0; rst_sch < mySchedule.totalJob; rst_sch++)
	{
		mySchedule.myTimeSetting[rst_sch].second = 0;
	}
    FlashHandler_saveMyJobsInStore(); 
    log_warning("Reset Seconds Success");
    myCronJob_logMyJobs();
    myCronJob_logJobCountDown();
}

void myCronJobBleMesh_resetNoRepeat()
{
    for (uint8_t rst_sch_mesh = 0; rst_sch_mesh < MAX_SCHEDULE_SETTING; rst_sch_mesh++)
	{
		mySchedule_mesh[rst_sch_mesh].no_repeat = false;
	}
    BLE_Mesh_saveInfoScheduleMesh(); 
    log_warning("Reset Schedule Mesh No Repeat Success");
    BLE_Mesh_logInfoScheduleMesh();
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
    MQTT_publishWithData(bufJob, PRO_CODE_F_JOBCURRENT);
}

void myCronJob_reportJobCountDownCurrent(int job_idx)
{
    char job[200] = "";
    if (job_idx == -1)
    {
        strcpy(job,"{\"d\":{}}");
    }
    else 
    {
        char buf[100] = "";
        sprintf(job,"{\"d\":{\"r\":%d,\"v\":[", myJobCountDown.job_countDown[job_idx].state);
        for (uint8_t cnt_cmd = 0; cnt_cmd < myJobCountDown.job_countDown[job_idx].num_cmd; cnt_cmd++)
        {
            sprintf(buf,"{\"lid\":%d,\"d\":%d},", myJobCountDown.job_countDown[job_idx].list_id[cnt_cmd].id, myJobCountDown.job_countDown[job_idx].list_id[cnt_cmd].state);
            strncat(job, buf, strlen(buf));
        }
        job[strlen(job) - 1] = ']'; // replace ',' -> ']'

        sprintf(buf,",\"c\":%ld,\"t\":%d}}", myJobCountDown.job_countDown[job_idx].time_stamp, myJobCountDown.job_countDown[job_idx].time_set);
        strncat(job, buf, strlen(buf));
    }
    MQTT_publishWithData(job, PRO_CODE_COUNTDOWN_CURRENT);
}

void myCronJob_reportAllJob()
{
    char *bufMainJob = (char*)calloc(1500, sizeof(char));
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
            strncat(bufMainJob, bufSubJob, strlen(bufSubJob));
        }
        *(bufMainJob + strlen(bufMainJob) - 1) = '\0'; //remove ','
        strcat(bufMainJob, "]}}");
    }
    MQTT_publishWithData(bufMainJob, PRO_CODE_F_CRONJOB_SETTING);
    free(bufMainJob);
}

void myCronJob_reportAllJobCountDown()
{
    char *job = (char*)calloc(1600, sizeof(char));
    if (myJobCountDown.total == 0)
    {
        strcpy(job,"{\"d\":[]}");
    }
    else 
    {
        char buf_main[200] = "";
        char buf_sub[100] = "";

        sprintf(job,"{\"d\":[");

        for (uint8_t cnt_job = 0; cnt_job < myJobCountDown.total; cnt_job++) 
        {
            sprintf(buf_main,"{\"r\":%d,\"v\":[", myJobCountDown.job_countDown[cnt_job].state);
            for (uint8_t cnt_cmd = 0; cnt_cmd < myJobCountDown.job_countDown[cnt_job].num_cmd; cnt_cmd++)
            {
                sprintf(buf_sub,"{\"lid\":%d,\"d\":%d},", myJobCountDown.job_countDown[cnt_job].list_id[cnt_cmd].id, myJobCountDown.job_countDown[cnt_job].list_id[cnt_cmd].state);
                strncat(buf_main, buf_sub, strlen(buf_sub));
            }
            buf_main[strlen(buf_main) - 1] = ']'; // replace ',' -> ']'

            sprintf(buf_sub,",\"c\":%ld,\"t\":%d},", myJobCountDown.job_countDown[cnt_job].time_stamp, myJobCountDown.job_countDown[cnt_job].time_set);
            strncat(buf_main, buf_sub, strlen(buf_sub));
            strncat(job, buf_main, strlen(buf_main));
        }
        *(job + strlen(job) - 1) = ']'; // replace ',' -> ']'
        strcat(job, "}");
    }
    MQTT_publishWithData(job, PRO_CODE_COUNTDOWN_SETTING);
    free(job);
}

void myCronJob_logMyJobs()
{
    printf("Log Job Info: %d Jobs\n", mySchedule.totalJob);
    if (mySchedule.totalJob > 0)
    {
        for (uint8_t i = 0; i < mySchedule.totalJob; i++)
        {
            printf("Job.%d \"%d %d %d %s %s %s\" [Act:%d-Cmd:%d]:\n", i, mySchedule.myTimeSetting[i].second,
                                                                                mySchedule.myTimeSetting[i].minute,
                                                                                mySchedule.myTimeSetting[i].hour,
                                                                                mySchedule.myTimeSetting[i].dayOfMonth,
                                                                                mySchedule.myTimeSetting[i].month,
                                                                                mySchedule.myTimeSetting[i].dayOfWeek,
                                                                                mySchedule.myTimeSetting[i].stateActive,
                                                                                mySchedule.myTimeSetting[i].numCommand);
            for (uint8_t j = 0; j < mySchedule.myTimeSetting[i].numCommand; j++)
            {
                printf("  [%d] - ID: %d State: %d\n", i, mySchedule.myTimeSetting[i].myListId[j].id, mySchedule.myTimeSetting[i].myListId[j].state);
            }
            printf("\n");
        } 
    }
}   

void myCronJob_logJobCountDown()
{
    printf("Job Countdown Info: %d Jobs\n", myJobCountDown.total);
    if (myJobCountDown.total > 0)
    {
        for (uint8_t i = 0; i < myJobCountDown.total; i++)
        {
            printf("Job.%d \"Run\": %d \"Timestamp\": %ld \"Setting\": %ds\n", i, myJobCountDown.job_countDown[i].state, 
                                                                                myJobCountDown.job_countDown[i].time_stamp, 
                                                                                myJobCountDown.job_countDown[i].time_set);
            for (uint8_t j = 0; j < myJobCountDown.job_countDown[i].num_cmd; j++)
            {
                printf("  [%d] - ID: %d State: %d\n", i, myJobCountDown.job_countDown[i].list_id[j].id, myJobCountDown.job_countDown[i].list_id[j].state);
            }
            printf("\n");
        } 
    }
}

bool myCronJob_getJobCallback(cJSON* jobObject)
{
    char *second = NULL, *minute = NULL, *hour = NULL, *dayOfWeek = NULL, *dayOfMonth = NULL, *month = NULL;
    char  job[MAX_LEN_CHAR_JOB];

    if (cJSON_HasObjectItem(jobObject, "total") && cJSON_HasObjectItem(jobObject, "sch"))
    {
        uint8_t total = cJSON_GetObjectItem(jobObject,"total")->valueint;
        if (total > MAX_SCHEDULE_SETTING) 
        {
            log_error("Cronjob setting invalid");
            return false;
        }
        cJSON* sch = cJSON_GetObjectItem(jobObject,"sch");
        if (cJSON_GetArraySize(sch) == total)
        {
            if (total >= 0)
            {
                for (uint8_t i = 0; i < total; i++)
                {
                    cJSON* item = cJSON_GetArrayItem(sch, i);
                    if (cJSON_HasObjectItem(item,"e") && cJSON_HasObjectItem(item,"j") && cJSON_HasObjectItem(item,"d"))
                    {
                        mySchedule.myTimeSetting[i].stateActive = cJSON_GetObjectItem(item, "e")->valueint;
                        strcpy(job, cJSON_GetObjectItem(item, "j")->valuestring);
                        if ((strlen(job) > MAX_LEN_CHAR_JOB -1) || (strlen(job) == 0)) 
                        {
                            log_error("Cronjob setting invalid");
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
                        if (arrayCmd->type != cJSON_Array)
                        {
                            log_error("Cronjob setting invalid");
                            return false;
                        }
                        uint8_t numCmd = cJSON_GetArraySize(arrayCmd);
                        if (numCmd == 0 || numCmd > NUM_CMD_ARRAY)
                        {
                            log_error("Cronjob setting invalid");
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
                    else 
                    {
                        log_error("Cronjob setting invalid");
                        return false;
                    }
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
                    for (uint8_t k = 0; k < MAX_SCH_IN_ONE_TIME; k++)
                    {
                        mySchedule.myTimeSetting[j].myListId[k].id = 0;
                        mySchedule.myTimeSetting[j].myListId[k].state = 0;
                    }
                }
                mySchedule.totalJob = total;

                if (FlashHandler_saveMyJobsInStore())
                {
                    myCronJob_logMyJobs(); 
                    PROTO_getCronJob(1);
                    return true;  
                }
                else
                {
                    log_error("Cronjob setting save fail");
                    return false;
                }
            }
            else 
            {
                log_error("Cronjob setting invalid");
                return false;
            }
        }
        else 
        {
            log_error("Cronjob setting invalid");
            return false;
        }
    }
    else 
    {
        log_error("Cronjob setting invalid");
        return false;
    }
}

void myCronJob_getJobCallbackBleMesh(cJSON* jobObject)
{
    if (cJSON_HasObjectItem(jobObject,"i") && cJSON_HasObjectItem(jobObject,"a") && cJSON_HasObjectItem(jobObject,"s") && cJSON_HasObjectItem(jobObject,"b")) 
    {
        uint8_t index_t = cJSON_GetObjectItem(jobObject,"i")->valueint;
        uint8_t action_t = cJSON_GetObjectItem(jobObject,"a")->valueint;
        uint8_t button_t = cJSON_GetObjectItem(jobObject,"b")->valueint;
        cJSON* schedule_t = cJSON_GetObjectItem(jobObject,"s");

        if (cJSON_HasObjectItem(schedule_t,"e") && cJSON_HasObjectItem(schedule_t,"j") && cJSON_HasObjectItem(schedule_t,"w")) {
            cJSON* job_t = cJSON_GetObjectItem(schedule_t,"j");
            uint8_t size_j = cJSON_GetArraySize(job_t);
            cJSON* wdy_t = cJSON_GetObjectItem(schedule_t,"w");
            uint8_t size_w = cJSON_GetArraySize(wdy_t);

            if ((size_j == 4) && (size_w <= 7) && INDEX_SCHEDULE_VALID_SMARTHIZ(index_t)) {
                if ((action_t == ACTION_ADD) || (action_t == ACTION_DELETE)) {
                    uint8_t ena_t = cJSON_GetObjectItem(schedule_t,"e")->valueint;
                    uint8_t job_detail_t[4] = {0};
                    for (uint8_t i = 0; i < 4; i++)
                    {
                        job_detail_t[i] = cJSON_GetArrayItem(job_t, i)->valueint;
                    }
                    uint8_t wdy_detail_t = 0;
                    for (uint8_t j = 0; j < size_w; j++)
                    {
                        uint8_t data_wdy_temp = cJSON_GetArrayItem(wdy_t, j)->valueint;
                        if (data_wdy_temp < 7) OXII_SET_BIT(wdy_detail_t, data_wdy_temp);
                    }

                    uint8_t result_schedule = 0;
                    switch (action_t)
                    {
                        case ACTION_ADD:
                            result_schedule = BLE_Mesh_setScheduleMesh(index_t-1, ena_t, job_detail_t, wdy_detail_t, button_t);
                            myCronJob_reportStatusConfigSchedule(ACTION_ADD, index_t, result_schedule);
                            break;
                        case ACTION_DELETE:
                            result_schedule = BLE_Mesh_deleteScheduleMesh(index_t-1);
                            myCronJob_reportStatusConfigSchedule(ACTION_DELETE, index_t, result_schedule);
                            break;
                    }
                }
                else {
                    myCronJob_reportStatusConfigSchedule(action_t, index_t, SCH_VALIDATE);
                    log_error("Cronjob setting ble mesh invalid");
                }
            }
            else {
                myCronJob_reportStatusConfigSchedule(action_t, index_t, SCH_VALIDATE);
                log_error("Cronjob setting ble mesh invalid");
            }
        }
        else {
            myCronJob_reportStatusConfigSchedule(action_t, index_t, SCH_VALIDATE);
            log_error("Cronjob setting ble mesh invalid");
        }
    }
    else 
    {
        myCronJob_reportStatusConfigSchedule(0, 0, SCH_VALIDATE);
        log_error("Cronjob setting ble mesh invalid");
    }
}

bool myCronJob_countDownCallback(cJSON* jobObject)
{
    if (cJSON_IsArray(jobObject))
    {
        // check format job trước khi ghi dữ liệu
        uint8_t check_size_job = cJSON_GetArraySize(jobObject);
        if (check_size_job > MAX_SCHEDULE_SETTING)
        {
            log_error("Setting countdown invalid");
            return false;
        }
        
        for (uint8_t i = 0; i < check_size_job; i++)
        {
            cJSON* check_item = cJSON_GetArrayItem(jobObject, i);
            if (cJSON_HasObjectItem(check_item, "r") && cJSON_HasObjectItem(check_item, "v") && cJSON_HasObjectItem(check_item, "c") && cJSON_HasObjectItem(check_item, "t"))
            {
                cJSON* check_item_v = cJSON_GetObjectItem(check_item, "v");
                if (cJSON_IsArray(check_item_v))
                {
                    uint8_t check_size_v = cJSON_GetArraySize(check_item_v);
                    if (check_size_v > NUM_CMD_ARRAY)
                    {
                        log_error("Setting countdown invalid");
                        return false;
                    }
                    else
                    {
                        for (uint8_t j = 0; j < check_size_v; j++)
                        {
                            cJSON* check_item_data_v = cJSON_GetArrayItem(check_item_v, j);
                            if (cJSON_HasObjectItem(check_item_data_v, "lid") && cJSON_HasObjectItem(check_item_data_v, "d"))
                            {
                                // không xử lý
                            }
                            else
                            {
                                log_error("Setting countdown invalid");
                                return false;
                            }
                        }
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
        }

        // sau khi check job ok ghi lại dữ liệu
        uint8_t write_size_job = cJSON_GetArraySize(jobObject);
        myJobCountDown.total = write_size_job;
        for (uint8_t k = 0; k < write_size_job; k++)
        {
            cJSON* write_item = cJSON_GetArrayItem(jobObject, k);
            myJobCountDown.job_countDown[k].state = cJSON_GetObjectItem(write_item, "r")->valueint;
            myJobCountDown.job_countDown[k].time_stamp = cJSON_GetObjectItem(write_item, "c")->valueint;
            myJobCountDown.job_countDown[k].time_set = cJSON_GetObjectItem(write_item, "t")->valueint;

            cJSON* write_item_v = cJSON_GetObjectItem(write_item, "v");
            myJobCountDown.job_countDown[k].num_cmd = cJSON_GetArraySize(write_item_v);
            for (uint8_t t = 0; t < myJobCountDown.job_countDown[k].num_cmd; t++)
            {
                cJSON* write_item_data_v = cJSON_GetArrayItem(write_item_v, t);
                myJobCountDown.job_countDown[k].list_id[t].id = cJSON_GetObjectItem(write_item_data_v, "lid")->valueint;
                myJobCountDown.job_countDown[k].list_id[t].state = cJSON_GetObjectItem(write_item_data_v, "d")->valueint;
            }
        }
        // xóa những job không cài đặt
        for (uint8_t x = write_size_job; x < MAX_SCHEDULE_SETTING; x++)
        {
            myJobCountDown.job_countDown[x].state = 0;
            myJobCountDown.job_countDown[x].time_stamp = 0;
            myJobCountDown.job_countDown[x].time_set = 0;
            myJobCountDown.job_countDown[x].num_cmd = 0;
            for (uint8_t y = 0; y < MAX_SCH_IN_ONE_TIME; y++)
            {
                myJobCountDown.job_countDown[x].list_id[y].id = 0;
                myJobCountDown.job_countDown[x].list_id[y].state = 0;
            }
        }

        if (FlashHandler_saveJobCountDownInStore())
        {
            myCronJob_logJobCountDown(); 
            PROTO_getJobCounDown(1);
            return true;  
        }
        else
        {
            log_error("Job countdown setting save fail");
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

static void myCronJob_taskScheduleBleMesh(void *arg)
{
    uint16_t count_time_set = 0;

    while (s_schedule_bleMesh)
    {
        vTaskDelay(10/portTICK_PERIOD_MS);
        count_time_set++;

        if (count_time_set >= 500) 
        {
            log_warning("time out schedule via ble mesh");
            s_schedule_bleMesh = false;
        }
    }
    
	log_warning("delete task schedule via ble mesh");
    s_taskSchedule_bleMesh = false;
	vTaskDelay(100/portTICK_PERIOD_MS);
	vTaskDelete(NULL);
}

void myCronJob_creatTaskScheduleBleMesh()
{
    if (s_taskSchedule_bleMesh) 
    {
        log_error("Task Schedule Ble Mesh is running");
        return;
    }
    log_warning("creat task schedule via ble mesh");
    s_taskSchedule_bleMesh = true;
    s_schedule_bleMesh = true;
	xTaskCreatePinnedToCore(myCronJob_taskScheduleBleMesh,"taskScheduleBleMesh", 3*1024, (void *)CPU_CORE_1, 5, NULL, CPU_CORE_1);
}

/*******************************************************************************
 * Process Power
 ******************************************************************************/
void myCronJob_resetPower()
{
    if (myCronJob_resetPowerDailyInStore()) 
    {
        log_warning("Reset Power Daily Success");
        MQTT_PublishDataCommon("1", PROPERTY_CODE_ENERGY_CONFIRM);
        if ((dataPowerMcu.pulse != 0) || (dataPowerMcu.wh != 0))
        {
            dataPowerMcu.pulse = 0;
            dataPowerMcu.wh = 0;
            FlashHandler_savePowerInStore();
            log_warning("Reset Power When Server Confirm Success");
        }
    }
    else 
    {
        log_error("Reset Power Daily Fail");
        MQTT_PublishDataCommon("0", PROPERTY_CODE_ENERGY_CONFIRM);
    }
}

void myCronJob_sendDataPowerDaily()
{
    if (checkRealTimeLocal())
    {
        char *bufData = (char*)calloc(1500, sizeof(char));
        char bufSub[70] = "";
        char timeString[40] = "";
        bool checkListPowerDay = true, checkListPowerHour = true;

        *(bufData) = '[';
        sprintf(timeString, "20%02d-%02d-%02d %02d:%02d:%02d", timeLocal.tm_year - 100, timeLocal.tm_mon+1, timeLocal.tm_mday,
                                                                timeLocal.tm_hour, timeLocal.tm_min, timeLocal.tm_sec);
        
        if (timeLocal.tm_hour == 23) checkListPowerDay = myCronJob_savePowerDayNoConfirm(timeString, dataPowerMcu.wh);
        // else checkListPowerHour = myCronJob_savePowerHourNoConfirm(timeString, dataPowerMcu.wh);
            
        for (uint8_t i = 0; i < MAX_POWER_DAILY_DAY; i++)
        {
            if (strcmp(powerDaily_day[i].time, "none") != 0) 
            {
                sprintf(bufSub, "{\"time\":\"%s\",\"power\":%d},", powerDaily_day[i].time, powerDaily_day[i].power);
                strncat(bufData, bufSub, strlen(bufSub));
            }
        }
         
        // for (uint8_t j = 0; j < MAX_POWER_DAILY_HOUR; j++)
        // {
        //     if (strcmp(powerDaily_hour[j].time, "none") != 0) 
        //     {
        //         sprintf(bufSub, "{\"time\":\"%s\",\"power\":%d},", powerDaily_hour[j].time, powerDaily_hour[j].power);
        //         strncat(bufData, bufSub, strlen(bufSub));
        //     }
        // }

        *(bufData + strlen(bufData) -1) = ']'; // replace ',' -> ']'

        MQTT_PublishPowerDaily(bufData);
        free(bufData);
    }
}

bool myCronJob_savePowerHourNoConfirm(char* time, uint32_t power)
{
    // kiểm tra bộ nhớ còn trống không để lưu trữ
    for (uint8_t i = 0; i < MAX_POWER_DAILY_HOUR; i++)
    {
        if (strcmp(powerDaily_hour[i].time, "none") == 0)
        {
            // nếu còn trống bộ nhớ sẽ lưu lại
            strcpy(powerDaily_hour[i].time, time);
            powerDaily_hour[i].power = power;
            FlashHandler_savePowerByHour();
            // reset lại công suất
            dataPowerMcu.pulse = 0;
            dataPowerMcu.wh = 0;
            FlashHandler_savePowerInStore();
            
            log_warning("Write Power By Hour Ok");
            return true;
        }
    }
    // xóa dữ liệu cũ nhất và cập nhật lại dữ liệu mới
    for (uint8_t j = 0; j < (MAX_POWER_DAILY_HOUR - 1); j++)
    {
        strcpy(powerDaily_hour[j].time, powerDaily_hour[j+1].time);
        powerDaily_hour[j].power = powerDaily_hour[j+1].power;
    }
    strcpy(powerDaily_hour[MAX_POWER_DAILY_HOUR-1].time, time);
    powerDaily_hour[MAX_POWER_DAILY_HOUR-1].power = power;
    FlashHandler_savePowerByHour();
    // reset lại công suất
    dataPowerMcu.pulse = 0;
    dataPowerMcu.wh = 0;
    FlashHandler_savePowerInStore();

    log_warning("Update New Power By Hour Ok");
    return false;
}

bool myCronJob_savePowerDayNoConfirm(char* time, uint32_t power)
{
    // kiểm tra bộ nhớ còn trống không để lưu trữ
    for (uint8_t i = 0; i < MAX_POWER_DAILY_DAY; i++)
    {
        if (strcmp(powerDaily_day[i].time, "none") == 0)
        {
            // nếu còn trống bộ nhớ sẽ lưu lại
            strcpy(powerDaily_day[i].time, time);
            powerDaily_day[i].power = power;
            FlashHandler_savePowerByDay();
            // reset lại công suất
            dataPowerMcu.pulse = 0;
            dataPowerMcu.wh = 0;
            FlashHandler_savePowerInStore();
            
            log_warning("Write Power By Day Ok");
            return true;
        }
    }
    // xóa dữ liệu cũ nhất và cập nhật lại dữ liệu mới
    for (uint8_t j = 0; j < (MAX_POWER_DAILY_DAY - 1); j++)
    {
        strcpy(powerDaily_day[j].time, powerDaily_day[j+1].time);
        powerDaily_day[j].power = powerDaily_day[j+1].power;
    }
    strcpy(powerDaily_day[MAX_POWER_DAILY_DAY-1].time, time);
    powerDaily_day[MAX_POWER_DAILY_DAY-1].power = power;
    FlashHandler_savePowerByDay();
    // reset lại công suất
    dataPowerMcu.pulse = 0;
    dataPowerMcu.wh = 0;
    FlashHandler_savePowerInStore();

    log_warning("Update New Power By Day Ok");
    return false;
}

bool myCronJob_resetPowerDailyInStore()
{
    for (uint8_t i = 0; i < MAX_POWER_DAILY_DAY; i++)
    {
        strcpy(powerDaily_day[i].time, "none");
        powerDaily_day[i].power = 0;
    }
    for (uint8_t j = 0; j < MAX_POWER_DAILY_HOUR; j++)
    {
        strcpy(powerDaily_hour[j].time, "none");
        powerDaily_hour[j].power = 0;
    }
    
    if (FlashHandler_savePowerByDay() && FlashHandler_savePowerByHour()) return true;
    else return false;
}

/*******************************************************************************
 * MQTT Funtions
 ******************************************************************************/
void myCronJob_reportStatusConfigSchedule(uint8_t act, uint8_t index, uint8_t status)
{
    char pData[250] = "[]";
    char pubTopicName[100] = {0};

    sprintf(pData, "{\"d\":{\"action\":%d,\"index\":%d,\"status\":%d}}", act, index, status);

    pubTopicFromProductId(g_product_Id,"UP","1",BLE_MESH_F_CRONJOB_SETTING,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);
}

/***********************************************/