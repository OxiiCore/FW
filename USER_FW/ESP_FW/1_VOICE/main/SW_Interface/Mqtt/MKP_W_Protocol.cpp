/**
 ******************************************************************************
 * @file    MKP_W_Protocol.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "MKP_W_Protocol.h"
#include "OutputControl.h"
#include "DateTime.h"
#include "MqttHandler.h"
#include "esp32/rom/rtc.h"
#include "OTA_http.h"
#include "UART_Handler.h"
#include "HTG_Utility.h"
#include "MqttHandler.h"
#include "HttpHandler.h"
#include "FlashHandler.h"
#include "BLE_handler.h"
#include "UartVoice.h"
#include "remoteControl.h"
#include "myCronJob.h"
#include "irRemoteLib.h"
#include "voiceAuto.h"
#include "hlw8012.h"
#include "wifi_repeater.h"
#include "gateway_config.h"
#include "timeCheck.h"
#include "WatchDog.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "MKP_Protocol"

#ifndef DISABLE_LOG_ALL
#define MKP_PROTOCOL_LOG_INFO_ON
#endif

#ifdef MKP_PROTOCOL_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define EVT_CONTROL_PROPERTY "CP"
#define EVT_SCHEDULE_CHANGE "SC"
#define EVT_UPDATE_FIRMWARE "UF"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool begin_active_device, end_active_device;
extern bool voiceAutoCheckModeDefault;
extern bool needCheckVersionEspOTA;
extern bool confirmCallSwitch;
extern bool isHardReset;
extern bool checkStateIrSendCmd;
extern bool g_mqttHaveNewCertificate;
extern bool calculateThreshold;
extern char topic_filter[4][30];
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint16_t mcuFirmVer;
extern dataInfoWifiRepeater_t infoWifiRepeater;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool checkStateOtaMcu = false, checkStateOtaEsp = false;
bool checkLinkFileEsp = false, checkLinkFileRa = false;
char *linkFileEsp, *linkFileRa;
uint16_t lenCert = 0;
uint16_t lenKey = 0;
VersionFwOld VersionFwOld_t;
ConfirmEndOta ConfirmEndOta_t;
mqtt_certKey_t *pMqttCertKey = NULL;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void PROTO_getCronJob(uint8_t valueSend)
{
	//neu timemaintain == 0 thi moi get
	char data[10]= "";
	sprintf(data, "%d",valueSend);
	MQTT_publishData((char *)data, PRO_CODE_F_CRONJOB);
}

void PROTO_replyPowerConfig()
{
	//neu timemaintain == 0 thi moi get
	char data[20]= "";
	sprintf(data, "%d",hlw8012_getPowerMutiplier());
	MQTT_publishData((char *)data, PROPERTY_CODE_PWR_CONFIG);
}

void PROTO_replyCronJob(char* data)
{
	MQTT_publishWithData(data, PRO_CODE_F_CRONJOB_SETTING);
}

void PROTO_replyEnableIcon(char* data)
{
	MQTT_publishWithData(data, PRO_CODE_F_ICON_ENABLE);
}

void PROTO_replyIrSend(char* data)
{
	MQTT_publishWithData(data, PRO_CODE_F_IR_SEND);
}

void PROTO_replyIrHvac(char* data)
{
	MQTT_publishWithData(data, PRO_CODE_F_IR_HVAC);
}

void PROTO_replyIrErrorCode(int error, char* propertyCode)
{
	char buf[30];
	sprintf(buf, "%d",error);
	MQTT_publishData(buf, propertyCode);
}

void PROTO_replyVoiceSetting(char* data)
{
	MQTT_publishWithData(data, PRO_CODE_F_VOICE_SETTING);
}

void PROTO_processUpdateProperty(cJSON *msgObject, const char *propertyCode)
{
    if(strcmp(propertyCode,PROPERTY_CODE_W_SWITCH) == 0)
    {
        if(cJSON_HasObjectItem(msgObject,"d") && cJSON_HasObjectItem(msgObject,"lid"))
        {
            uartVoice_sendSwitchState(atoi(cJSON_GetObjectItem(msgObject,"lid")->valuestring), cJSON_GetObjectItem(msgObject,"d")->valueint);
        }
    }
    else if(strcmp(propertyCode, PROPERTY_CODE_LOCK_TOUCH) == 0)
    {
        if(cJSON_HasObjectItem(msgObject,"d"))
        {
            uartVoice_sendLockTouch(cJSON_GetObjectItem(msgObject,"d")->valueint);
        }
    }
        
}

/*******************************************************************************
 * Task Process Update Firmware
 ******************************************************************************/
static void task_processUF(void *arg)
{
	char dataUpdateFirmware[100];
	bool reCheckLinkEsp = false;

	log_warning("Begin task process update firmware");
	if (strcmp(linkFileRa, "none") != 0)
	{
		checkStateOtaMcu = true;

		OTA_http_DoOTA(linkFileRa, PHASE_OTA_MCU_VOICE);
		while (checkStateOtaMcu)
		{
			log_info("Updating Firmware MCU...");
			vTaskDelay(10000/ portTICK_RATE_MS);
		}
		vTaskDelay(10000/ portTICK_RATE_MS); // chờ 10s để quá trình OTA mcu kết thúc hoàn toàn

		if (VersionFwOld_t.VersionMcuOld != mcuFirmVer)
		{
			if (strcmp(linkFileEsp, "none") == 0) reCheckLinkEsp = true;
			switch (VersionFwOld_t.caseUpdateFw)
			{
				case 2:
					sprintf(dataUpdateFirmware,"{\"Begin\":%d,\"UpdateMcu\":1,\"UpdateEsp\":\"none\",\"End\":%d}", !reCheckLinkEsp, reCheckLinkEsp);
					break;
				case 4:
					sprintf(dataUpdateFirmware,"{\"Begin\":%d,\"UpdateMcu\":1,\"UpdateEsp\":0,\"End\":%d}", !reCheckLinkEsp, reCheckLinkEsp);
					break;
			}
			MQTT_PublishStateUpdateFirmware(dataUpdateFirmware);
			VersionFwOld_t.VersionMcuOld = mcuFirmVer;
			Flash_saveOldVersionFirmware();
			if (reCheckLinkEsp) 
			{
				ConfirmEndOta_t.state = true;
				strcpy(ConfirmEndOta_t.dataSend, dataUpdateFirmware);
				Flash_saveStateEndOta();
				goto endProcessUF;
			}
		}
		else 
		{
			switch (VersionFwOld_t.caseUpdateFw)
			{
				case 2:
					sprintf(dataUpdateFirmware,"{\"Begin\":0,\"UpdateMcu\":0,\"UpdateEsp\":\"none\",\"End\":1}");
					break;
				case 4:
					sprintf(dataUpdateFirmware,"{\"Begin\":0,\"UpdateMcu\":0,\"UpdateEsp\":0,\"End\":1}");
					break;
			}
			MQTT_PublishStateUpdateFirmware(dataUpdateFirmware);
			ConfirmEndOta_t.state = true;
			strcpy(ConfirmEndOta_t.dataSend, dataUpdateFirmware);
			Flash_saveStateEndOta();
			ESP_resetChip();
			goto endProcessUF;
		}
	}

	if (strcmp(linkFileEsp, "none") != 0)
	{
		needCheckVersionEspOTA = false;
		checkStateOtaEsp = true;
		Flash_saveStateOtaEsp();
		OTA_http_DoOTA(linkFileEsp, PHASE_OTA_ESP);
	}

endProcessUF:
	vTaskDelay(2000/portTICK_PERIOD_MS);
	free(linkFileEsp);
	free(linkFileRa);
	log_warning("Delete task process update firmware");
    vTaskDelete(NULL);
}

void PROTO_progressUpdateFirmware()
{
	char dataUpdateFirmware[100];
	switch (VersionFwOld_t.caseUpdateFw)
	{
		case 2:
			sprintf(dataUpdateFirmware,"{\"Begin\":1,\"UpdateMcu\":0,\"UpdateEsp\":\"none\",\"End\":0}");
			break;
		case 3:
			sprintf(dataUpdateFirmware,"{\"Begin\":1,\"UpdateMcu\":\"none\",\"UpdateEsp\":0,\"End\":0}");
			break;
		case 4:
			sprintf(dataUpdateFirmware,"{\"Begin\":1,\"UpdateMcu\":0,\"UpdateEsp\":0,\"End\":0}");
			break;
	}
	MQTT_PublishStateUpdateFirmware(dataUpdateFirmware);

	VersionFwOld_t.VersionEspOld = FIRM_VER;
	VersionFwOld_t.VersionMcuOld = mcuFirmVer;
	Flash_saveOldVersionFirmware();

	BLE_releaseBle();

	xTaskCreate(task_processUF,"task_processUF", 4*1024, NULL, 5, NULL);
}

static void task_checkStateServer(void *arg) 
{
	uint8_t delayTimeSendStateOta = 0;

	log_warning("Begin task check state server");
	while (ConfirmEndOta_t.state)
	{
		vTaskDelay(1000/portTICK_PERIOD_MS);
		delayTimeSendStateOta++;
		if (delayTimeSendStateOta > 60)
		{
			delayTimeSendStateOta = 0;
			MQTT_PublishStateUpdateFirmware(ConfirmEndOta_t.dataSend);
		}
	}

	log_warning("Delete task check state server");
	vTaskDelay(100/portTICK_PERIOD_MS);
	vTaskDelete(NULL);
}

void checkEndOtaFromServer()
{
	xTaskCreate(task_checkStateServer,"task_checkStateServer", 2048, NULL, 5, NULL);
}

void checkUpdateVerFwEsp()
{
	char dataUpdateFirmware[100];
    if (VersionFwOld_t.VersionEspOld != FIRM_VER)
    {
	   	switch (VersionFwOld_t.caseUpdateFw)
		{
			case 3:
				sprintf(dataUpdateFirmware,"{\"Begin\":0,\"UpdateMcu\":\"none\",\"UpdateEsp\":1,\"End\":1}");
				break;
			case 4:
				sprintf(dataUpdateFirmware,"{\"Begin\":0,\"UpdateMcu\":1,\"UpdateEsp\":1,\"End\":1}");
				break;
		}
	    MQTT_PublishStateUpdateFirmware(dataUpdateFirmware);
		ConfirmEndOta_t.state = true;
		strcpy(ConfirmEndOta_t.dataSend, dataUpdateFirmware);
		Flash_saveStateEndOta();
        VersionFwOld_t.VersionEspOld = FIRM_VER;
        Flash_saveOldVersionFirmware();
		checkStateOtaEsp = false;
    	Flash_saveStateOtaEsp();
    }
	else
	{
		switch (VersionFwOld_t.caseUpdateFw)
		{
			case 3:
				sprintf(dataUpdateFirmware,"{\"Begin\":0,\"UpdateMcu\":\"none\",\"UpdateEsp\":0,\"End\":1}");
				break;
			case 4:
				sprintf(dataUpdateFirmware,"{\"Begin\":0,\"UpdateMcu\":0,\"UpdateEsp\":0,\"End\":1}");
				break;
		}
		MQTT_PublishStateUpdateFirmware(dataUpdateFirmware);
		ConfirmEndOta_t.state = true;
		strcpy(ConfirmEndOta_t.dataSend, dataUpdateFirmware);
		Flash_saveStateEndOta();
		checkStateOtaEsp = false;
    	Flash_saveStateOtaEsp();
		ESP_resetChip();
	}
}

bool Flash_saveOldVersionFirmware()
{
    if (FlashHandler_setData(NAME_VERSION_FW_OLD, KEY_VERSION_FW_OLD, &VersionFwOld_t, sizeof(VersionFwOld_t))){
        log_info("Set old version firmware success");
		return true;
    }
    else {
        log_error("Set old version firmware fail");
		return false;
    }
}

bool Flash_saveStateOtaEsp()
{
    if (FlashHandler_setData(NAME_VERSION_FW_ESP, KEY_VERSION_FW_OLD, &checkStateOtaEsp, sizeof(checkStateOtaEsp))){
        log_info("Set state ota esp success");
		return true;
    }
    else {
        log_error("Set state ota esp fail");
		return false;
    }
}

bool Flash_saveStateEndOta()
{
    if (FlashHandler_setData(NAME_CONFIRM_END_OTA, KEY_VERSION_FW_OLD, &ConfirmEndOta_t, sizeof(ConfirmEndOta_t))){
        log_info("Set state end ota success");
		return true;
    }
    else {
        log_error("Set state end ota fail");
		return false;
    }
}

bool checkInfoLinkFileOtaEsp(char* linkEsp)
{
	char *findStrEsp, *findInfoVersion;
	char *infoMcu, *infoModel, *infoVersionCommon, *infoVersionEsp, *infoVersionRa, *infoVersionMSP;

	findStrEsp = strstr(linkEsp, "ESP-");
	if (findStrEsp == NULL) {
		log_error("Link file esp invalid");
		return false;
	}
	else {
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
				infoVersionRa = strtok(NULL, "-");
				if ((infoVersionRa == NULL) || (strlen(infoVersionRa) < MIN_LEN_RA) || (strlen(infoVersionRa) > MAX_LEN_RA)) {
					log_error("Link file esp invalid");
					return false;
				}
				infoVersionMSP = strtok(NULL, "-");
				if ((infoVersionMSP == NULL) || (strlen(infoVersionMSP) < MIN_LEN_MSP) || (strlen(infoVersionMSP) > MAX_LEN_MSP)) {
					log_error("Link file esp invalid");
					return false;
				}
				else {
					log_info("Common verion name: %s", infoVersionCommon);
					log_info("ESP verion name: %s", infoVersionEsp);
					log_info("RA verion name: %s", infoVersionRa);
					log_info("MSP verion name: %s", infoVersionMSP);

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

bool checkInfoLinkFileOtaRa(char* linkRa)
{
	char *findStrRa, *findInfoVersion;
	char *infoMcu, *infoModel, *infoVersionCommon, *infoVersionEsp, *infoVersionRa, *infoVersionMSP;

	findStrRa = strstr(linkRa, "RA-");
	if (findStrRa == NULL) {
		log_error("Link file ra invalid");
		return false;
	}
	else {
		log_info("Name file: %s", findStrRa);
		
		infoMcu = strtok(findStrRa, "-");
		log_info("MCU name: %s", infoMcu);

		infoModel = strtok(NULL, "-");
		if (infoModel == NULL) {
			log_error("Link file ra invalid");
			return false;
		}
		else {
			if (strcmp(infoModel, MODEL_NAME) == 0) {
				log_info("Model: %s", infoModel);

				infoVersionCommon = strtok(NULL, "-");
				if ((infoVersionCommon == NULL) || (strlen(infoVersionCommon) < MIN_LEN_COMMON) || (strlen(infoVersionCommon) > MAX_LEN_COMMON)) {
					log_error("Link file ra invalid");
					return false;
				}
				infoVersionEsp = strtok(NULL, "-");
				if ((infoVersionEsp == NULL) || (strlen(infoVersionEsp) < MIN_LEN_ESP) || (strlen(infoVersionEsp) > MAX_LEN_ESP)) {
					log_error("Link file ra invalid");
					return false;
				}
				infoVersionRa = strtok(NULL, "-");
				if ((infoVersionRa == NULL) || (strlen(infoVersionRa) < MIN_LEN_RA) || (strlen(infoVersionRa) > MAX_LEN_RA)) {
					log_error("Link file ra invalid");
					return false;
				}
				infoVersionMSP = strtok(NULL, "-");
				if ((infoVersionMSP == NULL) || (strlen(infoVersionMSP) < MIN_LEN_MSP) || (strlen(infoVersionMSP) > MAX_LEN_MSP)) {
					log_error("Link file ra invalid");
					return false;
				}
				else {
					log_info("Common verion name: %s", infoVersionCommon);
					log_info("ESP verion name: %s", infoVersionEsp);
					log_info("RA verion name: %s", infoVersionRa);
					log_info("MSP verion name: %s", infoVersionMSP);

					findInfoVersion = strtok(infoVersionCommon, "_");
					if (findInfoVersion == NULL) {
						log_error("Link file ra invalid");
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
									log_warning("Common verion: %d", checkVerCommon_Temp);
									findInfoVersion = strtok(infoVersionRa, "_");
									if (findInfoVersion == NULL) {
										log_error("Link file ra invalid");
										return false;
									}
									else {
										if (strcmp(findInfoVersion, "RA") == 0) {
											log_info("Type verion: %s", findInfoVersion);

											findInfoVersion = strtok(NULL, "_");
											if (findInfoVersion != NULL) {
												int checkVerRa_Temp = 0;
												checkVerRa_Temp = atoi(findInfoVersion);
												if (checkVerRa_Temp > mcuFirmVer) {
													log_info("RA verion: %d", checkVerRa_Temp);
													return true;
												}
												else {
													log_error("RA version invalid");
													return false;
												}
											}
											else {
												log_error("RA version invalid");
												return false;
											}
										}
										else {
											log_error("RA version name invalid");
											return false;
										}
									}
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
	char linkFileEsp_t[300], linkFileRa_t[300];

	if ((strcmp(linkFileEsp, "none") == 0) && (strcmp(linkFileRa, "none") == 0)) VersionFwOld_t.caseUpdateFw = 1;
	else if ((strcmp(linkFileEsp, "none") == 0) && (strcmp(linkFileRa, "none") != 0)) VersionFwOld_t.caseUpdateFw = 2;
	else if ((strcmp(linkFileEsp, "none") != 0) && (strcmp(linkFileRa, "none") == 0)) VersionFwOld_t.caseUpdateFw = 3;
	else if ((strcmp(linkFileEsp, "none") != 0) && (strcmp(linkFileRa, "none") != 0)) VersionFwOld_t.caseUpdateFw = 4;

	if (VersionFwOld_t.caseUpdateFw == 1) {
		log_error("None link file");
		return false;
	}
	else if (VersionFwOld_t.caseUpdateFw == 2) {
		strcpy(linkFileRa_t, linkFileRa);
		checkLinkFileRa = checkInfoLinkFileOtaRa(linkFileRa_t);
		return checkLinkFileRa;
	}
	else if (VersionFwOld_t.caseUpdateFw == 3) {
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkInfoLinkFileOtaEsp(linkFileEsp_t);
		return checkLinkFileEsp;
	}
	else if (VersionFwOld_t.caseUpdateFw == 4) {
		strcpy(linkFileRa_t, linkFileRa);
		checkLinkFileRa = checkInfoLinkFileOtaRa(linkFileRa_t);

		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkInfoLinkFileOtaEsp(linkFileEsp_t);

		if (checkLinkFileEsp && checkLinkFileRa) return true;
		else return false;
	}
	else return false;
}

void caseUpdateCheckLinkOta()
{
	char dataCheckLinkOta[100];
	switch (VersionFwOld_t.caseUpdateFw)
	{
		case 1:
			sprintf(dataCheckLinkOta,"{\"Begin\":0,\"UpdateMcu\":\"none\",\"UpdateEsp\":\"none\",\"End\":1}");
			break;
		case 2:
			sprintf(dataCheckLinkOta,"{\"Begin\":0,\"UpdateMcu\":-1,\"UpdateEsp\":\"none\",\"End\":1}");
			break;
		case 3:
			sprintf(dataCheckLinkOta,"{\"Begin\":0,\"UpdateMcu\":\"none\",\"UpdateEsp\":-1,\"End\":1}");
			break;
		case 4:
			sprintf(dataCheckLinkOta,"{\"Begin\":0,\"UpdateMcu\":%d,\"UpdateEsp\":%d,\"End\":1}", (checkLinkFileRa == false) ? -1 : 0, (checkLinkFileEsp == false) ? -1 : 0);
			break;
	}
	MQTT_PublishStateUpdateFirmware(dataCheckLinkOta);
	free(linkFileEsp);
	free(linkFileRa);
}

/*******************************************************************************
 * Process Data Receive From Server
 ******************************************************************************/
void PROTO_processCmd(char *data)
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
		if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_ACTIVE_DEVICE) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				if(cJSON_GetObjectItem(msgObject,"d")->valueint) end_active_device = true;
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_WIFI_REPEATER) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				Wifi_changeModeWifi(cJSON_GetObjectItem(msgObject,"d")->valueint);
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_SMART_REPEATER) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) Wifi_enableSmartRepeater();
				else Wifi_disableSmartRepeater();
			}
		}
		// else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_CALL_SWITCH) == 0)
		// {
		// 	if(cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		if (!confirmCallSwitch) uartVoice_sendCallSwitch(atoi(topic_filter[LOCAL_ID]), cJSON_GetObjectItem(msgObject,"d")->valueint);
		// 		else log_warning("Call switch is running");
		// 	}
		// }
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_CHANGE_WIFI) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				if (isHardReset) {
					log_warning("Hard reset is running");
					goto deleteMsgObject;
				}
				if(cJSON_GetObjectItem(msgObject,"d")->valueint) GatewayConfig_init();
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_USER_DATA) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				if (isHardReset) {
					log_warning("Hard reset is running");
					goto deleteMsgObject;
				}
				cJSON* userData = cJSON_GetObjectItem(msgObject,"d");
				if(cJSON_HasObjectItem(userData,"userId") && cJSON_HasObjectItem(userData,"removeDevice"))
				{
					if(cJSON_GetObjectItem(userData,"removeDevice")->valueint)
					{
						GatewayConfig_removeUser(cJSON_GetObjectItem(userData,"userId")->valueint);
					}
				}
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_W_SWITCH) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				uartVoice_sendSwitchState(atoi(topic_filter[LOCAL_ID]), cJSON_GetObjectItem(msgObject,"d")->valueint);
				MQTT_PublishActivityLog(atoi(topic_filter[LOCAL_ID]), cJSON_GetObjectItem(msgObject,"d")->valueint, "server_stateSwitch");
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_LOCK_TOUCH) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				uartVoice_sendLockTouch(cJSON_GetObjectItem(msgObject,"d")->valueint);
				MQTT_PublishActivityLog(1, cJSON_GetObjectItem(msgObject,"d")->valueint, "server_lockTouch");
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_STATE_MODE) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				uint8_t stateMode_t = (uint8_t)cJSON_GetObjectItem(msgObject,"d")->valueint;
				if(stateMode_t > 2) MQTT_PublishDataCommon("-1", PROPERTY_CODE_STATE_MODE);
				else 
				{
					uartVoice_sendStateMode(stateMode_t);
					MQTT_PublishActivityLog(1, stateMode_t, "server_stateMode");
				}
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_ENERGY_CONFIRM) == 0)
        {
            if(cJSON_HasObjectItem(msgObject,"d"))
            {
                if(cJSON_GetObjectItem(msgObject,"d")->valueint) myCronJob_resetPower();
            }
        }
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_GET_ENERGY) == 0)
        {
            if(cJSON_HasObjectItem(msgObject,"d"))
            {
                uartVoice_sendGetEnergy();
            }
        }
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_SETTING_DAILY) == 0)
        {
            if(cJSON_HasObjectItem(msgObject,"d"))
            {
                setStatePowerDaily(cJSON_GetObjectItem(msgObject,"d")->valueint);
            }
        }
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_PWR_CONFIG) == 0)
        {
            if(cJSON_HasObjectItem(msgObject,"d"))
            {
				cJSON* dd = cJSON_GetObjectItem(msgObject,"d");
				if(cJSON_IsNumber(dd))
				{
					double percent = dd->valuedouble;
	                if(hlw8012_setPowerMultiplierPercent(percent))
					{
						PROTO_replyPowerConfig();
					}
				}
            }
        }
		else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_SET_PWR_THRESHOLD) == 0)
        {
            if(cJSON_HasObjectItem(msgObject,"d"))
            {
				cJSON* pwr_setThreshold = cJSON_GetObjectItem(msgObject,"d");
				if(cJSON_HasObjectItem(pwr_setThreshold,"active") && cJSON_HasObjectItem(pwr_setThreshold,"pwrThreshold"))
				{
					hlw8012_setPowerThreshold(cJSON_GetObjectItem(pwr_setThreshold,"active")->valueint, cJSON_GetObjectItem(pwr_setThreshold,"pwrThreshold")->valueint);
				}
            }
        }
		// else if(strcmp(topic_filter[PROPERTY_CODE],PROPERTY_CODE_ERROR_BLINK) == 0)
		// {
		// 	if(cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		uartVoice_sendBlinkError(cJSON_GetObjectItem(msgObject,"d")->valueint,1);
		// 	}
		// }
		else if(strcmp(topic_filter[PROPERTY_CODE], PROPERTY_RC_LEARN) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				remoteControl_learnRequest(cJSON_GetObjectItem(msgObject,"d")->valueint);
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE], PROPERTY_RC_TEST) == 0)
		{
			if (checIrSendCommand()) goto deleteMsgObject;
			remoteControl_testRc(cJSON_GetObjectItem(msgObject,"d")->valuestring);
		}
		else if(strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_CRONJOB_SETTING) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* cronJobList = cJSON_GetObjectItem(msgObject,"d");
				if(myCronJob_getJobCallback(cronJobList) == true)
				{
					myCronJob_reportAllJob();
				}
				else PROTO_getCronJob(0);
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_ICON_ENABLE) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* icon = cJSON_GetObjectItem(msgObject,"d");
				if(cJSON_HasObjectItem(icon,"e"))
				{
					if(cJSON_GetObjectItem(icon,"e")->valueint)
					{
						Out_setEnableIcon(true, 0, 23);
					}
					else
					{
						if(cJSON_HasObjectItem(icon,"r"))
						{
							cJSON* range = cJSON_GetObjectItem(icon,"r");
							Out_setEnableIcon(false, cJSON_GetArrayItem(range,0)->valueint,cJSON_GetArrayItem(range,1)->valueint);
						}
					}
				}
				PROTO_replyEnableIcon(data);

			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_IR_SEND) == 0)
		{
			if (checIrSendCommand()) goto deleteMsgObject;
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* irSend = cJSON_GetObjectItem(msgObject,"d");
				int error = irRemoteLib_controlIrSend(irSend); 
				if(error == 0)
				{
					PROTO_replyIrSend(data);
				}
				else
				{
					checkStateIrSendCmd = false;
					PROTO_replyIrErrorCode(error, PRO_CODE_F_IR_SEND);
				}
				
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_IR_HVAC) == 0)
		{
			if (checIrSendCommand()) goto deleteMsgObject;
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* irHvac = cJSON_GetObjectItem(msgObject,"d");
				int error = irRemoteLib_controlIrHvac(irHvac); 
				if(error == 0)
				{
					PROTO_replyIrHvac(data);
				}
				else
				{
					checkStateIrSendCmd = false;
					PROTO_replyIrErrorCode(error, PRO_CODE_F_IR_HVAC);
				}
				
			}
		}
		// else if(strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_IR_ID_SETTING) == 0) 
		// {
		// 	if(cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		remoteControl_idSettingLearnRequest(cJSON_GetObjectItem(msgObject,"d")->valueint);
		// 	}
		// }
		else if(strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_SAVE_IR_NONAC) == 0)
		{
			remoteControl_processIrNonAcSaveLocal(data);
		}
		else if(strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_SAVE_IR_AC) == 0)
		{
			remoteControl_processIrAcSaveLocal(data);
		}
		else if(strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_IR_LOCAL_SETTING) == 0)
		{
			remoteControl_processDeleteAllIrLocal(data);
		}
		else if(strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_VOICE_SETTING) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				if (voiceAutoCheckModeDefault)
				{
					voiceAutoCheckModeDefault = false;
					Flash_saveVoiceAutoDefault();
				}
				cJSON* voiceSetting = cJSON_GetObjectItem(msgObject,"d");
				if(voiceAuto_parseRule(voiceSetting) == true)
				{
					PROTO_replyVoiceSetting(data);
				}				
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_UPDATE_FIRMWARE) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) 
				{
					ConfirmEndOta_t.state = false;
					strcpy(ConfirmEndOta_t.dataSend,"");
					Flash_saveStateEndOta();
				}
			}
		}
		else if(strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_DEVICE_RESET) == 0)
		{
			if(cJSON_HasObjectItem(msgObject,"d"))
			{
				Restart_Switch(cJSON_GetObjectItem(msgObject,"d")->valueint);
			}
		}
	}
	// event type: update firmware (UF)
	else if ((strcmp(topic_filter[EVENT_TYPE], EVT_UPDATE_FIRMWARE) == 0) && (strcmp(topic_filter[USER_NAME], USER_NAME_MQTT_SMARTHIZ) == 0))
	{
		if(cJSON_HasObjectItem(msgObject, "linkOTAesp"))
		{
			linkFileEsp = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAesp")->valuestring) + 1);
            strcpy(linkFileEsp, cJSON_GetObjectItem(msgObject, "linkOTAesp")->valuestring);
			log_info("linkOTAesp: %s", linkFileEsp);
        }
		if(cJSON_HasObjectItem(msgObject, "linkOTAmcu"))
		{
			linkFileRa = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAmcu")->valuestring) + 1);
            strcpy(linkFileRa, cJSON_GetObjectItem(msgObject, "linkOTAmcu")->valuestring);
			log_info("linkOTAmcu: %s", linkFileRa);
        }

		if (checkInfoLinkFileOta()) PROTO_progressUpdateFirmware();
		else caseUpdateCheckLinkOta();
	}
	// event type: schedule change (SC)
	else if (strcmp(topic_filter[EVENT_TYPE], EVT_SCHEDULE_CHANGE) == 0)
	{
		// chưa xử lý
	}

deleteMsgObject:
	cJSON_Delete(msgObject);
}

/*******************************************************************************
 * Process Certificate
 ******************************************************************************/
void PROTO_processCertificate(char* topic, char* data)
{
	char* part1 = NULL, *part2 = NULL, *part3 = NULL;
	part1 = strtok(topic, "/");if(part1 == NULL) return;
	part2 = strtok(NULL, "/");if(part2 == NULL) return;
	part3 = strtok(NULL, "/");if(part3 == NULL) return;
#ifdef AWS_PHASE_PRODUCTION
	printf("%s %s %s\n", part1, part2, part3);
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	char *part4 = NULL;
	part4 = strtok(NULL, "/");if(part4 == NULL) return;
	printf("%s %s %s %s\n", part1, part2, part3, part4);
#endif
	//can sua lai theo fomat moi co filter product Id
#ifdef AWS_PHASE_PRODUCTION
	if(strcmp(part3, g_product_Id) != 0) return;
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	if(strcmp(part4, g_product_Id) != 0) return;
#endif

#ifdef AWS_PHASE_PRODUCTION
	if(strcmp(part2, "getcert") == 0)
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	if(strcmp(part3, "getcert") == 0)
#endif
	{
		cJSON *msgObject = cJSON_Parse(data);
		if(msgObject == NULL) return;
		if(cJSON_HasObjectItem(msgObject, "status"))
		{
			int status = cJSON_GetObjectItem(msgObject, "status")->valueint;
			printf("status get cert: %d\n", status);
			if(status == 1)
			{
				printf("only get cert one time for code test\n");
				BLE_releaseBle();
				if(cJSON_HasObjectItem(msgObject, "payload"))
				{
					cJSON *payload = cJSON_GetObjectItem(msgObject, "payload");
					if(cJSON_HasObjectItem(payload, "link"))
					{
						cJSON *link = cJSON_GetObjectItem(payload, "link");
						if(link->type == cJSON_Array)
						{
							if(cJSON_GetArraySize(link) == 2)
							{
								char* link1 = cJSON_GetStringValue(cJSON_GetArrayItem(link, 0));
								char* link2 = cJSON_GetStringValue(cJSON_GetArrayItem(link, 1));
								char* linkCert = NULL; char* linkKey = NULL;
								if(strstr(link1, ".crt") != NULL && strstr(link2, ".key") != NULL)
								{
									linkCert = link1;
									linkKey = link2;
								}
								else if(strstr(link1, ".key") != NULL && strstr(link2, ".crt") != NULL){
									linkCert = link2;
									linkKey = link1;
								}
								if(linkCert != NULL && linkKey != NULL && pMqttCertKey == NULL)
								{
									pMqttCertKey = (mqtt_certKey_t*)calloc(1,sizeof(mqtt_certKey_t));
									if(pMqttCertKey != NULL)
									{	
										lenCert = 0;
										lenKey = 0;
										printf("link cert: %s\n",linkCert);
										if(Http_downloadFileCertificate(linkCert) == true)
										{
											printf("%s",pMqttCertKey->cert);
											// log_info("Free heap: %d bytes\n", xPortGetFreeHeapSize());
											printf("link key: %s\n", linkKey);

											if(Http_downloadFileKeyMqtt(linkKey) == true)
											{
												printf("%s",pMqttCertKey->key);
												printf("%d %d\n",lenCert, lenKey);
												MqttHandle_startCheckNewCerificate();
											}
										}

										// free(pMqttCertKey);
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
	else if(strcmp(part2, "confirm") == 0)
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	else if(strcmp(part3, "confirm") == 0)
#endif
	{

		cJSON *msgObject = cJSON_Parse(data);
		if(msgObject == NULL) return;
		if(cJSON_HasObjectItem(msgObject, "status"))
		{
			int status = cJSON_GetObjectItem(msgObject, "status")->valueint;
			printf("status confirm: %d\n", status);
			if(status == 1)
			{
				if(cJSON_HasObjectItem(msgObject, "payload"))
				{
					cJSON *payload = cJSON_GetObjectItem(msgObject, "payload");
					if(cJSON_HasObjectItem(payload,"message"))
					{
						if(strcmp("OK",cJSON_GetObjectItem(payload, "message")->valuestring) == 0)
						{
							printf("confirm ok\n");
							if(FlashHandler_saveCertKeyMqttInStore() == true)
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

/***********************************************/