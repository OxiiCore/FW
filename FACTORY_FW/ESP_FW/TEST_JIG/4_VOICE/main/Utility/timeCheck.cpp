/**
 ******************************************************************************
 * @file    timeCheck.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "timeCheck.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "esp_timer.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "FlashHandler.h"
#include "Wifi_handler.h"
#include "MqttHandler.h"
#include "remoteControl.h"
#include "IRrecord.h"
#include "SMT_Protocol.h"
#include "BLE_handler.h"
#include "myCronJob.h"
#include "UartVoice.h"
#include "UartTouch.h"
#include "BLE_Mesh_handler.h"
#include "BLE_Mesh_flash.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "time_check"

#ifndef DISABLE_LOG_ALL
#define TIME_CHECK_LOG_INFO_ON
#endif

#ifdef TIME_CHECK_LOG_INFO_ON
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
extern bool begin_active_device, end_active_device;
extern bool g_isMqttConnected;
extern char g_product_Id[30];
extern ble_mesh_info_provision info_provision;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool reset_schedule = false;
struct tm timeLocal;
schedule_t mySchedule;
schedule_ble_mesh_t mySchedule_mesh[MAX_SCHEDULE_SETTING] = {0};
schCountDown_t myJobCountDown;
infoDataActiveDevice_t wait_time_active, time_actived;

/*******************************************************************************
 * Declare Timer
 ******************************************************************************/
esp_timer_handle_t periodic_timer, schedule_timer;

const esp_timer_create_args_t periodic_timer_args = {
    .callback = &activeDevice,
    /* name is optional, but may help identify the timer when debugging */
    .name = "periodic"
};

const esp_timer_create_args_t my_schedule = {
    .callback = &mySheduleExecute,
    /* name is optional, but may help identify the timer when debugging */
    .name = "mySchedule"
};

/*******************************************************************************
 * Init & Deinit Timer
 ******************************************************************************/
void timerActiveDeviceStart()
{
	ESP_ERROR_CHECK(esp_timer_create(&periodic_timer_args, &periodic_timer));
	ESP_ERROR_CHECK(esp_timer_start_periodic(periodic_timer, 1000000)); // a periodic timer which will run every 1s
	log_warning("Start timer active device");
}

void timerActiveDeviceStop()
{
	ESP_ERROR_CHECK(esp_timer_stop(periodic_timer));
    ESP_ERROR_CHECK(esp_timer_delete(periodic_timer));
	log_warning("Stop timer active device");
}

void myScheduleStart()
{
	ESP_ERROR_CHECK(esp_timer_create(&my_schedule, &schedule_timer));
	ESP_ERROR_CHECK(esp_timer_start_periodic(schedule_timer, 1000000)); // a periodic timer which will run every 1s
	log_warning("Start timer schedule");
}

void myScheduleStop()
{
	ESP_ERROR_CHECK(esp_timer_stop(schedule_timer));
    ESP_ERROR_CHECK(esp_timer_delete(schedule_timer));
	log_warning("Stop timer schedule");
}

/*******************************************************************************
 * Timer Active Device
 ******************************************************************************/
void activeDevice(void* arg)
{
	if (!begin_active_device)
	{
		wait_time_active.second++;
    	if (wait_time_active.second == 60) 
		{
        	wait_time_active.second = 0;
        	wait_time_active.minute++;
    	}
    	if (wait_time_active.minute == 60) 
		{
        	wait_time_active.minute = 0;
        	wait_time_active.hour++;
    	}
		if (wait_time_active.hour == 48)
		{
			// sau 48h sẽ kích hoạt bảo hành
			begin_active_device = true;
			Flash_saveBeginActive();
			Flash_saveWaitTimeActive();
			log_warning("Device used enough 48h");
			updateInfoActiveDevice();
		}
	}
	else 
	{
		time_actived.second++;
    	if (time_actived.second == 60) 
		{
        	time_actived.second = 0;
        	time_actived.minute++;
    	}
    	if (time_actived.minute == 60) 
		{
        	time_actived.minute = 0;
        	time_actived.hour++;
    	}
		if (end_active_device)
		{
			Flash_saveEndActived();
			Flash_saveTimeActived();
			log_info("Device SN: %s actived success", g_product_Id);
			log_info("End timer active device");
			updateInfoActiveDevice();
			timerActiveDeviceStop();
		}
		else if ((time_actived.hour % 2) == 0 && (time_actived.minute == 0) && (time_actived.second == 0)) 
		{
			updateInfoActiveDevice();
			Flash_saveTimeActived();
		}
	}
}

/*******************************************************************************
 * Timer Schedule
 ******************************************************************************/
void mySheduleExecute(void* arg)
{
	// chạy lịch kiểu thông thường
	for (uint8_t sch_count = 0; sch_count < mySchedule.totalJob; sch_count++)
	{
		if (mySchedule.myTimeSetting[sch_count].stateActive == 1)
		{
			if ((mySchedule.myTimeSetting[sch_count].hour == timeLocal.tm_hour) && (mySchedule.myTimeSetting[sch_count].minute == timeLocal.tm_min) && (timeLocal.tm_sec < 10))
			{
				if (myCronJob_checkSchNoRepeat(mySchedule.myTimeSetting[sch_count].dayOfMonth, mySchedule.myTimeSetting[sch_count].month, mySchedule.myTimeSetting[sch_count].dayOfWeek))
				{
					uint8_t temp_mday = atoi(mySchedule.myTimeSetting[sch_count].dayOfMonth);
					uint8_t temp_month = atoi(mySchedule.myTimeSetting[sch_count].month);
					if ((temp_mday == timeLocal.tm_mday) && (temp_month == (timeLocal.tm_mon + 1)))
					{
						log_warning("Schedule No Repeat");
						for (uint8_t cnt_cmd = 0; cnt_cmd < mySchedule.myTimeSetting[sch_count].numCommand; cnt_cmd++)
						{
							uartTouch_sendSwitchState(mySchedule.myTimeSetting[sch_count].myListId[cnt_cmd].id, mySchedule.myTimeSetting[sch_count].myListId[cnt_cmd].state, true);
							vTaskDelay(10/ portTICK_RATE_MS);
						}
						mySchedule.myTimeSetting[sch_count].stateActive = 0;
						vTaskDelay(20/ portTICK_RATE_MS);
						myCronJob_reportJobCurrent(sch_count);
					}
				}
				else if (myCronJob_checkAlwayRepeat(mySchedule.myTimeSetting[sch_count].dayOfMonth, mySchedule.myTimeSetting[sch_count].month, mySchedule.myTimeSetting[sch_count].dayOfWeek))
				{
					if (mySchedule.myTimeSetting[sch_count].second == 0)
					{
						log_warning("Schedule Alway Repeat");
						for (uint8_t cnt_cmd = 0; cnt_cmd < mySchedule.myTimeSetting[sch_count].numCommand; cnt_cmd++)
						{
							uartTouch_sendSwitchState(mySchedule.myTimeSetting[sch_count].myListId[cnt_cmd].id, mySchedule.myTimeSetting[sch_count].myListId[cnt_cmd].state, true);
							vTaskDelay(10/ portTICK_RATE_MS);
						}
						mySchedule.myTimeSetting[sch_count].second = 1;
						vTaskDelay(20/ portTICK_RATE_MS);
						myCronJob_reportJobCurrent(sch_count);
					}
				}
				else if (myCronJob_checkWeekDayRepeat(mySchedule.myTimeSetting[sch_count].dayOfMonth, mySchedule.myTimeSetting[sch_count].month, mySchedule.myTimeSetting[sch_count].dayOfWeek))
				{
					if (mySchedule.myTimeSetting[sch_count].second == 0)
					{
						if (myCronJob_findWeekday(mySchedule.myTimeSetting[sch_count].dayOfWeek, timeLocal.tm_wday))
						{
							log_warning("Schedule Weekday Repeat");
							for (uint8_t cnt_cmd = 0; cnt_cmd < mySchedule.myTimeSetting[sch_count].numCommand; cnt_cmd++)
							{
								uartTouch_sendSwitchState(mySchedule.myTimeSetting[sch_count].myListId[cnt_cmd].id, mySchedule.myTimeSetting[sch_count].myListId[cnt_cmd].state, true);
								vTaskDelay(10/ portTICK_RATE_MS);
							}
							mySchedule.myTimeSetting[sch_count].second = 1;
							vTaskDelay(20/ portTICK_RATE_MS);
							myCronJob_reportJobCurrent(sch_count);
						}
					}
				}
			}
		}
	}

	// chạy lịch kiểu mesh
	for (uint8_t sch_mesh = 0; sch_mesh < MAX_SCHEDULE_SETTING; sch_mesh++)
	{
		if (mySchedule_mesh[sch_mesh].enable == true)
		{
			if ((mySchedule_mesh[sch_mesh].job.hour == timeLocal.tm_hour) && (mySchedule_mesh[sch_mesh].job.minute == timeLocal.tm_min) && (timeLocal.tm_sec < 10))
			{
				switch (mySchedule_mesh[sch_mesh].type)
				{
					case SCH_TYPE_NO_REPEAT:
						if (mySchedule_mesh[sch_mesh].no_repeat == false) 
						{
							mySchedule_mesh[sch_mesh].no_repeat = true;
							mySchedule_mesh[sch_mesh].enable = false;
    						BLE_Mesh_saveInfoScheduleMesh();
							uartTouch_sendStateSum(mySchedule_mesh[sch_mesh].bt_sum);
							uartTouch_updateButtonSum(mySchedule_mesh[sch_mesh].bt_sum);
							BLE_Mesh_logInfoScheduleMesh();
						}
						break;
					case SCH_TYPE_ALWAY:
						if (mySchedule_mesh[sch_mesh].no_repeat == false) 
						{
							mySchedule_mesh[sch_mesh].no_repeat = true;
							uartTouch_sendStateSum(mySchedule_mesh[sch_mesh].bt_sum);
							uartTouch_updateButtonSum(mySchedule_mesh[sch_mesh].bt_sum);
							BLE_Mesh_logInfoScheduleMesh();
						}
						break;
					case SCH_TYPE_CONDITION:
						if (mySchedule_mesh[sch_mesh].no_repeat == false) 
						{
							if (mySchedule_mesh[sch_mesh].weekday[timeLocal.tm_wday] == 1)
							{
								mySchedule_mesh[sch_mesh].no_repeat = true;
								uartTouch_sendStateSum(mySchedule_mesh[sch_mesh].bt_sum);
								uartTouch_updateButtonSum(mySchedule_mesh[sch_mesh].bt_sum);
								BLE_Mesh_logInfoScheduleMesh();
							}
						}
						break;
				}
			}

		}
	}
	
	// reset schedule daily (23h59)
	if ((timeLocal.tm_hour == 23) && (timeLocal.tm_min == 59))
	{
		if ((timeLocal.tm_sec) < 10 && !reset_schedule)
		{
			reset_schedule = true;
		}
		else if ((timeLocal.tm_sec) > 30 && reset_schedule) 
		{
			reset_schedule = false;
			myCronJob_resetSeconds();
			myCronJobBleMesh_resetNoRepeat();
		}
	}
}

/*******************************************************************************
 * Flash Handle Functions
 ******************************************************************************/
void Flash_loadDataActiveDevice()
{
	FlashHandler_getData(NAME_BEGIN_ACTIVE_DEVICE, KEY_ACTIVE_DEVICE, &begin_active_device);
	FlashHandler_getData(NAME_END_ACTIVE_DEVICE, KEY_ACTIVE_DEVICE, &end_active_device);
	FlashHandler_getData(NAME_WAIT_TIME_ACTIVE, KEY_ACTIVE_DEVICE, &wait_time_active);
	FlashHandler_getData(NAME_SAVE_TIME_ACTIVE, KEY_ACTIVE_DEVICE, &time_actived);
	
	printf("/**********---------- Program Start ----------**********/\n");
	printf("State_Begin: [%s] -> Time_Wait_Active: \"%d:%d:%d\"\n", begin_active_device == true ? "Yes" : "No", 
																		wait_time_active.hour, 
																		wait_time_active.minute, 
																		wait_time_active.second);
	printf("State_End: [%s] -> Time_Actived: \"%d:%d:%d\"\n", end_active_device == true ? "Yes" : "No", 
																		time_actived.hour, 
																		time_actived.minute, 
																		time_actived.second);
	printf("/**********-----------------------------------**********/\n");
}

bool Flash_saveBeginActive()
{
    if (FlashHandler_setData(NAME_BEGIN_ACTIVE_DEVICE, KEY_ACTIVE_DEVICE, &begin_active_device, sizeof(begin_active_device))){
        log_info("Set begin active success");
		return true;
    }
    else {
        log_error("Set begin active fail");
		return false;
    }
}

bool Flash_saveEndActived()
{
    if (FlashHandler_setData(NAME_END_ACTIVE_DEVICE, KEY_ACTIVE_DEVICE, &end_active_device, sizeof(end_active_device))){
        log_info("Set end actived success");
		return true;
    }
    else {
        log_error("Set end actived fail");
		return false;
    }
}

bool Flash_saveWaitTimeActive()
{
    if (FlashHandler_setData(NAME_WAIT_TIME_ACTIVE, KEY_ACTIVE_DEVICE, &wait_time_active, sizeof(wait_time_active))){
        log_info("Set wait time active success");
		return true;
    }
    else {
        log_error("Set wait time active fail");
		return false;
    }
}

bool Flash_saveTimeActived()
{
    if (FlashHandler_setData(NAME_SAVE_TIME_ACTIVE, KEY_ACTIVE_DEVICE, &time_actived, sizeof(time_actived))){
        log_info("Set time actived success");
		return true;
    }
    else {
        log_error("Set time actived fail");
		return false;
    }
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
bool checkRealTimeLocal()
{
	if (timeLocal.tm_year > (2023 - 1900)) {
		return true;
	}
	else {
		return false;
	}
}

void updateInfoActiveDevice()
{
	char data[50];			
	sprintf(data,"{\"time\":\"%d:%02d:%02d\",\"confirm\":\"%d\"}", time_actived.hour, time_actived.minute, time_actived.second, end_active_device);
	MQTT_PublishTimeActiveDevice(data);
	nodeSendActiveDeviceViaBleMesh();
}

void nodeSendActiveDeviceViaBleMesh()
{
	if ((info_provision.state_gateway == NODE_NORMAL) && (g_isMqttConnected == false))
	{
		uint8_t data_send[7] = {0};
		// tid
		data_send[0] = TID_UP_ACTIVE_DEVICE;
		// end active device
		data_send[1] = end_active_device;
		// hour
		data_send[2] = (time_actived.hour) & 0xff;
		data_send[3] = (time_actived.hour>>8) & 0xff;
		data_send[4] = (time_actived.hour>>16) & 0xff;
		data_send[5] = (time_actived.hour>>24) & 0xff;
		// minute
		data_send[6] = time_actived.minute;

		BLE_Mesh_nodeSendArrayToGateway(data_send, sizeof(data_send), 0);
	}
}

/***********************************************/