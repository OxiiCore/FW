/**
 ******************************************************************************
 * @file    ProtocolHandler.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __PROTOCOL_HANDLER_H
#define __PROTOCOL_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
typedef struct
{
	uint16_t old_version_esp;
	uint16_t old_version_rx1;
	uint16_t old_version_rx2;
	int8_t caseUpdateFw;
} versionFwOld;

typedef struct 
{
	bool state;
	char dataSend[100];
} confirmEndOta;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define PROPERTY_CODE_CHECK_ALIVE		"Check_Alive"

#define PROPERTY_CODE_COOKER_LEVEL   	"cooker_level"
#define PROPERTY_CODE_COOKER_POWER   	"cooker_power"
#define PROPERTY_CODE_COOKER_TEMP    	"cooker_temp"
#define PROPERTY_CODE_LOCK_TOUCH 		"lock_touch"

#define PROPERTY_CODE_ACTIVE_DEVICE  	"activeUse"
#define PROPERTY_CODE_UPDATE_FIRMWARE  	"processUpdateFirmware"
#define PROPERTY_CODE_UPDATE_MODEL  	"model"
#define PROPERTY_CODE_USER_DATA  		"userData"
#define PROPERTY_CODE_DEVICE_RESET 		"DeviceRest"

#define PROPERTY_CODE_CHANGE_WIFI  		"wifi_update"
#define PROPERTY_CODE_INFO_WIFI  		"wifi_info"

#define PRO_CODE_F_CRONJOB				"f_cronjob"
#define PRO_CODE_F_JOBCURRENT			"f_cronjob_current"
#define PRO_CODE_F_CRONJOB_SETTING		"f_cronjob_setting"

#define PRO_CODE_COUNTDOWN				"job_countDown"
#define PRO_CODE_COUNTDOWN_CURRENT		"job_countDown_current"
#define PRO_CODE_COUNTDOWN_SETTING		"job_countDown_setting"

#define PRO_CODE_COOK_MODE				"cook_mode"
#define PRO_CODE_COOK_MODE_CURRENT		"cook_mode_current"
#define PRO_CODE_COOK_MODE_SETTING		"cook_mode_setting"

#define PROPERTY_CODE_ERROR_COOKER 		"error_cooker"

#define NAME_UPDATE_FIRMWARE 			"up_fw_info"
#define KEY_VERSION_FW_OLD				"ver_fw_old"
#define KEY_STATE_OTA_ESP 				"stt_ota_esp"
#define KEY_CF_END_OTA 					"cf_end_ota"

#define MAX_LEN_COMMON 					12
#define MIN_LEN_COMMON 					9
#define MAX_LEN_ESP 					10
#define MIN_LEN_ESP 					8
#define MAX_LEN_RX 						8
#define MIN_LEN_RX 						5

/* Exported functions ------------------------------------------------------- */
void sendStatusCronjob(uint8_t valueSend);
void sendStatusCronjobCountDown(uint8_t valueSend);
void sendStatusCronjobCookerMode(uint8_t valueSend);

void checkEndOtaFromServer();
void checkUpdateVerFwEsp();
void reportOtaCheckLinkInvalid();
void reportOtaFailure();

void Oxii_processCmd(char *data);
void Oxii_processCertificate(char* topic, char* data);

bool Flash_saveOldVersionFirmware();
bool Flash_saveStateOtaEsp();
bool Flash_saveStateEndOta();

#endif /*__PROTOCOL_HANDLER_H*/