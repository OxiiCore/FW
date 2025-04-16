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
extern bool needCheckVersionEspOta;
extern bool g_mqttHaveNewCertificate;
extern char topic_filter[4][30];
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint16_t cook1_mcu_firm;
extern uint16_t cook2_mcu_firm;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool s_taskUpdateFirmware = false;
bool checkStateOtaEsp = false, checkStateOtaRx = false;
char *linkFileEsp = NULL, *linkFileRx1 = NULL, *linkFileRx2 = NULL;
char *valueMd5Esp = NULL, *valueMd5Rx1 = NULL, *valueMd5Rx2 = NULL;

uint16_t lenCert = 0;
uint16_t lenKey = 0;

versionFwOld versionFwOld_t = {
	.old_version_esp = 0,
	.old_version_rx1 = 0,
	.old_version_rx2 = 0,
	.caseUpdateFw = -1,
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
	switch (versionFwOld_t.caseUpdateFw)
	{
		case 1: // OTA ESP
			{
				log_warning(" --> OTA For ESP");
				if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_ESP) == true)
				{
					char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
					MQTT_PublishStateUpdateFirmware(data_send);

					needCheckVersionEspOta = false;
					checkStateOtaEsp = true;
					Flash_saveStateOtaEsp();
					
					OTA_Http_Do_Ota(PHASE_OTA_MCU_ESP);
					OTA_Program_Esp();
				}
				else 
				{
					char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Fail\"}";
					MQTT_PublishStateUpdateFirmware(data_send);
					reportOtaFailure();
				}
			}
			break;
		case 2:	// OTA ESP & RX1
			{
				uint8_t step_ota = 1;
				switch (step_ota)
				{
					case 1: // OTA For RX1
						log_warning(" --> OTA For RX1");
						if (OTA_Md5_Checksum_File(linkFileRx1, PHASE_OTA_MCU_RX1) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Rx1_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaRx = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_RX1);

							while (checkStateOtaRx)
							{
								log_warning(" --> Updating Firmware Mcu RX1...");
								vTaskDelay(5000/portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/portTICK_PERIOD_MS); // chờ 5s để quá trình OTA RX1 kết thúc hoàn toàn

							if (versionFwOld_t.old_version_rx1 != cook1_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Rx1_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_rx1 = cook1_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 2;
								vTaskDelay(5000/portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Rx1_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_rx1 = cook1_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Rx1_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 2: // OTA For ESP
						log_warning(" --> OTA For ESP");
						if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_ESP) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							needCheckVersionEspOta = false;
							checkStateOtaEsp = true;
							Flash_saveStateOtaEsp();
							
							OTA_Http_Do_Ota(PHASE_OTA_MCU_ESP);
							OTA_Program_Esp();
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
						break;
				}
			}
			break;
		case 3: // OTA ESP & RX2
			{
				uint8_t step_ota = 1;
				switch (step_ota)
				{
					case 1: // OTA For RX2
						log_warning(" --> OTA For RX2");
						if (OTA_Md5_Checksum_File(linkFileRx2, PHASE_OTA_MCU_RX2) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Rx2_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaRx = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_RX2);

							while (checkStateOtaRx)
							{
								log_warning(" --> Updating Firmware Mcu RX2...");
								vTaskDelay(5000/portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/portTICK_PERIOD_MS); // chờ 5s để quá trình OTA RX2 kết thúc hoàn toàn

							if (versionFwOld_t.old_version_rx2 != cook2_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Rx2_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_rx2 = cook2_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 2;
								vTaskDelay(5000/portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Rx2_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_rx2 = cook2_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Rx2_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 2: // OTA For ESP
						log_warning(" --> OTA For ESP");
						if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_ESP) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							needCheckVersionEspOta = false;
							checkStateOtaEsp = true;
							Flash_saveStateOtaEsp();
							
							OTA_Http_Do_Ota(PHASE_OTA_MCU_ESP);
							OTA_Program_Esp();
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
						break;
				}
			}
			break;
		case 4:	// OTA ESP & RX1 & RX2
			{
				uint8_t step_ota = 1;
				switch (step_ota)
				{
					case 1: // OTA For RX1
						log_warning(" --> OTA For RX1");
						if (OTA_Md5_Checksum_File(linkFileRx2, PHASE_OTA_MCU_RX1) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Rx1_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaRx = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_RX1);

							while (checkStateOtaRx)
							{
								log_warning(" --> Updating Firmware Mcu RX1...");
								vTaskDelay(5000/portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/portTICK_PERIOD_MS); // chờ 5s để quá trình OTA RX1 kết thúc hoàn toàn

							if (versionFwOld_t.old_version_rx1 != cook1_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Rx1_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_rx1 = cook1_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 2;
								vTaskDelay(5000/portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Rx1_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_rx1 = cook1_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Rx1_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 2: // OTA For RX2
						log_warning(" --> OTA For RX2");
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Rx2_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaRx = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_RX2);

							while (checkStateOtaRx)
							{
								log_warning(" --> Updating Firmware Mcu RX2...");
								vTaskDelay(5000/portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/portTICK_PERIOD_MS); // chờ 5s để quá trình OTA RX2 kết thúc hoàn toàn

							if (versionFwOld_t.old_version_rx2 != cook2_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Rx2_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_rx2 = cook2_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 3;
								vTaskDelay(5000/portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Rx2_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_rx2 = cook2_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
					case 3: // OTA For ESP
						log_warning(" --> OTA For ESP");
						if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_ESP) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							needCheckVersionEspOta = false;
							checkStateOtaEsp = true;
							Flash_saveStateOtaEsp();
							
							OTA_Http_Do_Ota(PHASE_OTA_MCU_ESP);
							OTA_Program_Esp();
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
						break;
				}
			}
			break;
	}

	vTaskDelay(1000/portTICK_PERIOD_MS);
	log_warning("Delete task process update firmware");
	s_taskUpdateFirmware = false;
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

	versionFwOld_t.old_version_esp = FIRM_VER;
	versionFwOld_t.old_version_rx1 = cook1_mcu_firm;
	versionFwOld_t.old_version_rx2 = cook2_mcu_firm;
	Flash_saveOldVersionFirmware();

	BLE_releaseBle();

	xTaskCreate(task_processUF, "task_processUF", 10*1024, NULL, 3, NULL);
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
    if (versionFwOld_t.old_version_esp != FIRM_VER)
    {
		char data_send[100] = "{\"Begin\":0,\"End\":1,\"Status\":\"Success\"}";
	    MQTT_PublishStateUpdateFirmware(data_send);

		confirmEndOta_t.state = true;
		strcpy(confirmEndOta_t.dataSend, data_send);
		Flash_saveStateEndOta();

        versionFwOld_t.old_version_esp = FIRM_VER;
        Flash_saveOldVersionFirmware();

		checkStateOtaEsp = false;
    	Flash_saveStateOtaEsp();
    }
	else
	{
		reportOtaFailure();
	}
}

bool checkLinkFileOta(char* link, char* mcu_name)
{
	char *findStrMcu = NULL, *findInfoVersion = NULL;
	char *infoMcu = NULL, *infoModel = NULL, *infoVersionCommon = NULL, *infoVersionEsp = NULL, *infoVersionRx = NULL;

	findStrMcu = strstr(link, mcu_name);
	if (findStrMcu == NULL) 
	{
		log_error("Link file %s invalid", mcu_name);
		return false;
	}
	else 
	{
		log_info("Name file: %s", findStrMcu);
		
		infoMcu = strtok(findStrMcu, "-");
		log_info("MCU name: %s", infoMcu);

		infoModel = strtok(NULL, "-");
		if (infoModel == NULL) {
			log_error("Link file %s invalid", mcu_name);
			return false;
		}
		else {
			if (strcmp(infoModel, MODEL_NAME) == 0) {
				log_info("Model: %s", infoModel);

				infoVersionCommon = strtok(NULL, "-");
				if ((infoVersionCommon == NULL) || (strlen(infoVersionCommon) < MIN_LEN_COMMON) || (strlen(infoVersionCommon) > MAX_LEN_COMMON)) {
					log_error("Link file %s invalid", mcu_name);
					return false;
				}
				infoVersionEsp = strtok(NULL, "-");
				if ((infoVersionEsp == NULL) || (strlen(infoVersionEsp) < MIN_LEN_ESP) || (strlen(infoVersionEsp) > MAX_LEN_ESP)) {
					log_error("Link file %s invalid", mcu_name);
					return false;
				}
				infoVersionRx = strtok(NULL, "-");
				if ((infoVersionRx == NULL) || (strlen(infoVersionRx) < MIN_LEN_RX) || (strlen(infoVersionRx) > MAX_LEN_RX)) {
					log_error("Link file %s invalid", mcu_name);
					return false;
				}
				else {
					log_info("Common verion name: %s", infoVersionCommon);
					log_info("ESP verion name: %s", infoVersionEsp);
					log_info("RX verion name: %s", infoVersionRx);

					findInfoVersion = strtok(infoVersionCommon, "_");
					if (infoVersionCommon == NULL) {
						log_error("Link file %s invalid", mcu_name);
						return false;
					}
					else {
						if (strcmp(findInfoVersion, "CVER") == 0) {
							log_info("Type verion: %s", findInfoVersion);
							
							findInfoVersion = strtok(NULL, "_");
							if (findInfoVersion != NULL) {
								int checkVerCommon_Temp = atoi(findInfoVersion);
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

bool checkConditionOta()
{
	char linkFileEsp_t[250], linkFileRx1_t[250], linkFileRx2_t[250];
	bool checkLinkFileEsp = false, checklinkFileRx1 = false, checklinkFileRx2 = false;

	if ((linkFileEsp == NULL) || (linkFileRx1 == NULL) || (linkFileRx2 == NULL) || (valueMd5Esp == NULL) || (valueMd5Rx1 == NULL) || (valueMd5Rx2 == NULL)) 
	{
		versionFwOld_t.caseUpdateFw = -1;
	}
	else if ((strcmp(linkFileEsp, "none") == 0) || (strcmp(valueMd5Esp, "none") == 0))
	{
		versionFwOld_t.caseUpdateFw = -1; // nếu gửi không có link esp thì không hợp lệ
	}
	else 
	{
		// if ((strcmp(linkFileRx1, "none") == 0) && (strcmp(linkFileRx2, "none") == 0)) versionFwOld_t.caseUpdateFw = 1; // update mình esp
		// else if ((strcmp(linkFileRx1, "none") != 0) && (strcmp(linkFileRx2, "none") == 0)) versionFwOld_t.caseUpdateFw = 2; // update esp và rx1
		// else if ((strcmp(linkFileRx1, "none") == 0) && (strcmp(linkFileRx2, "none") != 0)) versionFwOld_t.caseUpdateFw = 3; // update esp và rx2
		// else if ((strcmp(linkFileRx1, "none") != 0) && (strcmp(linkFileRx2, "none") != 0)) versionFwOld_t.caseUpdateFw = 4; // update cả esp,rx1,rx2
		// else versionFwOld_t.caseUpdateFw = -1;

		if ((strcmp(linkFileRx1, "none") != 0) || (strcmp(linkFileRx2, "none") != 0) || (strcmp(valueMd5Rx1, "none") != 0) || (strcmp(valueMd5Rx2, "none") != 0)) versionFwOld_t.caseUpdateFw = -1;
		else versionFwOld_t.caseUpdateFw = 1;
	}

	if (versionFwOld_t.caseUpdateFw == -1) 
	{
		log_error("Link file invalid");
		return false;
	}
	else if (versionFwOld_t.caseUpdateFw == 1) 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkLinkFileOta(linkFileEsp_t, "ESP-");
		return checkLinkFileEsp;
	}
	else if (versionFwOld_t.caseUpdateFw == 2) 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkLinkFileOta(linkFileEsp_t, "ESP-");

		strcpy(linkFileRx1_t, linkFileRx1);
		checklinkFileRx1 = checkLinkFileOta(linkFileRx1_t, "RX-");

		if (checkLinkFileEsp && checklinkFileRx1) return true;
		else return false;
	}
	else if (versionFwOld_t.caseUpdateFw == 3) 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkLinkFileOta(linkFileEsp_t, "ESP-");

		strcpy(linkFileRx2_t, linkFileRx2);
		checklinkFileRx2 = checkLinkFileOta(linkFileRx2_t, "RX-");

		if (checkLinkFileEsp && checklinkFileRx2) return true;
		else return false;
	}
	else if (versionFwOld_t.caseUpdateFw == 4) 
	{
		if ((strcmp(linkFileRx1, linkFileRx2) != 0) || (strcmp(valueMd5Rx1, valueMd5Rx2) != 0)) return false;

		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkLinkFileOta(linkFileEsp_t, "ESP-");

		strcpy(linkFileRx1_t, linkFileRx1);
		checklinkFileRx1 = checkLinkFileOta(linkFileRx1_t, "RX-");

		if (checkLinkFileEsp && checklinkFileRx1) return true;
		else return false;
	}
	return false;
}

void reportOtaCheckLinkInvalid()
{
	char data_send[100] = "{\"Begin\":0,\"End\":1,\"Status\":\"Check_Link_Invalid\"}";
	MQTT_PublishStateUpdateFirmware(data_send);

	free(linkFileEsp);
	free(valueMd5Esp);
	free(linkFileRx1);
	free(valueMd5Rx1);
	free(linkFileRx2);
	free(valueMd5Rx2);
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
	Restart_Device(true);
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
		if (cJSON_HasObjectItem(msgObject, "linkOTAesp") && cJSON_HasObjectItem(msgObject, "linkOTAmcu") && cJSON_HasObjectItem(msgObject, "linkOTAmcu2") && 	\
			cJSON_HasObjectItem(msgObject, "md5Esp") && cJSON_HasObjectItem(msgObject, "md5Mcu") && cJSON_HasObjectItem(msgObject, "md5Mcu2"))
		{
			linkFileEsp = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAesp")->valuestring) + 1);
            strcpy(linkFileEsp, cJSON_GetObjectItem(msgObject, "linkOTAesp")->valuestring);
			log_warning("linkOTAesp: %s", linkFileEsp);

			valueMd5Esp = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "md5Esp")->valuestring) + 1);
            strcpy(valueMd5Esp, cJSON_GetObjectItem(msgObject, "md5Esp")->valuestring);
			printf(" --> valueMd5Esp: %s\n", valueMd5Esp);

			linkFileRx1 = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAmcu")->valuestring) + 1);
            strcpy(linkFileRx1, cJSON_GetObjectItem(msgObject, "linkOTAmcu")->valuestring);
			log_warning("linkOTAmcu: %s", linkFileRx1);

			valueMd5Rx1 = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "md5Mcu")->valuestring) + 1);
            strcpy(valueMd5Rx1, cJSON_GetObjectItem(msgObject, "md5Mcu")->valuestring);
			printf(" --> valueMd5Rx1: %s\n", valueMd5Rx1);

			linkFileRx2 = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAmcu2")->valuestring) + 1);
            strcpy(linkFileRx2, cJSON_GetObjectItem(msgObject, "linkOTAmcu2")->valuestring);
			log_warning("linkOTAmcu2: %s", linkFileRx2);

			valueMd5Rx2 = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "md5Mcu2")->valuestring) + 1);
            strcpy(valueMd5Rx2, cJSON_GetObjectItem(msgObject, "md5Mcu2")->valuestring);
			printf(" --> valueMd5Rx2: %s\n", valueMd5Rx2);
        }
		else 
		{
			reportOtaCheckLinkInvalid();
			goto deleteMsgObject;
		}

		if (checkConditionOta() == true) Proto_progressUpdateFirmware();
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