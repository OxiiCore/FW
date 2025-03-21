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
#include "Touch.h"
#include "timeCheck.h"
#include "BLE_Mesh_handler.h"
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
extern schedule_ble_mesh_t mySchedule_mesh[MAX_SCHEDULE_SETTING];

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
    BLE_Mesh_loadInfoScheduleMesh();
    myCronJobBleMesh_resetNoRepeat();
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
	xTaskCreatePinnedToCore(myCronJob_taskScheduleBleMesh, "taskScheduleBleMesh", 3*1024, (void *)CPU_CORE_1, 5, NULL, CPU_CORE_1);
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