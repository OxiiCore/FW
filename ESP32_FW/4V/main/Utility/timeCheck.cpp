
#include "timeCheck.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "esp_timer.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "FlashHandle.h"
#include "Wifi_handler.h"
#include "MqttHandler.h"
#include "remoteControl.h"
#include "IRrecord.h"
#include "MKP_W_Protocol.h"
#include "BLE_handler.h"

#define TAG "time_check"

extern bool begin_active_device, end_active_device;
extern char g_product_Id[30];
bool checkStateIrSendCmd = false;
bool checkEndCmdIR = false;
uint8_t maxTimeEndCmdIr = 0;

esp_timer_handle_t periodic_timer, IR_test_timer, IR_send_timer, BLE_timer;
infoDataActiveDevice_t wait_time_active, time_actived;

const esp_timer_create_args_t periodic_timer_args = {
    .callback = &activeDevice,
    /* name is optional, but may help identify the timer when debugging */
    .name = "periodic"
};

const esp_timer_create_args_t IR_timer_test_factory = {
    .callback = &remoteControl_IrTestFactory,
    /* name is optional, but may help identify the timer when debugging */
    .name = "testIR"
};

const esp_timer_create_args_t IR_timer_send_cmd = {
    .callback = &irCountTimeSendCmd,
    /* name is optional, but may help identify the timer when debugging */
    .name = "irSend"
};

const esp_timer_create_args_t BLE_timer_blink_led = {
    .callback = &bleCountTimeBlinkLed,
    /* name is optional, but may help identify the timer when debugging */
    .name = "bleBlinkLed"
};

uint32_t elapsedTime(uint32_t newTime,uint32_t oldTime)
{
	if(newTime >= oldTime)
	{
		return (newTime - oldTime);
	}else
	{
		return (newTime + (0xffffffff - oldTime) + 1);
	}
}

bool timeIsAfter(uint32_t newTime,uint32_t oldTime)
{
	return (elapsedTime(newTime , oldTime) < 100000)? true:false;
}

void timerIrTestFactoryStart()
{
	ESP_ERROR_CHECK(esp_timer_create(&IR_timer_test_factory, &IR_test_timer));
	ESP_ERROR_CHECK(esp_timer_start_periodic(IR_test_timer, 1000)); // a periodic timer which will run every 1ms
	ESP_LOGW(TAG, "Start timer test IR");
}

void timerIrTestFactoryStop()
{
	ESP_ERROR_CHECK(esp_timer_stop(IR_test_timer));
    ESP_ERROR_CHECK(esp_timer_delete(IR_test_timer));
	ESP_LOGW(TAG, "Stop timer test IR");
}

void timerActiveDeviceStart()
{
	ESP_ERROR_CHECK(esp_timer_create(&periodic_timer_args, &periodic_timer));
	ESP_ERROR_CHECK(esp_timer_start_periodic(periodic_timer, 1000000)); // a periodic timer which will run every 1s
	ESP_LOGW(TAG, "Start timer active device");
}

void timerActiveDeviceStop()
{
	ESP_ERROR_CHECK(esp_timer_stop(periodic_timer));
    ESP_ERROR_CHECK(esp_timer_delete(periodic_timer));
	ESP_LOGW(TAG, "Stop timer active device");
}

void timerIrSendCmdStart()
{
	ESP_ERROR_CHECK(esp_timer_create(&IR_timer_send_cmd, &IR_send_timer));
	ESP_ERROR_CHECK(esp_timer_start_periodic(IR_send_timer, 100000)); // a periodic timer which will run every 100ms
	ESP_LOGW(TAG, "Start timer IR send command");
}

void timerIrSendCmdStop()
{
	ESP_ERROR_CHECK(esp_timer_stop(IR_send_timer));
    ESP_ERROR_CHECK(esp_timer_delete(IR_send_timer));
	ESP_LOGW(TAG, "Stop timer IR send command");
}

void timerBleBlinkLedStart()
{
	ESP_ERROR_CHECK(esp_timer_create(&BLE_timer_blink_led, &BLE_timer));
	ESP_ERROR_CHECK(esp_timer_start_periodic(BLE_timer, 100000)); // a periodic timer which will run every 100ms
	ESP_LOGW(TAG, "Start timer BLE blink led");
}

void timerBleBlinkLedStop()
{
	ESP_ERROR_CHECK(esp_timer_stop(BLE_timer));
    ESP_ERROR_CHECK(esp_timer_delete(BLE_timer));
	ESP_LOGW(TAG, "Stop timer BLE blink led");
}

void activeDevice(void* arg)
{
	if (!begin_active_device){
		wait_time_active.second++;
    	if (wait_time_active.second == 60) {
        	wait_time_active.second = 0;
        	wait_time_active.minute++;
    	}
    	if (wait_time_active.minute == 60) {
        	wait_time_active.minute = 0;
        	wait_time_active.hour++;
    	}
		if (wait_time_active.hour == 48){
			char data[50] = "{\"time\":\"00:00:00\",\"confirm\":\"0\"}";
			begin_active_device = true; 					// sau 48h sẽ kích hoạt bảo hành
			Flash_saveBeginActive();
			Flash_saveWaitTimeActive();
			MQTT_PublishTimeActiveDevice(data);
			ESP_LOGW(TAG, "Device used enough 48h");
		}
	}
	else {
		time_actived.second++;
    	if (time_actived.second == 60) {
        	time_actived.second = 0;
        	time_actived.minute++;
    	}
    	if (time_actived.minute == 60) {
        	time_actived.minute = 0;
        	time_actived.hour++;
    	}
		if (end_active_device){
			char data[50];
			sprintf(data,"{\"time\":\"%d:%02d:%02d\",\"confirm\":\"1\"}", time_actived.hour, time_actived.minute, time_actived.second);
			MQTT_PublishTimeActiveDevice(data);
			Flash_saveEndActived();
			Flash_saveTimeActived();
			ESP_LOGI(TAG, "Device SN: %s actived success", g_product_Id);
			ESP_LOGI(TAG, "End timer active device");
			timerActiveDeviceStop();
		}
		else if ((time_actived.hour % 2) == 0 && (time_actived.minute == 0) && (time_actived.second == 0)) {
				updateInfoActiveDevice();
				Flash_saveTimeActived();
			}
	}
}

void updateInfoActiveDevice()
{
	char data[50];			
	sprintf(data,"{\"time\":\"%d:%02d:%02d\",\"confirm\":\"0\"}", time_actived.hour, time_actived.minute, time_actived.second);
	MQTT_PublishTimeActiveDevice(data);
}

void Flash_loadDataActiveDevice()
{
	FlashHandler_getData(NAME_BEGIN_ACTIVE_DEVICE, KEY_ACTIVE_DEVICE, &begin_active_device);
	FlashHandler_getData(NAME_END_ACTIVE_DEVICE, KEY_ACTIVE_DEVICE, &end_active_device);
	FlashHandler_getData(NAME_WAIT_TIME_ACTIVE, KEY_ACTIVE_DEVICE, &wait_time_active);
	FlashHandler_getData(NAME_SAVE_TIME_ACTIVE, KEY_ACTIVE_DEVICE, &time_actived);
	printf("Begin: %d,time wait active: %d:%d:%d\n",begin_active_device, wait_time_active.hour, wait_time_active.minute, wait_time_active.second);
	printf("End: %d,time actived: %d:%d:%d\n", end_active_device, time_actived.hour, time_actived.minute, time_actived.second);
}

bool Flash_saveBeginActive()
{
    if (FlashHandler_setData(NAME_BEGIN_ACTIVE_DEVICE, KEY_ACTIVE_DEVICE, &begin_active_device, sizeof(begin_active_device))){
        ESP_LOGI(TAG, "Set begin active success");
		return true;
    }
    else {
        ESP_LOGE(TAG, "Set begin active fail");
		return false;
    }
}

bool Flash_saveEndActived()
{
    if (FlashHandler_setData(NAME_END_ACTIVE_DEVICE, KEY_ACTIVE_DEVICE, &end_active_device, sizeof(end_active_device))){
        ESP_LOGI(TAG, "Set end actived success");
		return true;
    }
    else {
        ESP_LOGE(TAG, "Set end actived fail");
		return false;
    }
}

bool Flash_saveWaitTimeActive()
{
    if (FlashHandler_setData(NAME_WAIT_TIME_ACTIVE, KEY_ACTIVE_DEVICE, &wait_time_active, sizeof(wait_time_active))){
        ESP_LOGI(TAG, "Set wait time active success");
		return true;
    }
    else {
        ESP_LOGE(TAG, "Set wait time active fail");
		return false;
    }
}

bool Flash_saveTimeActived()
{
    if (FlashHandler_setData(NAME_SAVE_TIME_ACTIVE, KEY_ACTIVE_DEVICE, &time_actived, sizeof(time_actived))){
        ESP_LOGI(TAG, "Set time actived success");
		return true;
    }
    else {
        ESP_LOGE(TAG, "Set time actived fail");
		return false;
    }
}

void irCountTimeSendCmd(void* arg)
{
	maxTimeEndCmdIr++;
	if (checkEndCmdIR || (maxTimeEndCmdIr >= 30))
	{
		maxTimeEndCmdIr = 0;
		checkEndCmdIR = false;
		checkStateIrSendCmd = false;
		timerIrSendCmdStop();
	}
}

bool checIrSendCommand()
{
	if (checkStateIrSendCmd) return true;
	else {
		checkStateIrSendCmd = true;
		timerIrSendCmdStart();
		return false;
	}
}
