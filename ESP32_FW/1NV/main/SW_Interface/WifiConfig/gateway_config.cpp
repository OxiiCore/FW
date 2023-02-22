/**
 ******************************************************************************
 * @file    Smarthome_HT_Gateway_W\main\gateway_config.c
 * @author  Makipos Co.,LTD.
 * @version 1.0
 * @date    Sep 25, 2017
 * @brief
 * @history
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "gateway_config.h"
#include "BLE_handler.h"
#include "Wifi_handler.h"
#include "HttpHandler.h"
#include "OutputControl.h"
#include "FlashHandle.h"
#include "esp32/rom/rtc.h"
#include "UART_Handler.h"
#include "OTA_http.h"
#include "MqttHandler.h"
#include "UartVoice.h"
#include "wifi_repeater.h"
#include "timeCheck.h"
#include "WatchDog.h"
#include "remoteControl.h"
/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define GATEWAY_CONFIG_TAG "GATEWAY_CONFIG"
#define TOUCH_PRESS_TIMEOUT 15 //second
/*******************************************************************************
 * Prototypes
 ******************************************************************************/
//
/*******************************************************************************
 * External Variables
 ******************************************************************************/
extern bool g_bleConfigConnected;
extern bool g_enTest;
extern bool needSendFirmVer;
extern dataInfoWifiRepeater_t infoWifiRepeater;
extern bool returnConfigWifi;
extern bool begin_active_device;
extern uint32_t g_user_ID;
/*******************************************************************************
* Variables
******************************************************************************/
bool isWifiCofg;
bool isHardReset = false;
bool g_newInfoWifiPass = false;
bool endProcessBuffer = false;
bool check_userId = false;
dataInfoWifiDisconnect infoWifiDisconnect;
int userIdTemp = 0;
/*******************************************************************************
 * BLE handler Call back
 ******************************************************************************/
void GatewayConfig_haveWifiFromBLE(char *ssid, char *password)
{
	if (!check_userId)
    {
        ESP_LOGE(GATEWAY_CONFIG_TAG, "Check User ID Fail\n");
		BLE_sentToMobile(BLE_MES_USER_FALSE);
        return;
    }
	g_newInfoWifiPass = true;
	ESP_LOGI(GATEWAY_CONFIG_TAG, "Have wifi, ssid: %s, password %s\n", ssid, password);
	Wifi_startConnect(ssid, password);
}

void GatewayConfig_haveUserInfo(const char *userID)
{
	ESP_LOGI(GATEWAY_CONFIG_TAG, "User ID: %s\n", userID);
	userIdTemp =  atoi(userID);
	if (GatewayConfig_checkUserId(userIdTemp))
	{
		printf("Check User ID OK\n");
		check_userId = true;
	}
	else
	{
		printf("Check User ID Fail\n");
		check_userId = false;
	}
	// char *userStr = (char *)calloc(50, 1);
	// memcpy(userStr, userID, strlen(userID));
	// Http_addDeviceToUser(userStr);
}

bool GatewayConfig_checkUserId(int user_ID)
{
	if (user_ID < 0)
	{
		ESP_LOGE(GATEWAY_CONFIG_TAG, "User ID Invalid\n");
		BLE_sentToMobile(BLE_MES_USER_FALSE);
		return false;
	}
	else if (g_user_ID == 0)
	{
		ESP_LOGW(GATEWAY_CONFIG_TAG, "User ID Yet Setting\n");
		BLE_sentToMobile(BLE_MES_USER_OK);
		return true;
	}
	else if (g_user_ID != user_ID)
	{
		ESP_LOGE(GATEWAY_CONFIG_TAG, "User ID Incorrect\n");
		BLE_sentToMobile(BLE_MES_USER_FALSE);
		return false;
	}
	else
	{
		ESP_LOGI(GATEWAY_CONFIG_TAG, "User ID Correct\n");
		BLE_sentToMobile(BLE_MES_USER_OK);
		return true;
	}
}

void GatewayConfig_removeUser(uint32_t user_ID)
{
	printf("User ID: %u\n", user_ID);
	if (user_ID <= 0)
	{
		printf("User ID Invalid\n");
		MQTT_PublishUserData(g_user_ID, 0);
	}
	else if (user_ID != g_user_ID) 
	{
		printf("User ID Incorrect\n");
		MQTT_PublishUserData(g_user_ID, 0);
	}
	else 
	{
		printf("User ID Correct\n");
		MQTT_PublishUserData(g_user_ID, 1);
		FlashHandler_resetUserSetting();
	}
}

// void GatewayConfig_addDeviceToUserDone(int result)
// {
// 	if (result < 0)
// 	{
// 		ESP_LOGE(GATEWAY_CONFIG_TAG, "Can't add device to user\n");
// 		BLE_sentToMobile(BLE_MES_USER_FALSE);
// 	}
// 	else if (result == 200)
// 	{
// 		ESP_LOGI(GATEWAY_CONFIG_TAG, "add this device to user success\n");
// 		BLE_sentToMobile(BLE_MES_USER_OK);
// 	}
// 	else if (result == 409)
// 	{
// 		ESP_LOGI(GATEWAY_CONFIG_TAG, "user alredy have this device\n");
// 		BLE_sentToMobile(BLE_MES_USER_EXIST);
// 	}
// 	vTaskDelay(10000 / portTICK_RATE_MS);
// 	isWifiCofg = false;
// 	ESP_resetChip(); // for test ---------------------------------------------
// }

void GatewayConfig_receivedBleDone()
{
	printf("received BLE done\n");
	uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
	if (infoWifiRepeater.checkFactoryDefault)
	{
		ESP_LOGW(GATEWAY_CONFIG_TAG,"Device Add User Success");
		infoWifiRepeater.checkFactoryDefault = false;
		Flash_saveInfoRepeater();
		g_user_ID = (uint32_t) userIdTemp; // khi thiết bị chưa có user id sẽ lưu lại user id
		FlashHandler_saveUserData();
	}
	else if (isWifiCofg || returnConfigWifi || infoWifiDisconnect.confirmWifiDisconnect)
	{
		returnConfigWifi = false;
        Flash_saveReturnConfigWifi();
		if (infoWifiDisconnect.confirmWifiDisconnect) 
        {
			ESP_LOGW(GATEWAY_CONFIG_TAG,"End process time out wifi disconnect");
            infoWifiDisconnect.confirmWifiDisconnect = false;
			vTaskDelay(1000/ portTICK_RATE_MS);
			if (infoWifiDisconnect.wifiMode == 1) // nếu mode wifi trước khi time out config wifi đang repeater thì sẽ return repeater
            {
				ESP_LOGW(GATEWAY_CONFIG_TAG,"Return wifi repeater");
                infoWifiRepeater.check_wifiRepeater = true;
                Flash_saveInfoRepeater();
            }
            infoWifiDisconnect.wifiMode = 0;
            Flash_saveInfoWifiDisconnect();
        }
	}
	if (infoWifiRepeater.changeWifi_Buffer) // sau khi chuyển mode wifi để cấu hình lại wifi,cầu hình thành công sẽ chuyển về mode repeater
	{
		isWifiCofg = false;
		endProcessBuffer = true;
		return;
	}
	ESP_resetChip();
}

void GatewayConfig_receivedHardResetDone()
{
	printf("received hard reset done\n");
	uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
	ESP_resetChip();
}

/*******************************************************************************
 * Wifi handler Call back
 ******************************************************************************/
extern bool state_bleWifi;
void GatewayConfig_wifiConnectDone()
{
	printf("wifi connect done\n");
	if (isWifiCofg || returnConfigWifi || infoWifiRepeater.checkFactoryDefault || infoWifiDisconnect.confirmWifiDisconnect)
	{
		if(g_newInfoWifiPass)
		{
			ESP_LOGW(GATEWAY_CONFIG_TAG,"Have a new info wifi");
			state_bleWifi = true;
			BLE_sentToMobile(BLE_MES_WIFI_OK);
		}
		else if (infoWifiDisconnect.confirmWifiDisconnect) 
        {
			// khi có wifi trở lại sẽ kết thúc task xử lý quá trình mất kết nối
            ESP_LOGW(GATEWAY_CONFIG_TAG,"End process time out wifi disconnect");
            infoWifiDisconnect.confirmWifiDisconnect = false;
			vTaskDelay(1000/ portTICK_RATE_MS);
            if (infoWifiDisconnect.wifiMode == 1) // nếu mode wifi trước khi time out config wifi đang repeater thì sẽ return repeater
            {
                infoWifiDisconnect.wifiMode = 0;
                Flash_saveInfoWifiDisconnect();
				ESP_LOGW(GATEWAY_CONFIG_TAG,"Return wifi repeater");
                infoWifiRepeater.check_wifiRepeater = true;
                Flash_saveInfoRepeater();
                ESP_resetChip();
            }
            else 
            {
                infoWifiDisconnect.wifiMode = 0;
                Flash_saveInfoWifiDisconnect();
            }
        }
	}
}
/************************************************
 * Application functions
 ************************************************/
void GatewayConfig_init()
{
	printf("gateway config init\n");
	if (returnConfigWifi || infoWifiRepeater.checkFactoryDefault) 
	{
		ESP_LOGW(GATEWAY_CONFIG_TAG, "Mode Config wifi is running");
		return;
	}
	else if (isWifiCofg)
	{
		BLE_reAdvertising();
		ESP_LOGW(GATEWAY_CONFIG_TAG, "Config wifi is running");
		return;
	}
	MQTT_PublishBlufi(1, 0);
	vTaskDelay(1000/ portTICK_RATE_MS);
	isWifiCofg = true;
}

void GatewayConfig_hardResetInit()
{
	printf("Hard Reset Init\n");
	if (isHardReset)
	{
		ESP_LOGW(GATEWAY_CONFIG_TAG, "Hard Reset is running");
		return;
	}
	isHardReset = true;
	BLE_startModeHardReset();
}

void GatewayConfig_hardResetInfo(const char *hardReset)
{
	if (strcmp(hardReset, HARD_RESET_KEY_WORD) != 0)
	{
		printf("Key Word Incorrect\n");
		BLE_sentToMobile(BLE_MES_RESET_FALSE);
		return;
	}
	FlashHandler_resetUserSetting();
	printf("Hard Reset Done\n");
	vTaskDelay(1000/ portTICK_RATE_MS);
	BLE_sentToMobile(BLE_MES_RESET_OK);
}

extern bool waitScanWifiComplete;
extern bool getInfoWifiMobileToEsp;
extern uint8_t *wifi_list_char_str;
static void task_checkStatusWifi(void *arg)
{
	uint16_t count_time = 0;
	uint32_t timeOutCheckStatusWifi = 0;
	uint32_t timeCountRetryConnect = 0;
	uint32_t timeOutConfigWifi_20s = 0;
	bool retryConnectWhenHaveNewWifi = false;
	
	ESP_LOGW(GATEWAY_CONFIG_TAG,"Begin task check status wifi disconnect");
	while (infoWifiDisconnect.confirmWifiDisconnect)
	{
		// nếu đang ở model config wifi or hard reset thì delete task
		if (isWifiCofg || returnConfigWifi || infoWifiRepeater.checkFactoryDefault || isHardReset) break;
		// sau khi nhận được new wifi cho phép retry connect liên tục để kết nối tới server cho tới khi time out
		if (retryConnectWhenHaveNewWifi && check_userId) // check User ID,nếu false thì không cần retry connect
        {
            if (timeCountRetryConnect == 0) timeCountRetryConnect = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeCountRetryConnect) > WIFI_RECONNECT_NEW_WIFI)
            {
                if (!state_bleWifi) Wifi_retryToConnect(); // khi có kết nối thì không cần retry connect
                timeCountRetryConnect = xTaskGetTickCount();
            }
        }
		// khi config wifi,nếu đang ở mode repeater thì tắt repeater rồi mới chuyển mode config wifi
		if (infoWifiRepeater.check_wifiRepeater)
        {
            ESP_LOGW(GATEWAY_CONFIG_TAG,"Turn-off repeater when time out disconnect wifi");
            infoWifiRepeater.check_wifiRepeater = false;
            Flash_saveInfoRepeater();
            ESP_resetChip();
        }
		// khi time out = 0,cho phép chạy scan wifi
		if (timeOutCheckStatusWifi == 0)
		{
			Wifi_startConfigMode();
			timeOutCheckStatusWifi = xTaskGetTickCount();
			g_newInfoWifiPass = false;
		}
		// khi có list wifi,phát BLE truy cập cả 2 profiles A,B
		if (g_haveWifiList)
		{
			BLE_start();
			g_haveWifiList = false;
			waitScanWifiComplete = true;
		}
		// khi có new wifi call back wifi start connect
		if (g_haveNewSsid)
        {
            g_haveNewSsid = false;
            GatewayConfig_haveWifiFromBLE(g_new_ssid, g_new_pwd);
			Wifi_saveConfigWifiRepeater();
			retryConnectWhenHaveNewWifi = true;
        }
		// kiểm tra xem mobile có gửi thông tin ssid,password hay không
		if (getInfoWifiMobileToEsp) 
		{
            if (timeOutConfigWifi_20s == 0) timeOutConfigWifi_20s = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeOutConfigWifi_20s) > TIME_OUT_GET_DATA_WIFI) 
            {
                uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
                ESP_LOGW(GATEWAY_CONFIG_TAG,"can't connect to wifi,restart...\n");
                for (uint8_t i = 0; i < 5; i++)
                {
                    Out_setLedWifi(COLOR_WIFI_YELLOW);
					vTaskDelay(200/ portTICK_RATE_MS);
					Out_setLedWifi(COLOR_WIFI_NONE);
					vTaskDelay(200/ portTICK_RATE_MS);
                }
                ESP_resetChip();
            }
        }
		vTaskDelay(10/ portTICK_RATE_MS);
		count_time++;
		if (count_time >= 6000)
		{
			ESP_LOGW(GATEWAY_CONFIG_TAG,"Time out wifi disconnect");
			count_time = 0;
		}
	}
	
	count_time = 0;
	timeOutCheckStatusWifi = 0;
	free(wifi_list_char_str);
	ESP_LOGW(GATEWAY_CONFIG_TAG,"Delete task check status wifi disconnect");
	vTaskDelay(100/portTICK_PERIOD_MS);
	vTaskDelete(NULL);
}

void GatewayConfig_processWifiDisconnect()
{
	xTaskCreate(task_checkStatusWifi,"task_checkStatusWifi", 4*1024, NULL, 5, NULL);
}

bool Flash_saveReturnConfigWifi()
{
    if (FlashHandler_setData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi, sizeof(returnConfigWifi))){
        ESP_LOGI(GATEWAY_CONFIG_TAG, "Set return config wifi success");
		return true;
    }
    else {
        ESP_LOGE(GATEWAY_CONFIG_TAG, "Set return config wifi fail");
		return false;
    }
}

void Flash_loadReturnConfigWifi()
{
    FlashHandler_getData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi);
	printf("Wifi_Return: %d\n", returnConfigWifi);
}

bool Flash_saveInfoWifiDisconnect()
{
    if (FlashHandler_setData(NAMESPACE_TIME_OUT_WIFI_DISCONNECT, KEY_TIME_OUT_WIFI_DISCONNECT, &infoWifiDisconnect, sizeof(infoWifiDisconnect))){
        ESP_LOGI(GATEWAY_CONFIG_TAG, "Set info wifi disconnect success");
		return true;
    }
    else {
        ESP_LOGE(GATEWAY_CONFIG_TAG, "Set info wifi disconnect wifi fail");
		return false;
    }
}

void Flash_loadInfoWifiDisconnect()
{
    FlashHandler_getData(NAMESPACE_TIME_OUT_WIFI_DISCONNECT, KEY_TIME_OUT_WIFI_DISCONNECT, &infoWifiDisconnect);
    printf("Wifi_Disconnect: %d,Mode: %s\n", infoWifiDisconnect.confirmWifiDisconnect, infoWifiDisconnect.wifiMode == 1 ? "Repeater" : (infoWifiDisconnect.wifiMode == 2 ? "Normal" : "None"));
}
/***********************************************/
