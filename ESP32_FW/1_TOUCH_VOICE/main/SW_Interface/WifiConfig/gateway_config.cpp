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
extern bool checkStateNvsFlash;
extern uint32_t timeOutConfigWifi;
extern infoDataActiveDevice_t wait_time_active, time_actived;
extern bool begin_active_device, end_active_device;
/*******************************************************************************
* Variables
******************************************************************************/
bool isWifiCofg;
bool g_newInfoWifiPass = false;
/*******************************************************************************
 * BLE handler Call back
 ******************************************************************************/
void GatewayConfig_haveWifiFromBLE(char *ssid, char *password)
{
	g_newInfoWifiPass = true;
	ESP_LOGI(GATEWAY_CONFIG_TAG, "Have wifi, ssid: %s, password %s\n", ssid, password);
	Wifi_startConnect(ssid, password);
}

void GatewayConfig_haveUserInfo(const char *userID)
{
	ESP_LOGI(GATEWAY_CONFIG_TAG, "New User ID: %s\n", userID);
	char *userStr = (char *)calloc(50, 1);
	memcpy(userStr, userID, strlen(userID));
	Http_addDeviceToUser(userStr);
}
void GatewayConfig_addDeviceToUserDone(int result)
{
	if (result < 0)
	{
		ESP_LOGE(GATEWAY_CONFIG_TAG, "Can't add device to user\n");
		BLE_sentToMobile(BLE_MES_USER_FALSE);
	}
	else if (result == 200)
	{
		ESP_LOGI(GATEWAY_CONFIG_TAG, "add this device to user success\n");
		BLE_sentToMobile(BLE_MES_USER_OK);
	}
	else if (result == 409)
	{
		ESP_LOGI(GATEWAY_CONFIG_TAG, "user alredy have this device\n");
		BLE_sentToMobile(BLE_MES_USER_EXIST);
	}
	vTaskDelay(10000 / portTICK_RATE_MS);
	isWifiCofg = false;
	esp_restart(); // for test ---------------------------------------------
}

void GatewayConfig_recievedBleDone()
{
	uartVoice_sendMeassage("[WIFI_STATE,0]");
	if (!begin_active_device) FlashHandler_setData(NAME_WAIT_TIME_ACTIVE, KEY_ACTIVE_DEVICE, &wait_time_active, sizeof(wait_time_active));
	esp_restart();
}

/*******************************************************************************
 * Wifi handler Call back
 ******************************************************************************/
extern bool state_bleWifi;
void GatewayConfig_wifiConnectDone()
{
	printf("wifi connect done\n");
	if (infoWifiRepeater.checkFactoryDefault)
	{
		if(g_newInfoWifiPass)
		{
			infoWifiRepeater.checkFactoryDefault = false;
			FlashHandler_setData(NAMESPACE_WIFI_REPEATER, KEY_WIFI_REPEATER, &infoWifiRepeater, sizeof(infoWifiRepeater));
			checkStateNvsFlash = true;
        	FlashHandler_setData(NAMESPACE_NVS_DEFAULT, KEY_NVS_DEFAULT, &checkStateNvsFlash, sizeof(checkStateNvsFlash));
			state_bleWifi = true;
			BLE_sentToMobile(BLE_MES_WIFI_OK);
		}
	}
	else if (isWifiCofg || returnConfigWifi)
	{
		if(g_newInfoWifiPass)
		{
			returnConfigWifi = false;
        	FlashHandler_setData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi, sizeof(returnConfigWifi));
			state_bleWifi = true;
			BLE_sentToMobile(BLE_MES_WIFI_OK);
		}
	}
}
/************************************************
 * Application functions
 ************************************************/
void GatewayConfig_init()
{
	if (isWifiCofg)
	{
		BLE_reAdvertising();
		ESP_LOGW(GATEWAY_CONFIG_TAG, "Config is alredy runing");
		return;
	}
	isWifiCofg = true;
	timeOutConfigWifi = 0;
}

/***********************************************/
