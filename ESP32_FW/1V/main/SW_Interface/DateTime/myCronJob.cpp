#include "myCronJob.h"
#include "Global.h"
#include "cron.h"
#include "jobs.h"
#include "FlashHandle.h"
#include "MqttHandler.h"
#include "MKP_W_Protocol.h"
#include "UartVoice.h"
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
#define TIME_ONE_HOUR   3600000//3600000 //ms
#define JOB_PWR_MONITOR "0-1 59 23 * * *" //23h59p hang ngay
my_jobs_t myJobs = {0};
cron_job * jobs[MAX_NUM_CRONJOB] = {0};
cron_job * jobPwrMonitor = NULL;
bool taskjobrun = false;

/*for check cronjob*/
bool isNeedCheckJobInOneHour = false;
bool isJobRunningCheck = false;
bool isInOneHourRightNow = false;
bool confirmSendDataPowerDaily = false;
int lastIdxJustRun = -1;
uint8_t idxCurrentJobNeedCheck = 0;
uint32_t timeStartNeedCheckJob = 0;
uint32_t timeUntilInOneHourRightNow = 0;
uint32_t lastTimeCheckedRightNow = 0;
extern infoGetPowerMcu dataPowerMcu;

bool cron_job_checkSchNoRepeat(char *data_sch)
{
    char *second, *minute, *hour, *dayOfMonth, *month, *dayOfWeek;
    char  job_temp[30];

    strcpy(job_temp, data_sch);
    second = strtok(job_temp, " "); minute = strtok(NULL, " "); hour = strtok(NULL, " ");
    dayOfMonth = strtok(NULL, " "); month = strtok(NULL, " "); dayOfWeek = strtok(NULL, " ");

    if ((strcmp(second, "?") == 0) || (strcmp(second, "*") == 0)) return false;
    else if ((strcmp(minute, "?") == 0) || (strcmp(minute, "*") == 0)) return false;
    else if ((strcmp(hour, "?") == 0) || (strcmp(hour, "*") == 0)) return false;
    else if ((strcmp(dayOfMonth, "?") == 0) || (strcmp(dayOfMonth, "*") == 0)) return false;
    else if ((strcmp(month, "?") == 0) || (strcmp(month, "*") == 0)) return false;
    else if (strcmp(dayOfWeek, "?") != 0) return false;
    else return true;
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
        sprintf(bufJob,"{\"d\":{\"e\":%d,\"j\":\"%s\",\"d\":[",myJobs.jobList[job_idx].isActive,myJobs.jobList[job_idx].job);
        char bufSub[25] = "";
        for(uint8_t j = 0; j < myJobs.jobList[job_idx].numCmd; j++)
        {
            sprintf(bufSub,"{\"lid\":%d,\"d\":%d},", myJobs.jobList[job_idx].cmds[j].lid,myJobs.jobList[job_idx].cmds[j].state);
            strcat(bufJob, bufSub);
        }
        bufJob[strlen(bufJob) - 1] = '\0'; //remove ','
        strcat(bufJob, "]}}");
    }
    MQTT_publishWithData(bufJob, PRO_CODE_F_JOBCURRENT);
}
void cron_job_reportAllJob()
{
    char bufMainJob[1000] = "";
    if(myJobs.numJob == 0)
    {
        strcpy(bufMainJob,"{\"d\":{\"total\":0,\"sch\":[]}}");
    }
    else 
    {
        sprintf(bufMainJob,"{\"d\":{\"total\":%d,\"sch\":[", myJobs.numJob);
        char bufSubJob[100] = "";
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
    MQTT_publishWithData(bufMainJob, PRO_CODE_F_CRONJOB_SETTING);
}
void cron_job_sendDataPowerDaily()
{
    confirmSendDataPowerDaily = true;
    uartVoice_sendGetEnergy();
    vTaskDelay(5000/ portTICK_RATE_MS);
    dataPowerMcu.pulse = 0;
    dataPowerMcu.wh = 0;
    FlashHandler_savePowerInStore();
    confirmSendDataPowerDaily = false;
}
void cron_job_pwrMonitor_callback(cron_job *job)
{
  /* DO YOUR WORK IN HERE */
    time_t now;
    struct tm timeinfo;
    char buffer[256],buffer2[256];
    int buffer_len = 256;
    time(&now);
    localtime_r(&now, &timeinfo);
    strftime(buffer, buffer_len, "%c", &timeinfo);
    localtime_r(&(job->next_execution), &timeinfo);
    strftime(buffer2, buffer_len, "%c", &timeinfo);
    printf("CALLBACK PWR MONITOR\n AT TIME: %s SHOULD RUN AT: %s WITH DATA: %d \n", buffer,buffer2,(unsigned int)job->data);
    // printf("time: %d-%d-%d\n", timeinfo.tm_mday,timeinfo.tm_mon+1,timeinfo.tm_year);
    //uartMcu_sendGetPowerDaily(timeinfo.tm_mday, timeinfo.tm_mon+1, timeinfo.tm_year);
    if (!confirmSendDataPowerDaily) cron_job_sendDataPowerDaily();
    return;
}
void cron_job_timer_callback(cron_job *job)
{
  /* DO YOUR WORK IN HERE */
    time_t now;
    struct tm timeinfo;
    char buffer[256],buffer2[256];
    int buffer_len = 256;
    time(&now);
    localtime_r(&now, &timeinfo);
    strftime(buffer, buffer_len, "%c", &timeinfo);
    localtime_r(&(job->next_execution), &timeinfo);
    strftime(buffer2, buffer_len, "%c", &timeinfo);
    printf("CALLBACK TIMER\n AT TIME: %s SHOULD RUN AT: %s WITH DATA: %d \n", buffer, buffer2, (unsigned int)job->data);
    uint8_t idx = (unsigned int)job->data;
    printf("%d. \"%s\" (%d): \n", idx, myJobs.jobList[idx].job, myJobs.jobList[idx].isActive);
    if (myJobs.jobList[idx].isActive)
    {
        for(uint8_t j = 0; j < myJobs.jobList[idx].numCmd; j++)
        {
            printf("[%d]- id: %d state: %d\n", j, myJobs.jobList[idx].cmds[j].lid, myJobs.jobList[idx].cmds[j].state);
            uartVoice_sendSwitchState(myJobs.jobList[idx].cmds[j].lid, myJobs.jobList[idx].cmds[j].state);
            MQTT_PublishActivityLog(myJobs.jobList[idx].cmds[j].lid, myJobs.jobList[idx].cmds[j].state, "schedule");
            vTaskDelay(25/ portTICK_RATE_MS);
        }
        printf("\n");
        if (cron_job_checkSchNoRepeat(myJobs.jobList[idx].job)) {
            myJobs.jobList[idx].isActive = 0;
            FlashHandler_saveMyJobsInStore();
        }
        cron_job_reportJobCurrent(idx);
        cron_job_reportAllJob();
    }
}
extern bool g_isMqttConnected;
void myCronjob_checkPwrMonitorFirtTime()
{
    static bool isFirstTime = true;
    if(isFirstTime && g_isMqttConnected)
    {
        isFirstTime = false;
        time_t now;
        struct tm timeinfo;
        char buffer[256];
        int buffer_len = 256;
        time(&now);
        localtime_r(&now, &timeinfo);
        strftime(buffer, buffer_len, "%c", &timeinfo);
        printf("get pwrMonitor first time: %d-%d-%d\n", timeinfo.tm_mday,timeinfo.tm_mon+1,timeinfo.tm_year);
        //uartMcu_sendGetPowerDaily(timeinfo.tm_mday, timeinfo.tm_mon+1, timeinfo.tm_year);
    }
}
bool needUpdatePower = false;
void myCronjob_checkPwrMonitorWhenWarning()
{
    if(needUpdatePower && g_isMqttConnected)
    {
        needUpdatePower = false;
        time_t now;
        struct tm timeinfo;
        char buffer[256];
        int buffer_len = 256;
        time(&now);
        localtime_r(&now, &timeinfo);
        strftime(buffer, buffer_len, "%c", &timeinfo);
        if (timeinfo.tm_year > (2016 - 1900))
        {
            printf("get pwrMonitor when warning: %d-%d-%d\n", timeinfo.tm_mday,timeinfo.tm_mon+1,timeinfo.tm_year);
            //uartMcu_sendGetPowerDaily(timeinfo.tm_mday, timeinfo.tm_mon+1, timeinfo.tm_year);
        }
    }
}

void test_cron_job_sample_callback(cron_job *job)
{
  /* DO YOUR WORK IN HERE */
    time_t now;
    struct tm timeinfo;
    char buffer[256],buffer2[256];
    int buffer_len = 256;
    time(&now);
    localtime_r(&now, &timeinfo);
    strftime(buffer, buffer_len, "%c", &timeinfo);
    localtime_r(&(job->next_execution), &timeinfo);
    strftime(buffer2, buffer_len, "%c", &timeinfo);
    printf("CALLBACK RUNNED AT TIME: %s SHOULD RUN AT: %s WITH DATA: %d \n", buffer,buffer2,(unsigned int)job->data);
    return;
}


/*luu y: jobs sau khi goi destroy thi chi free heap, k gan = null, nen gan jobs = null de sau kiem tra jobs da co hay chua
khi goi cac ham nhu cron_job_has_loaded,cron_job_load_expression,cron_job_schedule,unschedule*/
void test_cronjob_cmd(uint8_t cmd)
{
    if(cmd == 1)
    {
        cron_job_destroy(jobs[0]);
        printf("node num: %d, is NULL: %s\n", cron_job_node_count(), jobs[0] == NULL? "true":"false" );     
    }
    else if(cmd == 2)
    {
        jobs[0]=cron_job_create("* * * * * *",test_cron_job_sample_callback,(void *)0);
        printf("job has load: %d\n",cron_job_has_loaded(jobs[0]));
        printf("node num: %d\n", cron_job_node_count());
    }
    else if(cmd == 3)
    {
        cron_job_destroy(jobs[0]);
        cron_job_destroy(jobs[1]);
        // cron_job_destroy(jobs[2]);
        jobs[0] = NULL;
        jobs[1] = NULL;
        // jobs[2] = NULL;
        printf("node num: %d\n", cron_job_node_count());     
    }
    else if(cmd == 4)
    {
        // jobs[0]=cron_job_create("0 * 12 * * *",test_cron_job_sample_callback,(void *)0);
        // jobs[1]=cron_job_create("*/30 * * * * *",test_cron_job_sample_callback,(void *)100);
        // jobs[2]=cron_job_create("*/10 * * * * *",test_cron_job_sample_callback,(void *)1000);
        // printf("node num: %d\n", cron_job_node_count());
        // cron_start();
        // log_info("cron job task started");
        myCronJob_scheduleAllJob();
    }
    else if(cmd == 5)
    {
        //jobs[0] phai khac null thi moi goi ham nay, tuc la da duoc create
        if(cron_job_load_expression(jobs[0],"") != 0)
        {
            cron_job_unschedule(jobs[0]); //truoc do co the jobs voi expression cu da dc schedule
        }
        else{
            cron_job_schedule(jobs[0]);
        }
        printf("job has load: %d\n",cron_job_has_loaded(jobs[0]));
        printf("node num: %d, is NULL: %s\n", cron_job_node_count(), jobs[0] == NULL? "true":"false" );   

    }
    else if(cmd == 6)
    {
        //jobs[0] phai khac null thi moi goi ham nay, tuc la da duoc create
        if(!cron_job_has_loaded(jobs[0]))       //neu da co thi, neu muon ghi de thi nen remove (hoac unschedule, check lai) roi load expression moi
        {
            cron_job_load_expression(jobs[0],"*/2 * * * * *");
            cron_job_schedule(jobs[0]);                 //goi ham schedule se tinh dc thoi diem next_execution tiep theo can chay, dong thoi insert vao list schedule dang co de list linked_link_state.first ->den job som nhat co the duoc thuc thi
            printf("schedule\n");
        }
        else
        {
            cron_job_unschedule(jobs[0]);
            printf("unschedule\n");
            cron_job_load_expression(jobs[0],"*/2 * * * * *");
            cron_job_schedule(jobs[0]);
            printf("schedule\n");
        }

        printf("job has load: %d\n",cron_job_has_loaded(jobs[0]));
        printf("node num: %d, is NULL: %s\n", cron_job_node_count(), jobs[0] == NULL? "true":"false" );   

    }
}
void test_cron_job_task()
{
    jobs[0]=cron_job_create("* * * * * *",test_cron_job_sample_callback,(void *)0);
    // jobs[1]=cron_job_create("*/30 * * * * *",test_cron_job_sample_callback,(void *)100);
    // jobs[2]=cron_job_create("*/10 * * * * *",test_cron_job_sample_callback,(void *)1000);
    printf("node num: %d\n", cron_job_node_count());

    // jobs[2]=cron_job_create("0/10 13-30 22 ? 8 MON",test_cron_job_sample_callback,(void *)1000);
    cron_start();
    log_info("test cron job task started");
//   vTaskDelay((running_seconds * 1000) / portTICK_PERIOD_MS); // This is just to emulate a delay between the calls
//   cron_stop();
//   cron_job_clear_all();
}

void myCronJob_logMyJobs()
{
    printf("log job info: %d jobs\n",myJobs.numJob);
    if(myJobs.numJob > 0)
    {
        for (uint8_t i = 0; i < myJobs.numJob; i++)
        {
            printf("%d. \"%-30s\" (%d):\n", i, myJobs.jobList[i].job, myJobs.jobList[i].isActive);
            for(uint8_t j = 0; j < myJobs.jobList[i].numCmd; j++)
            {
                printf("  [%d]- id: %d state: %d\n", j, myJobs.jobList[i].cmds[j].lid, myJobs.jobList[i].cmds[j].state);
            }
            printf("\n");
        } 
    }
}
void myCronJob_init()
{
    memset(jobs, 0, MAX_NUM_CRONJOB * sizeof(jobs[0])); //set = NULL
    uint32_t size = FlashHandler_getSizeMyJobs();
    if(size == sizeof(old_my_jobs_t))
    {
        //size old, migrate sang new hoac bo luon, ghi de
        printf("old size job, now use new size\n");
        FlashHandler_saveMyJobsInStore();
        FlashHandler_getSizeMyJobs();
    }
    if(size != sizeof(my_jobs_t))
    {
        printf("size job change, now use new size\n");
        FlashHandler_saveMyJobsInStore();
    }
    if(!FlashHandler_getMyJobsInStore())
    {
        FlashHandler_saveMyJobsInStore();
    }
    myCronJob_logMyJobs();
}   

/*co 2 cach: 
1 la destroy all job da create, sau do create lai
2 la k can destroy, check jobs nao chua create (null) thi create, da create thi check hasloadexpression, sau do loadexpression moi va schedule

cach 1 dang create destroy lien tuc anh huong den schedule time wait va task gi do
nen su dung cach2, cai nao k co coi nhu chay format fail
*/
void myCronJob_stopAll()
{
    cron_job_destroy(jobPwrMonitor);
    cron_job_destroy(jobs[0]);
    cron_job_destroy(jobs[1]);
    cron_job_destroy(jobs[2]);
    // jobs[0] = NULL;
    // jobs[1] = NULL;
    // jobs[2] = NULL;
    cron_stop();
    // cron_job_clear_all();
    printf("node num: %d\n", cron_job_node_count());  
    if(jobPwrMonitor != NULL)           
    {
        // cron_job_destroy(jobPwrMonitor);
        jobPwrMonitor = NULL;
    }
    for(uint8_t i = 0; i < MAX_NUM_CRONJOB; i++)
    {
        if(jobs[i] != NULL)
        {
            // cron_job_destroy(jobs[i]);
            jobs[i] = NULL;  //neu check cac ham nhu loadexpression
        }
    }

}

//giam lai thoi gian job truoc 1 tieng -> tam thoi bo qua k dung nua vi tru 1 tieng lien quan den luc 00h->23h ngay hom truoc, phai tru ca ngay (phuc tap)
bool util_replaceFormat(char* oldFormat, char* newFormat, uint16_t lenNewFormat)
{
    if(strlen(oldFormat) > 29) return false;
    memset(newFormat, 0, lenNewFormat);
    uint8_t lastPtr = 0;
    uint8_t idxSpace = 0;
    for(uint8_t i = 0; i < strlen(oldFormat); i++)
    {
        char bufHour[10] = {0};
        memset(bufHour,0,10);
        uint8_t hour = 0;
        if(oldFormat[i] == ' ')
        {  
            idxSpace++;
            if(idxSpace == 1)
            {
                continue;
            }
            if(idxSpace == 2)
            {
                memcpy(newFormat,oldFormat,i+1); //cpy den dau space
                lastPtr = i+1;
            }
            if(idxSpace == 3)
            {
                memcpy(bufHour,&oldFormat[lastPtr],i-lastPtr); //cpy hour
                hour = atoi(bufHour);
                // printf("hour int: %d, hour str: %s\n",hour, bufHour);
                if(hour == 0)
                {
                    hour = 23;
                }
                else {
                    hour--;
                }
                sprintf(bufHour,"%d",hour);
                if((strlen(newFormat) + strlen(bufHour)) > lenNewFormat)
                {
                    return false;
                }
                strcat(newFormat,bufHour);
                //done
                strcat(newFormat,&oldFormat[i]);
                break;            
            }

        }
        if(oldFormat[i] == ',' && idxSpace == 2)
        {
            memcpy(bufHour,&oldFormat[lastPtr],i-lastPtr); //cpy hour
            hour = atoi(bufHour);
            // printf("hour int: %d, hour str: %s\n",hour, bufHour);
            if(hour == 0)
            {
                hour = 23;
            }
            else {
                hour--;
            }
            sprintf(bufHour,"%d,",hour);
            if((strlen(newFormat) + strlen(bufHour)) > lenNewFormat)
            {
                return false;
            }
            strcat(newFormat,bufHour);
            lastPtr = i+1;
        }
    }
    printf("%s\n",oldFormat);

    printf("%s\n\n",newFormat);
    return true;
}

//do tru di 1 hour nen neu co job trong <= 1hour tinh tu thoi diem hien tai, cron se k chay dc job do, nen phai check manual
void myCron_checkJobRightNow(int justIdx)
{
    cron_expr expression;
    const char *error = NULL;
    time_t timeuntilShortest = 3600;
    bool haveShorter3600 = false;
    for(uint8_t i = 0; i < myJobs.numJob; i++)
    {
        error = NULL;
        if(myJobs.jobList[i].isActive == 0)
        {
            continue;
        }
        memset(&expression, 0, sizeof(expression));
        cron_parse_expr((const char*)(myJobs.jobList[i].job), &expression, &error);
        if(error != NULL)
        {
            printf("job parse fail\n");
            continue;
        }
        //parse ok
        time_t now;
        time(&now);
        time_t timeuntil = 0;

        timeuntil = cron_next(&expression, now) - now;

        if(timeuntil <= 3600)        //1hour
        {
            haveShorter3600 = true;
            // if((int)i == justIdx)
            // {
            //     printf("job had running, so ignore\n");
            //     continue;
            // }
            if(timeuntil > timeuntilShortest)
            {
                continue;
            }
            // if(justIdx >= 0)
            // {
            //     if(timeuntil < timeUntilInOneHourRightNow)
            //     {
            //         printf("job had running, so ignore 1\n");
            //         continue;
            //     }
            // }
            timeuntilShortest = timeuntil;
            isInOneHourRightNow = true;
            timeUntilInOneHourRightNow = timeuntil;
            idxCurrentJobNeedCheck = i;
            isNeedCheckJobInOneHour = true;
            timeStartNeedCheckJob = (uint32_t)(esp_log_timestamp() - (TIME_ONE_HOUR - timeuntil*1000));
            printf("have job right now in one hour: idx %d, time start: %u, timeuntil: %ld, time current: %u\n",i,timeStartNeedCheckJob, timeuntil, esp_log_timestamp());
        }
    }
    if(haveShorter3600 == false)
    {
        lastIdxJustRun = -1;
    }

}
/*trong contask se check lien tuc seconds_until_next_execution delay
nen la khi insert 1 job ma next_execution -now be hon delay hien tai thi se k chay ngay
nen se sua lib de break khoi delay nay luon de check lai
*/
bool isStart = false;
void myCronJob_scheduleAllJob()
{
    isNeedCheckJobInOneHour = false;
    bool allDone = true;
    uint8_t acticeCnt = 0;
    uint8_t idx  = 0;
    for(uint8_t i = 0; i < MAX_NUM_CRONJOB; i++)
    {
        if(idx < myJobs.numJob)
        {
            if(jobs[i] == NULL && myJobs.jobList[i].isActive == 1)
            {
                jobs[i] = cron_job_create(myJobs.jobList[idx].job,cron_job_timer_callback,(void*)(int)idx);
                printf("create new %d\n", idx);
                acticeCnt++;
            }
            else if(jobs[i] == NULL && myJobs.jobList[i].isActive == 0)
            {
                jobs[i] = cron_job_create("",cron_job_timer_callback,(void*)(int)idx); //will fail, tam thoi k destroy
                printf("unload %d\n",idx);
            }
            else if(jobs[i] != NULL && myJobs.jobList[i].isActive == 1)
            {
                if(!cron_job_has_loaded(jobs[i]))               //replace cai unload
                {
                    cron_job_load_expression(jobs[i],myJobs.jobList[idx].job);
                    cron_job_schedule(jobs[i]);                 
                    printf("schedule %d\n",idx);
                    jobs[i]->data = (void*)(int)idx;
                }
                else                                           //replace cai has load
                {   
                    cron_job_unschedule(jobs[i]);           
                    printf("unschedule %d\n", idx);
                    cron_job_load_expression(jobs[i],myJobs.jobList[idx].job);
                    cron_job_schedule(jobs[i]);
                    printf("schedule %d\n",idx);
                    jobs[i]->data = (void*)(int)idx;
                }
                acticeCnt++;
              
            }
            else
            {
                if(cron_job_has_loaded(jobs[i]))
                {
                    cron_job_unschedule(jobs[i]);
                    printf("unschedule %d\n", idx);
                    cron_job_load_expression(jobs[i],"");
                }
            }
            idx++;
        }
        else
        {
            if(jobs[i] == NULL )
            {
                jobs[i] = cron_job_create("",cron_job_timer_callback,(void*)(int)i); //will fail, tam thoi k destroy
                printf("unload %d\n",i);
            }
            else
            {
                // if(cron_job_has_loaded(jobs[i]))
                // {
                    cron_job_unschedule(jobs[i]); // unschedule
                    printf("unschedule %d\n", i);
                    cron_job_load_expression(jobs[i],"");
                    jobs[i]->data = (void*)(int)i;
                // }
            }
        }
    }
    printf("node num: %d\n", cron_job_node_count());
    // lastIdxJustRun = -1;
    // myCron_checkJobRightNow(lastIdxJustRun);
    cron_restart();
 
    if(acticeCnt == 0)
    {
        allDone = false;
    }
    PROTO_getCronJob(allDone? SW_JOB_VALUE_OK : SW_JOB_VALUE_FAIL);
}
void myCronJob_start()  //sau khi co time, call only onetime
{
    jobPwrMonitor = cron_job_create(JOB_PWR_MONITOR,cron_job_pwrMonitor_callback,(void *)0); //tam thoi de 1 cai de task job co first job
    printf("node num: %d\n", cron_job_node_count());
    cron_start();
    log_info("cron job task started, size a job %d",sizeof(one_job_t));
    myCronJob_scheduleAllJob();
    taskjobrun = true;
}

/*
			{"d":
                {
                    "total":<max=10>,
                    "sch":[
                            {"e":<1/0>,"j":"<cronjob>",
                                "d":[{"lid":<1/2/3/4>, "d":<0/1>}] 
                            }
                    ]
                }
            }
				*/
bool myCronJob_getJobCallback(cJSON* jobObject)
{
    if(cJSON_HasObjectItem(jobObject, "total") && cJSON_HasObjectItem(jobObject, "sch"))
    {
        uint8_t total = cJSON_GetObjectItem(jobObject,"total")->valueint;
        if(total > MAX_NUM_CRONJOB) {
            //
            return false;
        }
        cJSON* sch = cJSON_GetObjectItem(jobObject,"sch");
        if(cJSON_GetArraySize(sch) == total)
        {
            bool isNew = false;
            if(total > 0)
            {
                for(uint8_t i = 0; i < total; i++)
                {
                    cJSON* item = cJSON_GetArrayItem(sch, i);
                    if(cJSON_HasObjectItem(item,"e") && cJSON_HasObjectItem(item,"j") && cJSON_HasObjectItem(item,"d"))
                    {
                        char* job;
                        job = cJSON_GetObjectItem(item, "j")->valuestring;
                        if(strlen(job) > MAC_LEN_CHAR_JOB -1) {
                            //
                            return false;
                        }
                        if(cJSON_GetObjectItem(item, "e")->valueint != myJobs.jobList[i].isActive)
                        {
                            isNew = true;
                            myJobs.jobList[i].isActive = cJSON_GetObjectItem(item, "e")->valueint;
                        }                       
                        if(strcmp(myJobs.jobList[i].job,job) != 0)
                        {
                            isNew = true;
                            strcpy(myJobs.jobList[i].job,job);
                        }   


                        cJSON* arrayCmd = cJSON_GetObjectItem(item,"d");
                        if(arrayCmd->type != cJSON_Array)
                        {
                            return false;
                        }
                        uint8_t numCmd = cJSON_GetArraySize(arrayCmd);
                        if(numCmd == 0 || numCmd > 4)
                        {
                            return false;
                        }
                        if(numCmd != myJobs.jobList[i].numCmd)
                        {
                            isNew = true;
                            myJobs.jobList[i].numCmd = numCmd;
                        }
                        for(uint8_t cmdIdx = 0; cmdIdx < numCmd; cmdIdx++)
                        {
                            cJSON* itemCmd = cJSON_GetArrayItem(arrayCmd, cmdIdx);
                            if(cJSON_HasObjectItem(itemCmd, "lid") && cJSON_HasObjectItem(itemCmd, "d"))
                            {
                                uint8_t lid = cJSON_GetObjectItem(itemCmd, "lid")->valueint;
                                uint8_t state = cJSON_GetObjectItem(itemCmd, "d")->valueint;
                                if(lid != myJobs.jobList[i].cmds[cmdIdx].lid)
                                {
                                    myJobs.jobList[i].cmds[cmdIdx].lid = lid;
                                    isNew = true;
                                }
                                if(state != myJobs.jobList[i].cmds[cmdIdx].state)
                                {
                                    myJobs.jobList[i].cmds[cmdIdx].state = state;
                                    isNew = true;
                                }
                            }   
                        }

                    }
                    else return false;
                }
                for(uint8_t j = total; j < MAX_NUM_CRONJOB; j++)
                {
                    myJobs.jobList[j].isActive = 0;
                    strcpy(myJobs.jobList[j].job, "");
                    myJobs.jobList[j].numCmd = 0;
                }
            }
            if(total != myJobs.numJob)
            {
                isNew = true;
            }
            if(!isNew)
            {
                printf("all job setting is exist\n");          
            }   
            if((myJobs.numJob == 0 && total == 0) || !isNew)
            {
                PROTO_getCronJob(SW_JOB_VALUE_OK);
                return true;
            }
            myJobs.numJob = total;
            if(FlashHandler_saveMyJobsInStore())
            {
                //need re schedule cronjob
               myCronJob_logMyJobs(); 
               if(taskjobrun){
                  myCronJob_scheduleAllJob();
                  return true;  
               } 
            }

        }

    }
    return false;
}
