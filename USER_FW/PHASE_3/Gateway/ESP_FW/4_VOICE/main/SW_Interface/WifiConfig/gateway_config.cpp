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
#include "SMT_Protocol.h"
#include "BLE_Mesh_handler.h"
#include "BLE_Mesh_flash.h"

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
extern uint8_t *wifi_list_char_str;
extern uint32_t g_user_ID;
extern uint32_t timeServerDisconnected;
extern dataInfoWifiRepeater_t infoWifiRepeater;
extern ble_mesh_info_active info_active;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool state_bleWifi;
bool isWifiCofg;
bool isHardReset = false;
bool g_newInfoWifiPass = false;
bool endProcessBuffer = false;
bool check_userId = false;
uint32_t userIdTemp = 0;
dataTimeoutDisconnect infoTimeoutDisconnect;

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
	log_warning("User ID: %s\n", userID);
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
	}
	else if (user_ID != g_user_ID) 
	{
		printf("User ID Incorrect\n");
	}
	else 
	{
		printf("User ID Correct\n");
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
		// khi thiết bị chưa có user id sẽ lưu lại user id
		g_user_ID = userIdTemp;
		FlashHandler_saveUserData();
		return;
	}
	else if (returnConfigWifi)
	{
		returnConfigWifi = false;
        Flash_saveReturnConfigWifi();
		if (infoWifiRepeater.changeWifi_Buffer || info_active.bleMesh_bufConfigWifi) {
			isWifiCofg = false;
			endProcessBuffer = true;
			return;
		}
	}
	else if (isWifiCofg || infoTimeoutDisconnect.confirmTimeoutDisconnect)
	{
		if (isWifiCofg) {
				if (infoWifiRepeater.changeWifi_Buffer || info_active.bleMesh_bufConfigWifi) {
				isWifiCofg = false;
				endProcessBuffer = true;
				return;
			}
		}
		else if (infoTimeoutDisconnect.confirmTimeoutDisconnect) {
			log_warning("End process timeout disconnect");
			timeServerDisconnected = xTaskGetTickCount();
            infoTimeoutDisconnect.confirmTimeoutDisconnect = false;
			vTaskDelay(1000/ portTICK_RATE_MS);
			// nếu mode wifi trước khi timeout disconnect đang repeater thì sẽ return repeater
			if (infoTimeoutDisconnect.wifiMode == 1) {
				log_warning("Return wifi repeater");
                infoWifiRepeater.check_wifiRepeater = true;
                Flash_saveInfoRepeater();
            }
            infoTimeoutDisconnect.wifiMode = 0;
            Flash_saveInfoTimeoutDisconnect();
        }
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
	if (isWifiCofg || returnConfigWifi || infoWifiRepeater.checkFactoryDefault || infoTimeoutDisconnect.confirmTimeoutDisconnect)
	{
		if(g_newInfoWifiPass) {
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
	if (isHardReset) 
	{
		log_warning("Hard reset is running");
		return;
	}
	else if (infoWifiRepeater.checkFactoryDefault) 
	{
		log_warning("Mode config default is running");
		return;
	}
	else if (isWifiCofg)
	{
		BLE_reAdvertising();
		log_warning("Config wifi is running");
		return;
	}

    if (infoWifiRepeater.check_wifiRepeater) 
    {
        log_warning("Enable Config Wifi Buffer: [Wifi Repeater->Wifi Normal]");
        Wifi_enableWifiBuffer();
        ESP_resetChip();
    }
	else if (info_active.checkBleMesh)
	{
		log_warning("Enable Config Wifi Buffer: [BLE Mesh->BLE]");
		BLE_Mesh_enableBufferConfigWifi();
		ESP_resetChip();
		return;
	}
	MQTT_PublishDataCommon( "0", PROPERTY_CODE_UPDATE_BLUFI);
	vTaskDelay(200/ portTICK_RATE_MS);
	isWifiCofg = true;
}

void GatewayConfig_hardResetInit()
{
	printf("Hard Reset Init\n");
	if (isHardReset)
	{
		log_warning("Hard Reset is running");
		return;
	}
	if (info_active.checkBleMesh) 
	{
		log_warning("Enable Hard Reset Buffer: [BLE Mesh->BLE]");
		BLE_Mesh_enableBufferHardReset();
		ESP_resetChip();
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

static void task_checkTimeoutDisconnect(void *arg)
{
	uint16_t count_time = 0;
	uint32_t timeOutCheckStatusWifi = 0;
	uint32_t timeCountRetryConnect = 0;
	uint32_t timeOutConfigWifi_20s = 0;
	bool retryConnectWhenHaveNewWifi = false;
	
	log_warning("Begin task check time out disconnect");
	while (infoTimeoutDisconnect.confirmTimeoutDisconnect)
	{
		if (info_active.checkBleMesh)
		{
			printf("Ble Mesh is running, don't run auto config wifi\n");
			break;
		}

		// nếu đang ở model config wifi or hard reset thì delete task
		if (isWifiCofg || returnConfigWifi || infoWifiRepeater.checkFactoryDefault || isHardReset) break;
		
		// sau khi nhận được new wifi cho phép retry connect liên tục để kết nối tới server cho tới khi time out
		if (retryConnectWhenHaveNewWifi && check_userId) // check User ID,nếu false thì không cần retry connect
        {
            if (timeCountRetryConnect == 0) timeCountRetryConnect = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeCountRetryConnect) > WIFI_RECONNECT_NEW_WIFI) {
                if (!state_bleWifi) Wifi_retryToConnect(); // khi có kết nối thì không cần retry connect
                timeCountRetryConnect = xTaskGetTickCount();
            }
        }
		// khi config wifi,nếu đang ở mode repeater thì tắt repeater rồi mới chuyển mode config wifi
		if (infoWifiRepeater.check_wifiRepeater)
        {
            log_warning("Turn-off repeater when timeout disconnect");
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
            if ((xTaskGetTickCount() - timeOutConfigWifi_20s) > TIME_OUT_GET_DATA_WIFI) {
                uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
                log_warning("Can't connect to router, restart...\n");
                Out_ledFailConnect();
                ESP_resetChip();
            }
        }
		vTaskDelay(10/ portTICK_RATE_MS);
		count_time++;
		if (count_time >= 6000)
		{
			log_warning("Timeout disconnect");
			count_time = 0;
		}
	}
	
	count_time = 0;
	timeOutCheckStatusWifi = 0;
	free(wifi_list_char_str);
	log_warning("Delete task check timeout disconnect");
	vTaskDelay(100/portTICK_PERIOD_MS);
	vTaskDelete(NULL);
}

void GatewayConfig_processTimeoutDisconnect()
{
	xTaskCreatePinnedToCore(task_checkTimeoutDisconnect,"task_checkTimeoutDisconnect", 4*1024, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
}

/*******************************************************************************
 * Flash Functions
 ******************************************************************************/
bool Flash_saveReturnConfigWifi()
{
    if (FlashHandler_setData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi, sizeof(returnConfigWifi)))
	{
        log_info("Set return config wifi success");
		return true;
    }
    else 
	{
        log_error("Set return config wifi fail");
		return false;
    }
}

void Flash_loadReturnConfigWifi()
{
    FlashHandler_getData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi);
	printf("Wifi_Return: %d\n", returnConfigWifi);
}

bool Flash_saveInfoTimeoutDisconnect()
{
    if (FlashHandler_setData(NAMESPACE_TIME_OUT_DISCONNECT, KEY_TIME_OUT_DISCONNECT, &infoTimeoutDisconnect, sizeof(infoTimeoutDisconnect)))
	{
        log_info("Set info timeout disconnect success");
		return true;
    }
    else 
	{
        log_error("Set info timeout disconnect fail");
		return false;
    }
}

void Flash_loadInfoTimeoutDisconnect()
{
    FlashHandler_getData(NAMESPACE_TIME_OUT_DISCONNECT, KEY_TIME_OUT_DISCONNECT, &infoTimeoutDisconnect);
    printf("Timeout_Disconnect: %s, Mode: %s\n", infoTimeoutDisconnect.confirmTimeoutDisconnect == true ? "Yes" : "No", 
												infoTimeoutDisconnect.wifiMode == 1 ? "Repeater" : (infoTimeoutDisconnect.wifiMode == 2 ? "Normal" : "None"));
}

/***********************************************/
