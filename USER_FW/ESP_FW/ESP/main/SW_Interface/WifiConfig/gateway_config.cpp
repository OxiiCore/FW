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
// #include "esp_rom/rtc.h"  // Commented out for ESP32-C3
#include "OTA_http.h"
#include "MqttHandler.h"
// IR and Voice features removed
// #include "UartVoice.h"
#include "UartTouch.h"
#include "wifi_repeater.h"
#include "timeCheck.h"
#include "WatchDog.h"
// #include "remoteControl.h"
#include "SMT_Protocol.h"
#include "BLE_Mesh_handler.h"
#include "BLE_Mesh_flash.h"
// #include "voiceAuto.h"
#include "freertos/semphr.h"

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
extern bool begin_active_device;
extern bool getInfoWifiMobileToEsp;
extern uint8_t *wifi_list_char_str;
extern uint32_t g_user_ID;
extern info_repeater_t info_repeater;
extern ble_mesh_info_active info_active;
extern ble_mesh_info_provision info_provision;
// Voice feature removed
// extern activeVoice_t active_voice;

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
static SemaphoreHandle_t xSemaphore_hardReset, xSemaphore_configWifi;

/*******************************************************************************
 * Gateway Config Semaphore Handler
 ******************************************************************************/
void GatewayConfig_creatSemaphoreHardReset()
{
	xSemaphore_hardReset = xSemaphoreCreateBinary();
    if (xSemaphore_hardReset != NULL) 
	{
		// trả xSemaphore_hardReset về trạng thái sẵn sàng
        xSemaphoreGive(xSemaphore_hardReset);
		printf("Create xSemaphore_hardReset Success\n"); 
    } 
	else 
	{
        log_error("Failed to create xSemaphore_hardReset");
    }
}

void GatewayConfig_creatSemaphoreConfigWifi()
{
	xSemaphore_configWifi = xSemaphoreCreateBinary();
    if (xSemaphore_configWifi != NULL) 
	{
		// trả xSemaphore_configWifi về trạng thái sẵn sàng
        xSemaphoreGive(xSemaphore_configWifi);
		printf("Create xSemaphore_configWifi Success\n"); 
    } 
	else 
	{
        log_error("Failed to create xSemaphore_configWifi");
    }
}

/*
 * Create semaphore
 */
void Gateway_Initialize()
{
	GatewayConfig_creatSemaphoreHardReset();
	GatewayConfig_creatSemaphoreConfigWifi();
}

/*
 * Take semaphore
 */
bool GatewayConfig_takeSemaphoreHardReset(const char *tag)
{
	uint16_t count_time_take = 1000;
	while (count_time_take--)
	{
		if (xSemaphoreTake(xSemaphore_hardReset, (TickType_t)10) == pdTRUE) 
		{
			log_warning("%s xSemaphore_hardReset Taken %d", tag, count_time_take);
			return true;
		}
		vTaskDelay(1/portTICK_PERIOD_MS);
	}
	return false;
}

bool GatewayConfig_takeSemaphoreConfigWifi(const char *tag)
{
	uint16_t count_time_take = 1000;
	while (count_time_take--)
	{
		if (xSemaphoreTake(xSemaphore_configWifi, (TickType_t)10) == pdTRUE) 
		{
			log_warning("%s xSemaphore_configWifi Taken %d", tag, count_time_take);
			return true;
		}
		vTaskDelay(1/portTICK_PERIOD_MS);
	}
	return false;
}

/*
 * Give semaphore
 */
bool GatewayConfig_giveSemaphoreHardReset(const char *tag)
{
	uint16_t count_time_give = 1000;
	while (count_time_give--)
	{
		if (xSemaphoreGive(xSemaphore_hardReset) == pdTRUE) 
		{
			log_warning("%s xSemaphore_hardReset Given %d", tag, count_time_give);
			return true;
		}
		vTaskDelay(1/portTICK_PERIOD_MS);
	}
	return false;
}

bool GatewayConfig_giveSemaphoreConfigWifi(const char *tag)
{
	uint16_t count_time_give = 1000;
	while (count_time_give--)
	{
		if (xSemaphoreGive(xSemaphore_configWifi) == pdTRUE) 
		{
			log_warning("%s xSemaphore_configWifi Given %d", tag, count_time_give);
			return true;
		}
		vTaskDelay(1/portTICK_PERIOD_MS);
	}
	return false;
}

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
	printf("Have wifi, ssid: %s, password: %s\n", ssid, password);
	Wifi_startConnect(ssid, password);
}

void GatewayConfig_haveStateGateway(char *state_gateway)
{
	log_warning("Have Set State Gateway: %s\n", state_gateway);
	char *state_t = NULL, *adr_gateway_t = NULL;

	state_t = strtok(state_gateway,",");
	if(state_t == NULL) 
	{
		BLE_sentToMobile(BLE_MES_GATEWAY_FALSE);
		return;
	}
	adr_gateway_t = strtok(NULL,",");
	if(adr_gateway_t == NULL) 
	{
		BLE_sentToMobile(BLE_MES_GATEWAY_FALSE);
		return;
	}
	uint8_t state_int = (uint8_t)atoi(state_t);
	uint16_t adr_gateway_int = (uint16_t)atoi(adr_gateway_t);

	switch (state_int)
	{
		case NODE_GATEWAY:
			if (adr_gateway_int != 0) {
				log_error("Set Adr Gateway Invalid\n");
				BLE_sentToMobile(BLE_MES_GATEWAY_FALSE);
			}
			else {
				printf("Check Set Gateway OK\n");
				info_provision.state_gateway = NODE_GATEWAY;
				info_provision.adr_gateway = 0;
				BLE_Mesh_saveInfoProvision();
				BLE_sentToMobile(BLE_MES_GATEWAY_OK);
			}
			break;
		case NODE_SUB_GATEWAY:
			if ((adr_gateway_int == ADR_MOBILE) || (ESP_BLE_MESH_ADDR_IS_UNICAST(adr_gateway_int) == false)) {
				log_error("Set Adr Gateway Invalid\n");
				BLE_sentToMobile(BLE_MES_GATEWAY_FALSE);
			}
			else {
				printf("Check Set Gateway OK\n");
				info_provision.state_gateway = NODE_SUB_GATEWAY;
				info_provision.adr_gateway = adr_gateway_int;
				BLE_Mesh_saveInfoProvision();
				BLE_sentToMobile(BLE_MES_GATEWAY_OK);
			}
			break;
		case NODE_NORMAL:
			if ((adr_gateway_int == ADR_MOBILE) || (ESP_BLE_MESH_ADDR_IS_UNICAST(adr_gateway_int) == false)) {
				log_error("Set Adr Gateway Invalid\n");
				BLE_sentToMobile(BLE_MES_GATEWAY_FALSE);
			}
			else {
				printf("Check Set Gateway OK\n");
				info_provision.state_gateway = NODE_NORMAL;
				info_provision.adr_gateway = adr_gateway_int;
				BLE_Mesh_saveInfoProvision();
				BLE_sentToMobile(BLE_MES_GATEWAY_OK);
			}
			break;
		default:
			log_error("Check Set Gateway Fail\n");
			BLE_sentToMobile(BLE_MES_GATEWAY_FALSE);
			break;
	}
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
		log_error("Check User ID Fail\n");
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
	if (isHardReset) 
	{
		log_error("Hard reset is running");
		return;
	}

        printf("Receive User ID: %lu\n", user_ID);
	if (user_ID != g_user_ID) 
	{
		log_error("User ID Incorrect\n");
		return;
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
	if (info_repeater.checkFactoryDefault && info_repeater.checkStateWifiDefault)
	{
		log_warning("Set State Wifi Default Success");
		info_repeater.checkStateWifiDefault = false;

		// khi thiết bị chưa có user id sẽ lưu lại user id
		g_user_ID = userIdTemp;
		FlashHandler_saveUserData();
		return;
	}
	// Voice feature removed - removed active_voice check
	else if (isWifiCofg && (info_repeater.changeWifi_Buffer || info_active.bleMesh_bufConfigWifi)) // || active_voice.bufConfigWifi))
	{
		isWifiCofg = false;
		Flash_saveConfigWifi();

		// kết thúc xử lý bộ đệm
		endProcessBuffer = true;
		return;
	}
	else
	{
		log_error("Command BLE End Invalid");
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
	if (isWifiCofg || info_repeater.checkFactoryDefault)
	{
		if (g_newInfoWifiPass) {
			log_warning("Have a new info wifi");
			state_bleWifi = true;
			BLE_sentToMobile(BLE_MES_WIFI_OK);
		}
	}
}

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
static void GatewayConfig_taskConfigWifi(void *arg)
{
	GatewayConfig_configWifiInit();
	log_warning("delete task config wifi via ble mesh");
	vTaskDelay(100/portTICK_PERIOD_MS);
	vTaskDelete(NULL);
}

void GatewayConfig_creatTaskConfigWifiViaBleMesh()
{
	log_warning("creat task config wifi via ble mesh");
    xTaskCreatePinnedToCore(GatewayConfig_taskConfigWifi,"taskConfigWifi", 3*1024, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
}

void GatewayConfig_configWifiInit()
{
	log_warning("gateway config init");
	if (isHardReset) 
	{
		log_warning("Hard reset is running");
		return;
	}
	else if (info_repeater.checkFactoryDefault) 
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

	// các mode đặc biệt phải chuyển qua bộ đệm
    if (info_repeater.check_wifiRepeater) 
    {
        log_warning("Enable Config Wifi Buffer: [Wifi Repeater->BLE]");
		if (GatewayConfig_takeSemaphoreConfigWifi(TAG)) {
			Wifi_enableWifiBuffer();
			ESP_resetChip();
		}
		return;
    }
	else if (info_active.checkBleMesh)
	{
		log_warning("Enable Config Wifi Buffer: [BLE Mesh->BLE]");
		BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_WIFI, 1, 1);
		vTaskDelay(1000/portTICK_PERIOD_MS);

		if (GatewayConfig_takeSemaphoreConfigWifi(TAG)) {
			BLE_Mesh_enableBufferConfigWifi();
			ESP_resetChipWithMcu();
		}
		return;
	}
	// Voice feature removed
	// else if (active_voice.is_active)
	// {
	// 	log_warning("Enable Config Wifi Buffer: [Active Voice->BLE]");
	// 	if (GatewayConfig_takeSemaphoreConfigWifi(TAG)) {
	// 		voiceAuto_enableBufferConfigWifi();
	// 		ESP_resetChip();
	// 	}
	// 	return;
	// }

	isWifiCofg = true;
	Flash_saveConfigWifi();
}

void GatewayConfig_hardResetInit()
{
	printf("Hard Reset Init\n");
	if (isHardReset)
	{
		log_error("Hard Reset is running");
		return;
	}

	// các mode đặc biệt phải chuyển qua bộ đệm
	if (info_active.checkBleMesh) 
	{
		log_warning("Enable Hard Reset Buffer: [BLE Mesh->BLE]");
		BLE_Mesh_reportStatusHardReset(0);
		
		if (GatewayConfig_takeSemaphoreHardReset(TAG)) {
			BLE_Mesh_enableBufferHardReset();
			ESP_resetChip();
		}
		return;
	}
	// Voice feature removed
	// else if (active_voice.is_active)
	// {
	// 	log_warning("Enable Hard Reset Buffer: [Active Voice->BLE]");
	// 	if (GatewayConfig_takeSemaphoreHardReset(TAG)) {
	// 		voiceAuto_enableBufferHardReset();
	// 		ESP_resetChip();
	// 	}
	// 	return;
	// }

	isHardReset = true;
	BLE_startModeHardReset();
}

void GatewayConfig_hardResetInfo(const char *hardReset)
{
	if (strcmp(hardReset, HARD_RESET_KEY_WORD) != 0)
	{
		log_error("Key Word Incorrect\n");
		BLE_sentToMobile(BLE_MES_RESET_FALSE);
		return;
	}
	FlashHandler_resetUserSetting();

	printf("Hard Reset Done\n");
        vTaskDelay(100/ portTICK_PERIOD_MS);
	BLE_sentToMobile(BLE_MES_RESET_OK);
}

/*******************************************************************************
 * Flash Functions
 ******************************************************************************/
bool Flash_saveConfigWifi()
{
    if (FlashHandler_setData(NAMESPACE_CONFIG_WIFI, KEY_CONFIG_WIFI, &isWifiCofg, sizeof(isWifiCofg)))
	{
        log_info("Set config wifi success");
		return true;
    }
    else 
	{
        log_error("Set config wifi fail");
		return false;
    }
}

void Flash_loadConfigWifi()
{
    FlashHandler_getData(NAMESPACE_CONFIG_WIFI, KEY_CONFIG_WIFI, &isWifiCofg);
	printf("Wifi_Config: %d\n", isWifiCofg);
}

/***********************************************/
