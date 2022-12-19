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
extern bool begin_active_device;
/*******************************************************************************
* Variables
******************************************************************************/
bool isWifiCofg;
bool g_newInfoWifiPass = false;
bool endProcessBuffer = false;
dataInfoWifiDisconnect infoWifiDisconnect;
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
	if (!begin_active_device) Flash_saveWaitTimeActive();
	esp_restart(); // for test ---------------------------------------------
}

void GatewayConfig_receivedBleDone()
{
	printf("received BLE done\n");
	uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
	if (infoWifiRepeater.checkFactoryDefault)
	{
		infoWifiRepeater.checkFactoryDefault = false;
		Flash_saveInfoRepeater();
	}
	else if (isWifiCofg || returnConfigWifi || infoWifiDisconnect.confirmWifiDisconnect)
	{
		returnConfigWifi = false;
        Flash_saveReturnConfigWifi();
	}
	if (infoWifiRepeater.changeWifi_Buffer) // sau khi chuyển mode wifi để cấu hình lại wifi,cầu hình thành công sẽ chuyển về mode repeater
	{
		isWifiCofg = false;
		endProcessBuffer = true;
		return;
	}
	if (!begin_active_device) Flash_saveWaitTimeActive();
	esp_restart();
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
	ESP_LOGW(GATEWAY_CONFIG_TAG, "Gateway Config Init");
	if (infoWifiRepeater.checkFactoryDefault) 
	{
		ESP_LOGW(GATEWAY_CONFIG_TAG, "Mode factory is running");
		return;
	}
	else if (isWifiCofg)
	{
		BLE_reAdvertising();
		ESP_LOGW(GATEWAY_CONFIG_TAG, "Config wifi is running");
		return;
	}
	MQTT_PublishBlufi(1, 0);
	vTaskDelay(200/ portTICK_RATE_MS);
	isWifiCofg = true;
}

extern bool waitScanWifiComplete;
extern bool getInfoWifiMobileToEsp;
extern uint8_t *wifi_list_char_str;
static void GatewayConfig_checkStatusWifi(void *arg)
{
	uint16_t count_time = 0;
	uint32_t timeOutCheckStatusWifi = 0;
	uint32_t timeCountRetryConnect = 0;
	uint32_t timeOutConfigWifi_20s = 0;
	bool retryConnectWhenHaveNewWifi = false;
	
	ESP_LOGW(GATEWAY_CONFIG_TAG,"Time out wifi disconnect");

	while (infoWifiDisconnect.confirmWifiDisconnect)
	{
		if (isWifiCofg || returnConfigWifi || infoWifiRepeater.checkFactoryDefault) break;
		Out_ledWaitConnect();
		if (retryConnectWhenHaveNewWifi) // sau khi nhận được new wifi cho phép retry connect liên tục để kết nối tới server cho tới khi time out
        {
            if (timeCountRetryConnect == 0) timeCountRetryConnect = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeCountRetryConnect) > WIFI_RECONNECT_NEW_WIFI)
            {
                if (!state_bleWifi) Wifi_retryToConnect(); // khi có kết nối thì không cần retry connect
                timeCountRetryConnect = xTaskGetTickCount();
            }
        }
		if (infoWifiRepeater.check_wifiRepeater)
        {
            ESP_LOGW(GATEWAY_CONFIG_TAG,"Turn-off repeater when time out disconnect wifi");
            infoWifiRepeater.check_wifiRepeater = false;
            Flash_saveInfoRepeater();
            if (!begin_active_device) Flash_saveWaitTimeActive();
            esp_restart();
        }
		if (timeOutCheckStatusWifi == 0)
		{
			Wifi_startConfigMode();
			timeOutCheckStatusWifi = xTaskGetTickCount();
			g_newInfoWifiPass = false;
		}
		if (g_haveWifiList)
		{
			BLE_start();
			g_haveWifiList = false;
			waitScanWifiComplete = true;
		}
		if (g_haveNewSsid)
        {
            g_haveNewSsid = false;
            GatewayConfig_haveWifiFromBLE(g_new_ssid, g_new_pwd);
			Wifi_saveConfigWifiRepeater();
			retryConnectWhenHaveNewWifi = true;
        }
		if (getInfoWifiMobileToEsp) // kiểm tra xem mobile có gửi thông tin ssid,password hay không
        {
            if (timeOutConfigWifi_20s == 0) timeOutConfigWifi_20s = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeOutConfigWifi_20s) > TIME_OUT_GET_DATA_WIFI) 
            {
                uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
                ESP_LOGW(GATEWAY_CONFIG_TAG,"can't connect to wifi,restart...\n");
                Out_ledFailConnect();
                if (!begin_active_device) Flash_saveWaitTimeActive();
                esp_restart();
            }
        }
		vTaskDelay(10/ portTICK_RATE_MS);
		count_time++;
		if (count_time >= 1000)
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
	xTaskCreate(GatewayConfig_checkStatusWifi,"checkStatusWifi", 4*1024, NULL, 5, NULL);
}

void Flash_saveReturnConfigWifi()
{
    if (FlashHandler_setData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi, sizeof(returnConfigWifi))){
        ESP_LOGI(GATEWAY_CONFIG_TAG, "Set return config wifi success");
    }
    else {
        ESP_LOGE(GATEWAY_CONFIG_TAG, "Set return config wifi fail");
    }
}

void Flash_loadReturnConfigWifi()
{
    FlashHandler_getData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi);
	printf("Wifi_Return: %d\n", returnConfigWifi);
}

void Flash_saveInfoWifiDisconnect()
{
    if (FlashHandler_setData(NAMESPACE_TIME_OUT_WIFI_DISCONNECT, KEY_TIME_OUT_WIFI_DISCONNECT, &infoWifiDisconnect, sizeof(infoWifiDisconnect))){
        ESP_LOGI(GATEWAY_CONFIG_TAG, "Set info wifi disconnect success");
    }
    else {
        ESP_LOGE(GATEWAY_CONFIG_TAG, "Set info wifi disconnect wifi fail");
    }
}

void Flash_loadInfoWifiDisconnect()
{
    FlashHandler_getData(NAMESPACE_TIME_OUT_WIFI_DISCONNECT, KEY_TIME_OUT_WIFI_DISCONNECT, &infoWifiDisconnect);
    printf("Wifi_Disconnect: %d,Mode: %s\n", infoWifiDisconnect.confirmWifiDisconnect, infoWifiDisconnect.wifiMode == 1 ? "Repeater" : (infoWifiDisconnect.wifiMode == 2 ? "Normal" : "None"));
}
/***********************************************/
