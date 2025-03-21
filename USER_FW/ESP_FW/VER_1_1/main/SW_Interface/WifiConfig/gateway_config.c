/**
 ******************************************************************************
 * @file    gateway_config.c
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "gateway_config.h"
#include "gateway_flash.h"
#include "BLE_handler.h"
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "Wifi_handler.h"
#include "FlashHandler.h"
#include "SMT_Protocol.h"
#include "HTG_Utility.h"
#include "MqttHandler.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Gateway_Config"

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
extern bool waitScanWifiComplete;
extern bool getInfoWifiMobileToEsp;
extern bool returnConfigWifi;
extern uint8_t *wifi_list_char_str;
extern uint32_t g_user_ID;
extern uint32_t timeServerDisconnected;
extern infoFactoryDefault_t infoFactoryDefault;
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
	log_info("Have wifi, ssid: %s, password %s\n", ssid, password);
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
	if (infoFactoryDefault.checkFactoryDefault && infoFactoryDefault.checkStateWifiDefault)
	{
		log_warning("Set State Wifi Default Success");
		infoFactoryDefault.checkStateWifiDefault = false;
		// khi thiết bị chưa có user id sẽ lưu lại user id
		g_user_ID = userIdTemp;
		FlashHandler_saveUserData();
		return;
	}
	else if (returnConfigWifi)
	{
		returnConfigWifi = false;
        GatewayFlash_saveReturnConfigWifi();
		if (info_active.bleMesh_bufConfigWifi) {
			isWifiCofg = false;
			endProcessBuffer = true;
			return;
		}
	}
	else if (isWifiCofg)
	{
		if (info_active.bleMesh_bufConfigWifi) {
			isWifiCofg = false;
			endProcessBuffer = true;
			return;
		}
	}
	ESP_resetChip();
}

void GatewayConfig_receivedHardResetDone()
{
	printf("received hard reset done\n");
	ESP_resetChip();
}

/*******************************************************************************
 * Wifi Handler Callback
 ******************************************************************************/
void GatewayConfig_wifiConnectDone()
{
	printf("wifi connect done\n");
	if (isWifiCofg || returnConfigWifi || infoFactoryDefault.checkFactoryDefault)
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
	else if (infoFactoryDefault.checkFactoryDefault) 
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

	if (info_active.checkBleMesh)
	{
		log_warning("Enable Config Wifi Buffer: [BLE Mesh->BLE]");
		BLE_Mesh_enableBufferConfigWifi();
		ESP_resetChip();
		return;
	}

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

/***********************************************/
