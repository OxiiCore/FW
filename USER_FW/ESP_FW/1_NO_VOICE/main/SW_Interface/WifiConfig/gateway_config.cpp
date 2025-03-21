/**
 ******************************************************************************
 * @file    gateway_config.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "gateway_config.h"
#include "BLE_handler.h"
#include "Wifi_handler.h"
#include "HttpHandler.h"
#include "OutputControl.h"
#include "FlashHandler.h"
#include "esp32/rom/rtc.h"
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
#define TAG "GATEWAY_CONFIG"

#ifndef DISABLE_LOG_ALL
#define GATEWAY_CONFIG_LOG_INFO_ON
#endif

#ifdef GATEWAY_CONFIG_LOG_INFO_ON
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
extern bool g_bleConfigConnected;
extern bool needSendFirmVer;
extern bool returnConfigWifi;
extern bool begin_active_device;
extern bool waitScanWifiComplete;
extern bool getInfoWifiMobileToEsp;
extern bool advertising_special;
extern uint8_t *wifi_list_char_str;
extern uint32_t g_user_ID;
extern uint32_t timeServerDisconnected;
extern dataInfoWifiRepeater_t infoWifiRepeater;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool isWifiCofg;
bool isHardReset = false;
bool g_newInfoWifiPass = false;
bool endProcessBuffer = false;
bool check_userId = false;
bool state_bleWifi = false;
int userIdTemp = 0;

/*******************************************************************************
 * BLE Handler Callback
 ******************************************************************************/
void GatewayConfig_haveWifiFromBLE(char *ssid, char *password)
{
	if (!check_userId)
    {
        log_error("Check User ID Fail\n");
		BLE_sentToMobile(BLE_MES_USER_FALSE);
        return;
    }
	g_newInfoWifiPass = true;
	log_warning("Have wifi, ssid: %s, password %s\n", ssid, password);
	Wifi_startConnect(ssid, password);
}

void GatewayConfig_haveUserInfo(const char *userID)
{
	log_info("User ID: %s\n", userID);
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
}

bool GatewayConfig_checkUserId(int user_ID)
{
	if (user_ID < 0)
	{
		log_error("User ID Invalid\n");
		BLE_sentToMobile(BLE_MES_USER_FALSE);
		return false;
	}
	else if (g_user_ID == 0)
	{
		log_warning("User ID Yet Setting\n");
		BLE_sentToMobile(BLE_MES_USER_OK);
		return true;
	}
	else if (g_user_ID != user_ID)
	{
		log_error("User ID Incorrect\n");
		BLE_sentToMobile(BLE_MES_USER_FALSE);
		return false;
	}
	else
	{
		log_info("User ID Correct\n");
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

void GatewayConfig_receivedBleDone()
{
	printf("received BLE done\n");
	uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
	if (infoWifiRepeater.checkFactoryDefault && infoWifiRepeater.checkStateWifiDefault)
	{
		log_warning("Set State Wifi Default Success");
		infoWifiRepeater.checkStateWifiDefault = false;
		g_user_ID = (uint32_t) userIdTemp; // khi thiết bị chưa có user id sẽ lưu lại user id
		FlashHandler_saveUserData();
		return;
	}
	else if (isWifiCofg || returnConfigWifi)
	{
		returnConfigWifi = false;
        Flash_saveReturnConfigWifi();
	}
	// sau khi chuyển mode wifi để cấu hình lại wifi,cầu hình thành công sẽ chuyển về mode repeater
	if (infoWifiRepeater.changeWifi_Buffer)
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
 * Wifi Handler Callback
 ******************************************************************************/
void GatewayConfig_wifiConnectDone()
{
	printf("wifi connect done\n");
	if (isWifiCofg || returnConfigWifi || infoWifiRepeater.checkFactoryDefault)
	{
		if(g_newInfoWifiPass)
		{
			log_warning("Have a new info wifi");
			state_bleWifi = true;
			BLE_sentToMobile(BLE_MES_WIFI_OK);
		}
	}
}

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void GatewayConfig_init()
{
	printf("gateway config init\n");
	if (returnConfigWifi || infoWifiRepeater.checkFactoryDefault) 
	{
		log_warning("Mode Config wifi is running");
		return;
	}
	else if (isWifiCofg)
	{
		log_warning("Config wifi is running");
		return;
	}
	MQTT_PublishBlufi(1, 0);
	advertising_special = false;
	vTaskDelay(1000/ portTICK_RATE_MS);
	isWifiCofg = true;
	BLE_reAdvertising();
}

void GatewayConfig_hardResetInit()
{
	printf("Hard Reset Init\n");
	if (isHardReset)
	{
		log_warning("Hard Reset is running");
		return;
	}
	advertising_special = false;
	vTaskDelay(1000/ portTICK_RATE_MS);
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

bool Flash_saveReturnConfigWifi()
{
    if (FlashHandler_setData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi, sizeof(returnConfigWifi))){
        log_info("Set return config wifi success");
		return true;
    }
    else {
        log_error("Set return config wifi fail");
		return false;
    }
}

void Flash_loadReturnConfigWifi()
{
    FlashHandler_getData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi);
	printf("Wifi_Return: %d\n", returnConfigWifi);
}

/***********************************************/
