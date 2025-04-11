/**
 ******************************************************************************
 * @file    ProtocolHandler.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "ProtocolHandler.h"
#include "MqttHandler.h"
#include "BLE_handler.h"
#include "HttpHandler.h"
#include "FlashHandler.h"
#include "WatchDog.h"
#include "timeCheck.h"
#include "gateway_config.h"
#include "OTA_http.h"
#include "myCronJob.h"
#include "OutputControl.h"
#include "Uart_Cook_1.h"
#include "Uart_Cook_2.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Protocol_Handler"

#ifndef DISABLE_LOG_ALL
#define PROTOCOL_HANDLER_LOG_INFO_ON
#endif

#ifdef PROTOCOL_HANDLER_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define EVT_CONTROL_PROPERTY 	"CP"
#define EVT_UPDATE_FIRMWARE 	"UF"
#define EVT_CHECK_CONNECT 		"CC"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool begin_active_device, end_active_device;
extern bool needCheckVersionEspOTA;
extern bool g_mqttHaveNewCertificate;
extern char topic_filter[4][30];
extern char g_product_Id[PRODUCT_ID_LEN];

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool s_taskUpdateFirmware = false;
bool checkStateOtaEsp = false;
char *linkFileEsp = NULL;

uint16_t lenCert = 0;
uint16_t lenKey = 0;

versionFwOld versionFwOld_t = {
	.versionEspOld = 0,
};
confirmEndOta confirmEndOta_t = {
	.state = false,
	.dataSend = {0},
};
mqtt_certKey_t *pMqttCertKey = NULL;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void sendStatusCronjob(uint8_t valueSend)
{
	char data[10]= "";
	sprintf(data, "%d", valueSend);
	MQTT_PublishData((char *)data, PRO_CODE_F_CRONJOB);
}

void sendStatusCronjobCountDown(uint8_t valueSend)
{
	char data[10]= "";
	sprintf(data, "%d", valueSend);
	MQTT_PublishData((char *)data, PRO_CODE_COUNTDOWN);
}

void sendStatusCronjobCookerMode(uint8_t valueSend)
{
	char data[10]= "";
	sprintf(data, "%d", valueSend);
	MQTT_PublishData((char *)data, PRO_CODE_COOK_MODE);
}

/*******************************************************************************
 * Task Process Update Firmware
 ******************************************************************************/
static void task_processUF(void *arg)
{
	s_taskUpdateFirmware = true;
	log_warning("Begin task process update firmware");

	log_warning(" --> OTA For ESP");
	char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
	MQTT_PublishStateUpdateFirmware(data_send);

	needCheckVersionEspOTA = false;
	checkStateOtaEsp = true;
	Flash_saveStateOtaEsp();

	OTA_http_DoOTA(linkFileEsp, PHASE_OTA_ESP);

	vTaskDelay(2000/portTICK_PERIOD_MS);
	free(linkFileEsp);

	log_warning("Delete task process update firmware");
    vTaskDelete(NULL);
}

void Proto_progressUpdateFirmware()
{
	if (s_taskUpdateFirmware) 
	{
		log_error("Task process update firmware is running");
		return;
	}

	confirmEndOta_t.state = false;
	strcpy(confirmEndOta_t.dataSend, "");
	Flash_saveStateEndOta();

	char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data\"}";
	MQTT_PublishStateUpdateFirmware(data_send);

	versionFwOld_t.versionEspOld = FIRM_VER;
	Flash_saveOldVersionFirmware();

	BLE_releaseBle();

	xTaskCreate(task_processUF, "task_processUF", 4*1024, NULL, 5, NULL);
}

static void task_checkStateServer(void *arg) 
{
	uint8_t delayTimeSendStateOta = 0;

	log_warning("Begin task check state server");
	while (confirmEndOta_t.state)
	{
		vTaskDelay(1000/portTICK_PERIOD_MS);
		delayTimeSendStateOta++;
		if (delayTimeSendStateOta > 60)
		{
			delayTimeSendStateOta = 0;
			MQTT_PublishStateUpdateFirmware(confirmEndOta_t.dataSend);
		}
	}

	log_warning("Delete task check state server");
	vTaskDelay(100/portTICK_PERIOD_MS);
	vTaskDelete(NULL);
}

void checkEndOtaFromServer()
{
	xTaskCreate(task_checkStateServer, "task_checkStateServer", 2048, NULL, 5, NULL);
}

void checkUpdateVerFwEsp()
{
    if (versionFwOld_t.versionEspOld != FIRM_VER)
    {
		char data_send[100] = "{\"Begin\":0,\"End\":1,\"Status\":\"Success\"}";
	    MQTT_PublishStateUpdateFirmware(data_send);

		confirmEndOta_t.state = true;
		strcpy(confirmEndOta_t.dataSend, data_send);
		Flash_saveStateEndOta();

        versionFwOld_t.versionEspOld = FIRM_VER;
        Flash_saveOldVersionFirmware();

		checkStateOtaEsp = false;
    	Flash_saveStateOtaEsp();
    }
	else
	{
		reportOtaFailure();
	}
}

bool checkInfoLinkFileOtaEsp(char* linkEsp)
{
	char *findStrEsp = NULL, *findInfoVersion = NULL;
	char *infoMcu = NULL, *infoModel = NULL, *infoVersionCommon = NULL, *infoVersionEsp = NULL;

	findStrEsp = strstr(linkEsp, "ESP-");
	if (findStrEsp == NULL) 
	{
		log_error("Link file esp invalid");
		return false;
	}
	else 
	{
		log_info("Name file: %s", findStrEsp);
		
		infoMcu = strtok(findStrEsp, "-");
		log_info("MCU name: %s", infoMcu);

		infoModel = strtok(NULL, "-");
		if (infoModel == NULL) {
			log_error("Link file esp invalid");
			return false;
		}
		else {
			if (strcmp(infoModel, MODEL_NAME) == 0) {
				log_info("Model: %s", infoModel);

				infoVersionCommon = strtok(NULL, "-");
				if ((infoVersionCommon == NULL) || (strlen(infoVersionCommon) < MIN_LEN_COMMON) || (strlen(infoVersionCommon) > MAX_LEN_COMMON)) {
					log_error("Link file esp invalid");
					return false;
				}
				infoVersionEsp = strtok(NULL, "-");
				if ((infoVersionEsp == NULL) || (strlen(infoVersionEsp) < MIN_LEN_ESP) || (strlen(infoVersionEsp) > MAX_LEN_ESP)) {
					log_error("Link file esp invalid");
					return false;
				}
				else {
					log_info("Common verion name: %s", infoVersionCommon);
					log_info("ESP verion name: %s", infoVersionEsp);

					findInfoVersion = strtok(infoVersionCommon, "_");
					if (infoVersionCommon == NULL) {
						log_error("Link file esp invalid");
						return false;
					}
					else {
						if (strcmp(findInfoVersion, "CVER") == 0) {
							log_info("Type verion: %s", findInfoVersion);
							
							findInfoVersion = strtok(NULL, "_");
							if (findInfoVersion != NULL) {
								int checkVerCommon_Temp = 0;
								checkVerCommon_Temp = atoi(findInfoVersion);
								if (checkVerCommon_Temp > COMMON_VER) {
									log_info("Common verion: %d", checkVerCommon_Temp);
									return true;
								}
								else {
									log_error("Common version invalid");
									return false;
								}
							}
							else {
								log_error("Common version invalid");
								return false;
							}
						}
						else {
							log_error("Common version name invalid");
							return false;
						}
					}
				}
			}
			else {
				log_error("Model invalid");
				return false;
			}
		}
	}
}

bool checkInfoLinkFileOta()
{
	char linkFileEsp_t[300];
	bool checkLinkFileEsp;

	if (strcmp(linkFileEsp, "none") == 0) 
	{
		checkLinkFileEsp = false;
	}
	else 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkInfoLinkFileOtaEsp(linkFileEsp_t);
	}
	return checkLinkFileEsp;
}

void reportOtaCheckLinkInvalid()
{
	char data_send[100] = "{\"Begin\":0,\"End\":1,\"Status\":\"Check_Link_Invalid\"}";
	MQTT_PublishStateUpdateFirmware(data_send);

	free(linkFileEsp);
}

void reportOtaFailure()
{
	char data_send[100] = "{\"Begin\":0,\"End\":1,\"Status\":\"Fail\"}";
	MQTT_PublishStateUpdateFirmware(data_send);

	confirmEndOta_t.state = true;
	strcpy(confirmEndOta_t.dataSend, data_send);
	Flash_saveStateEndOta();

	checkStateOtaEsp = false;
	Flash_saveStateOtaEsp();
	ESP_resetChip();
}

/*******************************************************************************
 * Process Data Receive From Server
 ******************************************************************************/
void Oxii_processCmd(char *data)
{
	cJSON *msgObject = cJSON_Parse(data);
	if (msgObject == NULL)
	{
		log_info("CJSON_Parse unsuccess!");
		return;
	}

	// event type: control property (CP)
	if (strcmp(topic_filter[EVENT_TYPE], EVT_CONTROL_PROPERTY) == 0)
	{
		if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_ACTIVE_DEVICE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject, "d"))
			{
				if (cJSON_GetObjectItem(msgObject, "d")->valueint) end_active_device = true;
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_USER_DATA) == 0)
		{
			if (cJSON_HasObjectItem(msgObject, "d"))
			{
				cJSON* userData = cJSON_GetObjectItem(msgObject, "d");
				if (cJSON_HasObjectItem(userData, "userId") && cJSON_HasObjectItem(userData, "removeDevice"))
				{
					if (cJSON_GetObjectItem(userData, "removeDevice")->valueint)
					{
						GatewayConfig_removeUser(cJSON_GetObjectItem(userData, "userId")->valueint);
					}
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_CHANGE_WIFI) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) GatewayConfig_init();
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_COOKER_LEVEL) == 0)
		{
			if (cJSON_HasObjectItem(msgObject, "d"))
			{
				cJSON* data_ojb = cJSON_GetObjectItem(msgObject, "d");
				if (cJSON_HasObjectItem(data_ojb, "id") && cJSON_HasObjectItem(data_ojb, "value"))
				{
					uint8_t id = cJSON_GetObjectItem(data_ojb, "id")->valueint;
					int8_t val = cJSON_GetObjectItem(data_ojb, "value")->valueint;
					switch (id)
					{
						case INCOOK_1:
							uartCook1_sendCook1Level(val, true);
							break;
						case INCOOK_2:
							uartCook2_sendCook2Level(val, true);
							break;
					}
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_COOKER_POWER) == 0)
		{
			if (cJSON_HasObjectItem(msgObject, "d"))
			{
				cJSON* data_ojb = cJSON_GetObjectItem(msgObject, "d");
				if (cJSON_HasObjectItem(data_ojb, "id") && cJSON_HasObjectItem(data_ojb, "value"))
				{
					uint8_t id = cJSON_GetObjectItem(data_ojb, "id")->valueint;
					uint16_t val = cJSON_GetObjectItem(data_ojb, "value")->valueint;
					switch (id)
					{
						case INCOOK_1:
							uartCook1_sendCook1Power(val, true);
							break;
						case INCOOK_2:
							uartCook2_sendCook2Power(val, true);
							break;
					}
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_COOKER_TEMP) == 0)
		{
			if (cJSON_HasObjectItem(msgObject, "d"))
			{
				cJSON* data_ojb = cJSON_GetObjectItem(msgObject, "d");
				if (cJSON_HasObjectItem(data_ojb, "id") && cJSON_HasObjectItem(data_ojb, "value"))
				{
					uint8_t id = cJSON_GetObjectItem(data_ojb, "id")->valueint;
					uint16_t val = cJSON_GetObjectItem(data_ojb, "value")->valueint;
					switch (id)
					{
						case INCOOK_1:
							uartCook1_sendCook1Temp(val, true);
							break;
						case INCOOK_2:
							uartCook2_sendCook2Temp(val, true);
							break;
					}
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_LOCK_TOUCH) == 0)
		{
			if (cJSON_HasObjectItem(msgObject, "d"))
			{
				cJSON* data_ojb = cJSON_GetObjectItem(msgObject, "d");
				if (cJSON_HasObjectItem(data_ojb, "id") && cJSON_HasObjectItem(data_ojb, "value"))
				{
					uint8_t id = cJSON_GetObjectItem(data_ojb, "id")->valueint;
					bool val = cJSON_GetObjectItem(data_ojb, "value")->valueint;
					switch (id)
					{
						case INCOOK_1:
							uartCook1_sendLockTouch(val);
							break;
						case INCOOK_2:
							uartCook2_sendLockTouch(val);
							break;
					}
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_COUNTDOWN_SETTING) == 0)
		{
			if (cJSON_HasObjectItem(msgObject, "d"))
			{
				cJSON* jobCountDown = cJSON_GetObjectItem(msgObject, "d");
				if (myCronJob_countDownCallback(jobCountDown) == true)
				{
					sendStatusCronjobCountDown(1);
				}
				else sendStatusCronjobCountDown(0);
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_COOK_MODE_SETTING) == 0)
		{
			if (cJSON_HasObjectItem(msgObject, "d"))
			{
				cJSON* jobCookerMode = cJSON_GetObjectItem(msgObject, "d");
				if (myCronJob_cookerModeCallback(jobCookerMode) == true)
				{
					myCronJob_reportAllCookerMode();
				}
				else sendStatusCronjobCookerMode(0);
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_DEVICE_RESET) == 0)
		{
			if (cJSON_HasObjectItem(msgObject, "d"))
			{
				if (cJSON_GetObjectItem(msgObject, "d")->valueint) 
				{
					Restart_Device(cJSON_GetObjectItem(msgObject,"d")->valueint);
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_UPDATE_FIRMWARE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) 
				{
					confirmEndOta_t.state = false;
					strcpy(confirmEndOta_t.dataSend, "");
					Flash_saveStateEndOta();
				}
			}
		}
	}
	// event type: update firmware (UF)
	else if ((strcmp(topic_filter[EVENT_TYPE], EVT_UPDATE_FIRMWARE) == 0) && (strcmp(topic_filter[USER_NAME], USER_NAME_MQTT_SMARTHIZ) == 0))
	{
		if (cJSON_HasObjectItem(msgObject, "linkOTAesp"))
		{
			linkFileEsp = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAesp")->valuestring) + 1);
            strcpy(linkFileEsp, cJSON_GetObjectItem(msgObject, "linkOTAesp")->valuestring);
			log_info("linkOTAesp: %s", linkFileEsp);
        }
		else 
		{
			reportOtaCheckLinkInvalid();
			goto deleteMsgObject;
		}

		if (checkInfoLinkFileOta()) Proto_progressUpdateFirmware();
		else reportOtaCheckLinkInvalid();
	}
	// event type: check connect (CC)
	else if ((strcmp(topic_filter[EVENT_TYPE], EVT_CHECK_CONNECT) == 0) && (strcmp(topic_filter[USER_NAME], USER_NAME_MQTT_SMARTHIZ) == 0))
	{
		MQTT_PublishCheckAlive();
	}

deleteMsgObject:
	cJSON_Delete(msgObject);
}

/*******************************************************************************
 * Process Certificate
 ******************************************************************************/
void Oxii_processCertificate(char* topic, char* data)
{
	char* part1 = NULL, *part2 = NULL, *part3 = NULL;
	part1 = strtok(topic, "/");
	if (part1 == NULL) return;
	part2 = strtok(NULL, "/");
	if (part2 == NULL) return;
	part3 = strtok(NULL, "/");
	if (part3 == NULL) return;
#ifdef AWS_PHASE_PRODUCTION
	printf("%s %s %s\n", part1, part2, part3);
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	char *part4 = NULL;
	part4 = strtok(NULL, "/");
	if (part4 == NULL) return;
	printf("%s %s %s %s\n", part1, part2, part3, part4);
#endif
#ifdef AWS_PHASE_PRODUCTION
	if (strcmp(part3, g_product_Id) != 0) return;
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	if (strcmp(part4, g_product_Id) != 0) return;
#endif

#ifdef AWS_PHASE_PRODUCTION
	if (strcmp(part2, "getcert") == 0)
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	if (strcmp(part3, "getcert") == 0)
#endif
	{
		cJSON *msgObject = cJSON_Parse(data);
		if (msgObject == NULL) return;
		if (cJSON_HasObjectItem(msgObject, "status"))
		{
			int status = cJSON_GetObjectItem(msgObject, "status")->valueint;
			printf("status get cert: %d\n", status);
			if (status == 1)
			{
				printf("only get cert one time for code change\n");
				BLE_releaseBle();
				if (cJSON_HasObjectItem(msgObject, "payload"))
				{
					cJSON *payload = cJSON_GetObjectItem(msgObject, "payload");
					if (cJSON_HasObjectItem(payload, "link"))
					{
						cJSON *link = cJSON_GetObjectItem(payload, "link");
						if (link->type == cJSON_Array)
						{
							if (cJSON_GetArraySize(link) == 2)
							{
								char* link1 = cJSON_GetStringValue(cJSON_GetArrayItem(link, 0));
								char* link2 = cJSON_GetStringValue(cJSON_GetArrayItem(link, 1));
								char* linkCert = NULL; 
								char* linkKey = NULL;
								if (strstr(link1, ".crt") != NULL && strstr(link2, ".key") != NULL)
								{
									linkCert = link1;
									linkKey = link2;
								}
								else if (strstr(link1, ".key") != NULL && strstr(link2, ".crt") != NULL)
								{
									linkCert = link2;
									linkKey = link1;
								}
								if (linkCert != NULL && linkKey != NULL && pMqttCertKey == NULL)
								{
									pMqttCertKey = (mqtt_certKey_t*)calloc(1, sizeof(mqtt_certKey_t));
									if (pMqttCertKey != NULL)
									{	
										lenCert = 0;
										lenKey = 0;
										printf("link cert: %s\n", linkCert);
										if (Http_downloadFileCertificate(linkCert) == true)
										{
											printf("%s", pMqttCertKey->cert);
											printf("link key: %s\n", linkKey);

											if (Http_downloadFileKeyMqtt(linkKey) == true)
											{
												printf("%s", pMqttCertKey->key);
												printf("%d %d\n", lenCert, lenKey);
												MqttHandle_startCheckNewCerificate();
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
		cJSON_Delete(msgObject);
	}
#ifdef AWS_PHASE_PRODUCTION
	else if (strcmp(part2, "confirm") == 0)
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	else if (strcmp(part3, "confirm") == 0)
#endif
	{
		cJSON *msgObject = cJSON_Parse(data);
		if (msgObject == NULL) return;
		if (cJSON_HasObjectItem(msgObject, "status"))
		{
			int status = cJSON_GetObjectItem(msgObject, "status")->valueint;
			printf("status confirm: %d\n", status);
			if (status == 1)
			{
				if (cJSON_HasObjectItem(msgObject, "payload"))
				{
					cJSON *payload = cJSON_GetObjectItem(msgObject, "payload");
					if (cJSON_HasObjectItem(payload, "message"))
					{
						if (strcmp("OK", cJSON_GetObjectItem(payload, "message")->valuestring) == 0)
						{
							printf("confirm ok\n");
							if (FlashHandler_saveCertKeyMqttInStore() == true)
							{
								FlashHandler_saveEnvironmentMqttInStore();
								g_mqttHaveNewCertificate = true;
								printf("restart esp after 1s\n");
                                vTaskDelay(1000/portTICK_PERIOD_MS);
								ESP_resetChip();
							}
						}
					}
				}
			}
		}
		cJSON_Delete(msgObject);
	}
	else return;
}

/*******************************************************************************
 * Flash Functions
 ******************************************************************************/
bool Flash_saveOldVersionFirmware()
{
    if (FlashHandler_setData(NAME_UPDATE_FIRMWARE, KEY_VERSION_FW_OLD, &versionFwOld_t, sizeof(versionFwOld_t)))
	{
        log_info("Set old version firmware success");
		return true;
    }
    else 
	{
        log_error("Set old version firmware fail");
		return false;
    }
}

bool Flash_saveStateOtaEsp()
{
    if (FlashHandler_setData(NAME_UPDATE_FIRMWARE, KEY_STATE_OTA_ESP, &checkStateOtaEsp, sizeof(checkStateOtaEsp)))
	{
        log_info("Set state ota esp success");
		return true;
    }
    else 
	{
        log_error("Set state ota esp fail");
		return false;
    }
}

bool Flash_saveStateEndOta()
{
    if (FlashHandler_setData(NAME_UPDATE_FIRMWARE, KEY_CF_END_OTA, &confirmEndOta_t, sizeof(confirmEndOta_t)))
	{
        log_info("Set state end ota success");
		return true;
    }
    else 
	{
        log_error("Set state end ota fail");
		return false;
    }
}

/***********************************************/