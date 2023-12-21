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
#include "MKP_W_Protocol.h"
#include "UartVoice.h"
#include "timeCheck.h"
#include "hlw8012.h"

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
extern struct tm timeLocal;
extern schedule_t mySchedule;
extern infoGetPowerMcu dataPowerMcu;
extern jobPowerDaily powerDaily_hour[MAX_POWER_DAILY_HOUR], powerDaily_day[MAX_POWER_DAILY_DAY];

/*******************************************************************************
 * Variables
 ******************************************************************************/
my_jobs_t myJobs;

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void myCronJob_init()
{
    myCronJob_copyOldData();
    FlashHandler_getMyJobsInStore();
    FlashHandler_getSizeMyJobs();
    myCronJob_resetSeconds();
}

void myCronJob_copyOldData()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_SCHEDULE,&myJobs))
    {
        printf("got data old Jobs OK\n");
        char bufMainJob[1500] = "";
        if(myJobs.numJob == 0)
        {
            strcpy(bufMainJob,"{\"d\":{\"total\":0,\"sch\":[]}}");
        }
        else 
        {
            sprintf(bufMainJob,"{\"d\":{\"total\":%d,\"sch\":[", myJobs.numJob);
            char bufSubJob[150] = "";
            for (uint8_t cnt_job = 0; cnt_job < myJobs.numJob; cnt_job++) 
            {
                sprintf(bufSubJob,"{\"e\":%d,\"j\":\"%s\",\"d\":[",myJobs.jobList[cnt_job].isActive,myJobs.jobList[cnt_job].job);
                char bufSub[25] = "";
                for(uint8_t cnt_cmdJob = 0; cnt_cmdJob < myJobs.jobList[cnt_job].numCmd; cnt_cmdJob++)
                {
                    sprintf(bufSub,"{\"lid\":%d,\"d\":%d},", myJobs.jobList[cnt_job].cmds[cnt_cmdJob].lid,myJobs.jobList[cnt_job].cmds[cnt_cmdJob].state);
                    strcat(bufSubJob, bufSub);
                }
                bufSubJob[strlen(bufSubJob) - 1] = '\0'; //remove ','
                strcat(bufSubJob, "]},");
                strcat(bufMainJob, bufSubJob);
            }
            bufMainJob[strlen(bufMainJob) - 1] = '\0'; //remove ','
            strcat(bufMainJob, "]}}");
        }

        cJSON *oldDataCronjob = cJSON_Parse(bufMainJob);
        if (oldDataCronjob == NULL)
        {
            log_info("CJSON_Parse unsuccess!");
            return;
        }
        cJSON* oldCronJobList = cJSON_GetObjectItem(oldDataCronjob,"d");
		if(myCronJob_getJobCallback(oldCronJobList) == true)
		{
            printf("copy data old Jobs OK\n");
            FlashHandler_eraseData(NAMESPACE_GENARAL, KEY_SCHEDULE);
		}
        cJSON_Delete(oldCronJobList);
    }
}

void myCronJob_resetSeconds()
{
    for (uint8_t rst_sch = 0; rst_sch < mySchedule.totalJob; rst_sch++)
	{
		mySchedule.myTimeSetting[rst_sch].second = 0;
	}
    if (FlashHandler_saveMyJobsInStore()) log_warning("Reset Seconds Power Success");
    else log_error("Reset Seconds Power Fail");
    myCronJob_logMyJobs();
}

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
            if (FlashHandler_savePowerInStore()) log_warning("Reset Enegery When Server Confirm Success");
            else log_error("Reset Enegery When Server Confirm Fail");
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
    if (timeLocal.tm_year > (2016 - 1900))
    {
        char *bufData = (char*)calloc(1500, sizeof(char));
        char bufSub[70] = "";
        char timeString[40] = "";
        bool checkListPowerDay = true, checkListPowerHour = true;

        *(bufData) = '[';
        sprintf(timeString, "20%02d-%02d-%02d %02d:%02d:%02d", timeLocal.tm_year - 100, timeLocal.tm_mon+1, timeLocal.tm_mday,
                                                                timeLocal.tm_hour, timeLocal.tm_min, timeLocal.tm_sec);
        
        if (timeLocal.tm_hour == 23) checkListPowerDay = myCronJob_savePowerDayNoConfirm(timeString, dataPowerMcu.wh);
        else checkListPowerHour = myCronJob_savePowerHourNoConfirm(timeString, dataPowerMcu.wh);
            
        for (uint8_t i = 0; i < MAX_POWER_DAILY_DAY; i++)
        {
            if (strcmp(powerDaily_day[i].time, "none") != 0) 
            {
                sprintf(bufSub, "{\"time\":\"%s\",\"power\":%d},", powerDaily_day[i].time, powerDaily_day[i].power);
                strncat(bufData, bufSub, strlen(bufSub));
            }
        }
         
        for (uint8_t j = 0; j < MAX_POWER_DAILY_HOUR; j++)
        {
            if (strcmp(powerDaily_hour[j].time, "none") != 0) 
            {
                sprintf(bufSub, "{\"time\":\"%s\",\"power\":%d},", powerDaily_hour[j].time, powerDaily_hour[j].power);
                strncat(bufData, bufSub, strlen(bufSub));
            }
        }

        *(bufData + strlen(bufData) -1) = ']'; // replace ',' -> ']'

        MQTT_PublishPowerDaily(bufData);
        free(bufData);
    }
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
    if (find_weekday == NULL) {
        log_warning("Day: %s Weekday_Setting: %s Result: NULL", find_day, timeWday);
        return false;
    }
    else {
        log_warning("Day: %s Weekday_Setting: %s Result: %s", find_day, timeWday, find_weekday);
        return true;
    }
}

void myCronJob_reportJobCurrent(int job_idx)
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

void myCronJob_reportAllJob()
{
    char bufMainJob[1500] = "";
    if(mySchedule.totalJob == 0)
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
    MQTT_publishWithData(bufMainJob, PRO_CODE_F_CRONJOB_SETTING);
}

void myCronJob_logMyJobs()
{
    printf("Log Job Info: %d Jobs\n", mySchedule.totalJob);
    if(mySchedule.totalJob > 0)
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
            if(total >= 0)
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
                        if(numCmd == 0 || numCmd > NUM_CMD_ARRAY)
                        {
                            return false;
                        }
                        mySchedule.myTimeSetting[i].numCommand = numCmd;
                        for(uint8_t cmdIdx = 0; cmdIdx < numCmd; cmdIdx++)
                        {
                            cJSON* itemCmd = cJSON_GetArrayItem(arrayCmd, cmdIdx);
                            if(cJSON_HasObjectItem(itemCmd, "lid") && cJSON_HasObjectItem(itemCmd, "d"))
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
                for(uint8_t j = total; j < MAX_SCHEDULE_SETTING; j++)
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

/***********************************************/