/**
 ******************************************************************************
 * @file    SMT_Protocol.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "SMT_Protocol.h"
#include "OutputControl.h"
#include "DateTime.h"
#include "MqttHandler.h"
// #include "esp32/rom/rtc.h"  // ESP32 specific, not compatible with ESP32-C3
#include "OTA_http.h"
#include "HTG_Utility.h"
#include "MqttHandler.h"
#include "HttpHandler.h"
#include "FlashHandler.h"
#include "BLE_handler.h"
// IR and Voice features removed
// #include "UartVoice.h"
#include "UartTouch.h"
// #include "remoteControl.h"
#include "myCronJob.h"
// #include "voiceAuto.h"
// #include "irRemoteLib.h"
#include "wifi_repeater.h"
#include "gateway_config.h"
#include "timeCheck.h"
#include "WatchDog.h"
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "BLE_lock_client.h"

// Forward declaration for lock control function
extern "C" {
    void trigger_lock_control_from_wswitch(uint8_t state);
    void handle_f_cronjob_setting(cJSON *json_data);
}

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "SMT_Protocol"

#ifndef DISABLE_LOG_ALL
#define SMT_PROTOCOL_LOG_INFO_ON
#endif

#ifdef SMT_PROTOCOL_LOG_INFO_ON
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
extern bool isHardReset;
extern bool checkStateIrSendCmd;
extern bool g_mqttHaveNewCertificate;
extern char topic_filter[4][30];
extern char g_product_Id[PRODUCT_ID_LEN];
// Voice feature removed - ra_mcu_firm was in BLD_mcuVoice.cpp
// extern uint16_t ra_mcu_firm;
extern "C" { static uint16_t ra_mcu_firm = 0; } // Stub variable - Voice feature removed
extern uint16_t msp_mcu_firm;
extern info_repeater_t info_repeater;
extern ble_mesh_info_active info_active;
extern ble_mesh_info_provision info_provision;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool s_taskUpdateFirmware = false;
bool checkStateOtaEsp = false , checkStateOtaRa = false, checkStateOtaMsp = false;
char *linkFileEsp = NULL, *linkFileRa = NULL, *linkFileMsp = NULL;
char *valueMd5Esp = NULL, *valueMd5Ra = NULL, *valueMd5Msp = NULL;
uint16_t lenCert = 0;
uint16_t lenKey = 0;
versionFwOld versionFwOld_t = {0, 0, 0, -1};
confirmEndOta confirmEndOta_t;
mqtt_certKey_t *pMqttCertKey = NULL;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void PROTO_getCronJob(uint8_t valueSend)
{
	char data[10]= "";
	sprintf(data, "%d",valueSend);
	MQTT_publishData((char *)data, PRO_CODE_F_CRONJOB);
}

void PROTO_getJobCounDown(uint8_t valueSend)
{
	char data[10]= "";
	sprintf(data, "%d",valueSend);
	MQTT_publishData((char *)data, PRO_CODE_COUNTDOWN);
}

// IR feature removed
void PROTO_replyIrSend(char* data)
{
	// IR feature removed - function stub
	// MQTT_publishWithData(data, PRO_CODE_F_IR_SEND);
}

void PROTO_replyIrHvac(char* data)
{
	// IR feature removed - function stub
	// MQTT_publishWithData(data, PRO_CODE_F_IR_HVAC);
}

void PROTO_replyIrErrorCode(int error, char* propertyCode)
{
	// IR feature removed - function stub
	// char buf[30];
	// sprintf(buf, "%d",error);
	// MQTT_publishData(buf, propertyCode);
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
				if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_MAIN) == true)
				{
					char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
					MQTT_PublishStateUpdateFirmware(data_send);

					needCheckVersionEspOta = false;
					checkStateOtaEsp = true;
					Flash_saveStateOtaEsp();
					
					OTA_Http_Do_Ota(PHASE_OTA_MCU_MAIN);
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
		case 2:	// OTA ESP & RA
			{
				uint8_t step_ota = 1;
				switch (step_ota)
				{
					case 1: // OTA For RA
						log_warning(" --> OTA For RA");
						if (OTA_Md5_Checksum_File(linkFileRa, PHASE_OTA_MCU_VOICE) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Ra_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaRa = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_VOICE);

							while (checkStateOtaRa)
							{
								log_warning(" --> Updating Firmware Mcu RA...");
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/ portTICK_PERIOD_MS); // chờ 5s để quá trình OTA RA kết thúc hoàn toàn

							if (versionFwOld_t.old_version_ra != ra_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Ra_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_ra = ra_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 2;
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Ra_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_ra = ra_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Ra_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 2: // OTA For ESP
						log_warning(" --> OTA For ESP");
						if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_MAIN) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							needCheckVersionEspOta = false;
							checkStateOtaEsp = true;
							Flash_saveStateOtaEsp();
							
							OTA_Http_Do_Ota(PHASE_OTA_MCU_MAIN);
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
		case 3: // OTA ESP & MSP
			{
				uint8_t step_ota = 1;
				switch (step_ota)
				{
					case 1: // OTA For MSP
						log_warning(" --> OTA For MSP");
						if (OTA_Md5_Checksum_File(linkFileMsp, PHASE_OTA_MCU_TOUCH) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Msp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaMsp = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_TOUCH);

							while (checkStateOtaMsp)
							{
								log_warning(" --> Updating Firmware Mcu MSP...");
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/ portTICK_PERIOD_MS); // chờ 5s để quá trình OTA MSP kết thúc hoàn toàn

							if (versionFwOld_t.old_version_msp != msp_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Msp_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_msp = msp_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 2;
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Msp_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_msp = msp_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Msp_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 2: // OTA For ESP
						log_warning(" --> OTA For ESP");
						if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_MAIN) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							needCheckVersionEspOta = false;
							checkStateOtaEsp = true;
							Flash_saveStateOtaEsp();
							
							OTA_Http_Do_Ota(PHASE_OTA_MCU_MAIN);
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
		case 4:	// OTA ESP & RA & MSP
			{
				uint8_t step_ota = 1;
				switch (step_ota)
				{
					case 1: // OTA For MSP
						log_warning(" --> OTA For MSP");
						if (OTA_Md5_Checksum_File(linkFileMsp, PHASE_OTA_MCU_TOUCH) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Msp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaMsp = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_TOUCH);

							while (checkStateOtaMsp)
							{
								log_warning(" --> Updating Firmware Mcu MSP...");
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/ portTICK_PERIOD_MS); // chờ 5s để quá trình OTA MSP kết thúc hoàn toàn

							if (versionFwOld_t.old_version_msp != msp_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Msp_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_msp = msp_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 2;
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Msp_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_msp = msp_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Msp_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 2: // OTA For RA
						log_warning(" --> OTA For RA");
						if (OTA_Md5_Checksum_File(linkFileRa, PHASE_OTA_MCU_VOICE) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Ra_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaRa = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_VOICE);

							while (checkStateOtaRa)
							{
								log_warning(" --> Updating Firmware Mcu RA...");
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/ portTICK_PERIOD_MS); // chờ 5s để quá trình OTA RA kết thúc hoàn toàn

							if (versionFwOld_t.old_version_ra != ra_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Ra_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_ra = ra_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 3;
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Ra_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_ra = ra_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Ra_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 3: // OTA For ESP
						log_warning(" --> OTA For ESP");
						if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_MAIN) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							needCheckVersionEspOta = false;
							checkStateOtaEsp = true;
							Flash_saveStateOtaEsp();
							
							OTA_Http_Do_Ota(PHASE_OTA_MCU_MAIN);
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

void PROTO_progressUpdateFirmware()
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
	versionFwOld_t.old_version_ra = ra_mcu_firm;
	versionFwOld_t.old_version_msp = msp_mcu_firm;
	Flash_saveOldVersionFirmware();

	if (info_active.checkBleMesh) BLE_Mesh_releaseBleMesh();
	else BLE_releaseBle();

	xTaskCreatePinnedToCore(task_processUF, "task_processUF", 7*1024, (void *)CPU_CORE_0, 3, NULL, CPU_CORE_0);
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
    xTaskCreatePinnedToCore(task_checkStateServer, "task_checkStateServer", 2*1024, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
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
	char *infoMcu = NULL, *infoModel = NULL, *infoVersionCommon = NULL, *infoVersionEsp = NULL, *infoVersionRa = NULL, *infoVersionMSP = NULL;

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
				infoVersionRa = strtok(NULL, "-");
				if ((infoVersionRa == NULL) || (strlen(infoVersionRa) < MIN_LEN_RA) || (strlen(infoVersionRa) > MAX_LEN_RA)) {
					log_error("Link file %s invalid", mcu_name);
					return false;
				}
				infoVersionMSP = strtok(NULL, "-");
				if ((infoVersionMSP == NULL) || (strlen(infoVersionMSP) < MIN_LEN_MSP) || (strlen(infoVersionMSP) > MAX_LEN_MSP)) {
					log_error("Link file %s invalid", mcu_name);
					return false;
				}
				else {
					log_info("Common verion name: %s", infoVersionCommon);
					log_info("ESP verion name: %s", infoVersionEsp);
					log_info("RA verion name: %s", infoVersionRa);
					log_info("MSP verion name: %s", infoVersionMSP);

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
	char linkFileEsp_t[250], linkFileRa_t[250], linkFileMsp_t[250];
	bool checkLinkFileEsp = false, checkLinkFileRa = false, checkLinkFileMsp = false;

	if ((linkFileEsp == NULL) || (linkFileRa == NULL) || (linkFileMsp == NULL) || (valueMd5Esp == NULL) || (valueMd5Ra == NULL) || (valueMd5Msp == NULL)) 
	{
		versionFwOld_t.caseUpdateFw = -1;
	}
	else if (strcmp(linkFileEsp, "none") == 0) 
	{
		versionFwOld_t.caseUpdateFw = -1; // nếu gửi không có link esp thì không hợp lệ
	}
	else 
	{
		if ((strcmp(linkFileRa, "none") == 0) && (strcmp(linkFileMsp, "none") == 0)) versionFwOld_t.caseUpdateFw = 1; // update mình esp
		else if ((strcmp(linkFileRa, "none") != 0) && (strcmp(linkFileMsp, "none") == 0)) versionFwOld_t.caseUpdateFw = 2; // update esp và ra
		else if ((strcmp(linkFileRa, "none") == 0) && (strcmp(linkFileMsp, "none") != 0)) versionFwOld_t.caseUpdateFw = 3; // update esp và msp
		else if ((strcmp(linkFileRa, "none") != 0) && (strcmp(linkFileMsp, "none") != 0)) versionFwOld_t.caseUpdateFw = 4; // update cả esp,ra,msp
		else versionFwOld_t.caseUpdateFw = -1;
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

		strcpy(linkFileRa_t, linkFileRa);
		checkLinkFileRa = checkLinkFileOta(linkFileRa_t, "RA-");

		if (checkLinkFileEsp && checkLinkFileRa) return true;
		else return false;
	}
	else if (versionFwOld_t.caseUpdateFw == 3) 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkLinkFileOta(linkFileEsp_t, "ESP-");

		strcpy(linkFileMsp_t, linkFileMsp);
		checkLinkFileMsp = checkLinkFileOta(linkFileMsp_t, "MSP-");

		if (checkLinkFileEsp && checkLinkFileMsp) return true;
		else return false;
	}
	else if (versionFwOld_t.caseUpdateFw == 4) 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkLinkFileOta(linkFileEsp_t, "ESP-");

		strcpy(linkFileRa_t, linkFileRa);
		checkLinkFileRa = checkLinkFileOta(linkFileRa_t, "RA-");

		strcpy(linkFileMsp_t, linkFileMsp);
		checkLinkFileMsp = checkLinkFileOta(linkFileMsp_t, "MSP-");

		if (checkLinkFileEsp && checkLinkFileRa && checkLinkFileMsp) return true;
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
	free(linkFileRa);
	free(valueMd5Ra);
	free(linkFileMsp);
	free(valueMd5Msp);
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
	Restart_Switch(true);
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
		if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_ACTIVE_DEVICE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) end_active_device = true;
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_WIFI_REPEATER) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				Wifi_changeModeWifi(cJSON_GetObjectItem(msgObject,"d")->valueint);
			}
		}
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_SMART_REPEATER) == 0)
		// {
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		Wifi_changeStateSmartRepeater(cJSON_GetObjectItem(msgObject,"d")->valueint);
		// 	}
		// }
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_CHANGE_WIFI) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) GatewayConfig_configWifiInit();
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_USER_DATA) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* userData = cJSON_GetObjectItem(msgObject,"d");
				if (cJSON_HasObjectItem(userData,"userId") && cJSON_HasObjectItem(userData,"removeDevice"))
				{
					if (cJSON_GetObjectItem(userData,"removeDevice")->valueint)
					{
						GatewayConfig_removeUser(cJSON_GetObjectItem(userData,"userId")->valueint);
					}
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_W_SWITCH) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				uint8_t id = atoi(topic_filter[LOCAL_ID]);
				uint8_t state = (uint8_t)cJSON_GetObjectItem(msgObject,"d")->valueint;

				// Kiểm tra nếu có Mesh và biết Gateway thì gửi qua Mesh, không publish MQTT
				bool hasMeshGateway = (info_active.checkBleMesh && BLE_Mesh_checkNodeProvisioned() && (info_provision.adr_gateway != 0));

				if (id == TID_CP_BT_TURN_ON_OFF_ALL) 
				{
					if (hasMeshGateway)
					{
						log_info("Switch Control via Mesh: AllSwitchState=%d", state);
						// Gửi qua Mesh thay vì WiFi
						uint8_t data_mesh[3] = {TID_CP_BT_TURN_ON_OFF_ALL, state, 0};
						BLE_Mesh_nodeSendArrayToNode(data_mesh, sizeof(data_mesh), info_provision.adr_gateway, 0);
					}
					else
					{
						log_info("Switch Control via WiFi: AllSwitchState=%d (no Mesh)", state);
						uartTouch_sendAllSwitchState(state);
						MQTT_PublishAllSwitchState(state);
					}
				}
				else if (id == TID_CP_BT_SUM) 
				{
					if (hasMeshGateway)
					{
						log_info("Switch Control via Mesh: StateSum=%d", state);
						uint8_t data_mesh[3] = {TID_CP_BT_SUM, state, 0};
						BLE_Mesh_nodeSendArrayToNode(data_mesh, sizeof(data_mesh), info_provision.adr_gateway, 0);
					}
					else
					{
						log_info("Switch Control via WiFi: StateSum=%d (no Mesh)", state);
						uartTouch_sendStateSum(state); 
						MQTT_PublishSwitchState(TID_CP_BT_SUM, state);
					}
				}
				else 
				{
					// Tất cả các switch ID 1-4 đều điều khiển khóa khi state=1
					// Vừa điều khiển khóa, vừa gửi lệnh switch như bình thường
					if (id >= 1 && id <= 4 && state == 1) {
						// Điều khiển khóa
						log_info("W_SWITCH: Lock control from switch id=%d, state=%d", id, state);
						trigger_lock_control_from_wswitch(state);
					}
					
					// Vẫn gửi lệnh switch như bình thường (qua Mesh hoặc WiFi)
					if (hasMeshGateway)
					{
						log_info("Switch Control via Mesh: Switch id=%d, state=%d", id, state);
						// Tính TID dựa trên id (1->TID_CP_BT_ID1, 2->TID_CP_BT_ID2, ...)
						uint8_t tid_switch = TID_CP_BT_ID1 + (id - 1);
						uint8_t data_mesh[3] = {tid_switch, state, 0};
						BLE_Mesh_nodeSendArrayToNode(data_mesh, sizeof(data_mesh), info_provision.adr_gateway, 0);
					}
					else
					{
						log_info("Switch Control via WiFi: Switch id=%d, state=%d (no Mesh)", id, state);
						uartTouch_sendSwitchState(id, state, false);
						MQTT_PublishSwitchState(id, state);
					}
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_LOCK_TOUCH) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				uartTouch_sendLockTouch(cJSON_GetObjectItem(msgObject,"d")->valueint);
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_STATE_MODE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				uartTouch_sendStateMode(cJSON_GetObjectItem(msgObject,"d")->valueint);
			}
		}
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_RC_LEARN) == 0)
		// {
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		remoteControl_learnRequest(cJSON_GetObjectItem(msgObject,"d")->valueint);
		// 	}
		// }
		// IR feature removed
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_RC_TEST) == 0)
		// {
		// 	if (checIrSendCommand()) goto deleteMsgObject;
		// 	remoteControl_testRc(cJSON_GetObjectItem(msgObject,"d")->valuestring);
		// }
		else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_CRONJOB_SETTING) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* cronJobData = cJSON_GetObjectItem(msgObject,"d");
				
				// Kiểm tra xem có phải là lock control command không
				// Format mới: có "sch" array với các JSON string trong "j"
				// Format cũ: có trực tiếp CARD, PASS, UnLock
				if (cJSON_HasObjectItem(cronJobData, "sch") || 
				    cJSON_HasObjectItem(cronJobData, "CARD") || 
				    cJSON_HasObjectItem(cronJobData, "PASS") || 
				    cJSON_HasObjectItem(cronJobData, "UnLock") ||
				    cJSON_HasObjectItem(cronJobData, "UNLOCK")) {
					// Đây là lock control command từ f_cronjob_setting
					log_info("f_cronjob_setting: Lock control command received");
					handle_f_cronjob_setting(cronJobData);
				} else {
					// Đây là cronjob setting thông thường
					cJSON* cronJobList = cronJobData;
					if (myCronJob_getJobCallback(cronJobList) == true)
					{
						myCronJob_reportAllJob();
					}
					else PROTO_getCronJob(0);
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_F_CRONJOB_SETTING) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* bleMesh_cronJobList = cJSON_GetObjectItem(msgObject,"d");
				myCronJob_getJobCallbackBleMesh(bleMesh_cronJobList);
			}
		}
		// else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_COUNTDOWN_SETTING) == 0)
		// {
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		cJSON* jobCountDown = cJSON_GetObjectItem(msgObject,"d");
		// 		if (myCronJob_countDownCallback(jobCountDown) == true)
		// 		{
		// 			myCronJob_reportAllJobCountDown();
		// 		}
		// 		else PROTO_getJobCounDown(0);
		// 	}
		// }
		// Voice feature removed
		// else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_VOICE_SETTING) == 0)
		// {
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		cJSON* voiceSetting = cJSON_GetObjectItem(msgObject,"d");
		// 		if (voiceAuto_parseRule(voiceSetting) == true)
		// 		{
		// 			voiceAuto_reportVoiceAutoSetting();
		// 		}
		// 	}
		// }
		// IR feature removed
		// else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_IR_SEND) == 0)
		// {
		// 	if (checIrSendCommand()) goto deleteMsgObject;
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		cJSON* irSend = cJSON_GetObjectItem(msgObject,"d");
		// 		int error = irRemoteLib_controlIrSend(irSend); 
		// 		if (error == 0)
		// 		{
		// 			PROTO_replyIrSend(data);
		// 		}
		// 		else
		// 		{
		// 			checkStateIrSendCmd = false;
		// 			PROTO_replyIrErrorCode(error, PRO_CODE_F_IR_SEND);
		// 		}
		// 	}
		// }
		// else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_IR_HVAC) == 0)
		// {
		// 	if (checIrSendCommand()) goto deleteMsgObject;
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		cJSON* irHvac = cJSON_GetObjectItem(msgObject,"d");
		// 		int error = irRemoteLib_controlIrHvac(irHvac); 
		// 		if (error == 0)
		// 		{
		// 			PROTO_replyIrHvac(data);
		// 		}
		// 		else
		// 		{
		// 			checkStateIrSendCmd = false;
		// 			PROTO_replyIrErrorCode(error, PRO_CODE_F_IR_HVAC);
		// 		}
		// 	}
		// }
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_SAVE_IR_NONAC) == 0)
		// {
		// 	remoteControl_processIrNonAcSaveLocal(data);
		// }
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_SAVE_IR_AC) == 0)
		// {
		// 	remoteControl_processIrAcSaveLocal(data);
		// }
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_IR_LOCAL_SETTING) == 0)
		// {
		// 	remoteControl_processDeleteAllIrLocal(data);
		// }
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_UPDATE_FIRMWARE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) 
				{
					confirmEndOta_t.state = false;
					strcpy(confirmEndOta_t.dataSend,"");
					Flash_saveStateEndOta();
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_DEVICE_RESET) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				Restart_Switch(cJSON_GetObjectItem(msgObject,"d")->valueint);
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_CONTROL) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* bleMeshData = cJSON_GetObjectItem(msgObject,"d");
				if (cJSON_HasObjectItem(bleMeshData,"adr") && cJSON_HasObjectItem(bleMeshData,"tid") && cJSON_HasObjectItem(bleMeshData,"level"))
				{
					BLE_Mesh_processCommandFromServer(cJSON_GetObjectItem(bleMeshData,"tid")->valueint, cJSON_GetObjectItem(bleMeshData,"level")->valueint, cJSON_GetObjectItem(bleMeshData,"adr")->valueint);
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_INFO) == 0)
		{
			BLE_Mesh_processPropertyFromServer(data);
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_WIFI_WAKEUP) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* bleMeshData = cJSON_GetObjectItem(msgObject,"d");
				if (cJSON_HasObjectItem(bleMeshData,"adr") && cJSON_HasObjectItem(bleMeshData,"wifi_wakeUp"))
				{
					if (cJSON_GetObjectItem(bleMeshData,"wifi_wakeUp")->valueint) BLE_Mesh_serverControlWifiWakeUp(cJSON_GetObjectItem(bleMeshData,"adr")->valueint);
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_MODE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (BLE_Mesh_comMode(cJSON_GetObjectItem(msgObject,"d")->valueint)) ESP_resetChip();
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_SET_GATEWAY) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (BLE_Mesh_setNode(cJSON_GetObjectItem(msgObject,"d")->valueint)) ESP_resetChip();
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_GET_LIST_NODE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) BLE_Mesh_resetListNodeGateway();
			}
		}
		// else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_ACTIVE_VOICE) == 0)
		// {
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		if (voiceAuto_modeActiveVoice(cJSON_GetObjectItem(msgObject,"d")->valueint)) ESP_resetChip();
		// 	}
		// }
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
			log_info(" --> valueMd5Esp: %s", valueMd5Esp);

			linkFileRa = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAmcu")->valuestring) + 1);
            strcpy(linkFileRa, cJSON_GetObjectItem(msgObject, "linkOTAmcu")->valuestring);
			log_warning("linkOTAmcu: %s", linkFileRa);

			valueMd5Ra = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "md5Mcu")->valuestring) + 1);
            strcpy(valueMd5Ra, cJSON_GetObjectItem(msgObject, "md5Mcu")->valuestring);
			log_info(" --> valueMd5Ra: %s", valueMd5Ra);

			linkFileMsp = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAmcu2")->valuestring) + 1);
            strcpy(linkFileMsp, cJSON_GetObjectItem(msgObject, "linkOTAmcu2")->valuestring);
			log_warning("linkOTAmcu2: %s", linkFileMsp);

			valueMd5Msp = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "md5Mcu2")->valuestring) + 1);
            strcpy(valueMd5Msp, cJSON_GetObjectItem(msgObject, "md5Mcu2")->valuestring);
			log_info(" --> valueMd5Msp: %s", valueMd5Msp);
        }
		else 
		{
			reportOtaCheckLinkInvalid();
			goto deleteMsgObject;
		}

		if (checkConditionOta() == true) PROTO_progressUpdateFirmware();
		else reportOtaCheckLinkInvalid();
	}
	// event type: check connect (CC)
	else if ((strcmp(topic_filter[EVENT_TYPE], EVT_CHECK_CONNECT) == 0) && (strcmp(topic_filter[USER_NAME], USER_NAME_MQTT_SMARTHIZ) == 0))
	{
		// Node chỉ gửi alive qua WiFi khi không có Mesh hoặc chưa biết Gateway
		// Ưu tiên gửi qua Mesh khi đã provisioned và biết adr_gateway
		if (!info_active.checkBleMesh || !BLE_Mesh_checkNodeProvisioned() || (info_provision.adr_gateway == 0))
		{
			log_info("MQTT CheckAlive: Mesh inactive or no Gateway, sending via WiFi");
			MQTT_PublishCheckAlive();
		}
		else
		{
			log_info("MQTT CheckAlive: Mesh active with Gateway, skipping WiFi (use Mesh instead)");
		}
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
	log_info("%s %s %s", part1, part2, part3);
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	char *part4 = NULL;
	part4 = strtok(NULL, "/");if(part4 == NULL) return;
	log_info("%s %s %s %s", part1, part2, part3, part4);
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
			log_info("status get cert: %d", status);
			if(status == 1)
			{
				log_info("only get cert one time for code test");
				if (info_active.checkBleMesh) BLE_Mesh_releaseBleMesh();
				else BLE_releaseBle();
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
										log_info("link cert: %s",linkCert);
										if(Http_downloadFileCertificate(linkCert) == true)
										{
											log_info("%s",pMqttCertKey->cert);
											// log_info("Free heap: %d bytes\n", xPortGetFreeHeapSize());
											log_info("link key: %s", linkKey);

											if(Http_downloadFileKeyMqtt(linkKey) == true)
											{
												log_info("%s",pMqttCertKey->key);
												log_info("%d %d",lenCert, lenKey);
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
			log_info("status confirm: %d", status);
			if(status == 1)
			{
				if(cJSON_HasObjectItem(msgObject, "payload"))
				{
					cJSON *payload = cJSON_GetObjectItem(msgObject, "payload");
					if(cJSON_HasObjectItem(payload,"message"))
					{
						if(strcmp("OK",cJSON_GetObjectItem(payload, "message")->valuestring) == 0)
						{
							log_info("confirm ok");
							if(FlashHandler_saveCertKeyMqttInStore() == true)
							{
								FlashHandler_saveEnvironmentMqttInStore();
								g_mqttHaveNewCertificate = true;
								log_info("restart esp after 1s");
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
    if (FlashHandler_setData(NAME_VERSION_FW_OLD, KEY_VERSION_FW_OLD, &versionFwOld_t, sizeof(versionFwOld_t))){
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
    if (FlashHandler_setData(NAME_CONFIRM_END_OTA, KEY_VERSION_FW_OLD, &confirmEndOta_t, sizeof(confirmEndOta_t))){
        log_info("Set state end ota success");
		return true;
    }
    else {
        log_error("Set state end ota fail");
		return false;
    }
}

/***********************************************/