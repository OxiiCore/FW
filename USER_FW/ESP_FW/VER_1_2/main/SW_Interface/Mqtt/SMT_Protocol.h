/**
 ******************************************************************************
 * @file    SMT_Protocol.h
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/

#ifndef __SMT_PROTOCOL_H
#define __SMT_PROTOCOL_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "cJSON.h"

/* Exported types ------------------------------------------------------------*/
typedef struct
{
	uint16_t VersionEspOld;
} VersionFwOld;

typedef struct 
{
	bool state;
	char dataSend[100];
} ConfirmEndOta;

enum
{
	INDEX_UP,
	INDEX_PRO_CODE,
	INDEX_LEN_DATA
};

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define PROPERTY_CODE_ACTIVE_DEVICE  	"activeUse"
#define PROPERTY_CODE_UPDATE_FIRMWARE  	"processUpdateFirmware"
#define PROPERTY_CODE_UPDATE_MODEL  	"model"
#define PROPERTY_CODE_USER_DATA  		"userData"
#define PROPERTY_CODE_ACTIVITY_LOG  	"activityLog"
#define PROPERTY_CODE_DEVICE_RESET 		"DeviceRest"

#define PROPERTY_CODE_CHANGE_WIFI  		"wifi_update"
#define PROPERTY_CODE_INFO_WIFI  		"wifi_info"

#define PRO_CODE_F_CRONJOB				"f_cronjob"
#define PRO_CODE_F_JOBCURRENT			"f_cronjob_current"
#define PRO_CODE_F_CRONJOB_SETTING		"f_cronjob_setting"

#define NAME_VERSION_FW_OLD 			"ver_fw_old"
#define NAME_VERSION_FW_ESP 			"ver_fw_esp"
#define NAME_CONFIRM_END_OTA 			"cf_end_ota"
#define KEY_VERSION_FW_OLD 				"update_fw"

#define MAX_LEN_COMMON 					12
#define MIN_LEN_COMMON 					9
#define MAX_LEN_ESP 					10
#define MIN_LEN_ESP 					8
#define MAX_LEN_RA 						7
#define MIN_LEN_RA 						4 
#define MAX_LEN_MSP 					11
#define MIN_LEN_MSP 					5

/* Exported functions ------------------------------------------------------- */
void PROTO_processCertificate(char* topic, char* data);
void PROTO_processCmd(char *data);
void PROTO_getCronJob(uint8_t valueSend);
void PROTO_getJobCounDown(uint8_t valueSend);

void checkUpdateVerFwEsp();
void checkEndOtaFromServer();
bool Flash_saveOldVersionFirmware();
bool Flash_saveStateOtaEsp();
bool Flash_saveStateEndOta();

#endif /*__SMT_PROTOCOL_H*/