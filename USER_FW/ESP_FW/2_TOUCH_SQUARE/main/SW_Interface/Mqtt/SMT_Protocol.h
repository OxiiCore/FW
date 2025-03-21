/**
 ******************************************************************************
 * @file    SMT_Protocol.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __SMT_PROTOCOL_H
#define __SMT_PROTOCOL_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "cJSON.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
typedef struct
{
	uint16_t old_version_esp;
} versionFwOld;

typedef struct 
{
	bool state = false;
	char dataSend[100];
} confirmEndOta;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define PROPERTY_CODE_CHECK_ALIVE		"Check_Alive"

#define PROPERTY_CODE_W_SOCKET			"W_SOCKET"
#define PROPERTY_CODE_W_SWITCH			"W_SWITCH"
#define PROPERTY_CODE_LOCK_TOUCH		"lock_touch"
#define PROPERTY_CODE_STATE_MODE 		"STATE_MODE"
#define PROPERTY_CODE_BUTTON_TOUCH 		"BT_TOUCH"

#define PROPERTY_CODE_ACTIVE_DEVICE  	"activeUse"
#define PROPERTY_CODE_UPDATE_FIRMWARE  	"processUpdateFirmware"
#define PROPERTY_CODE_UPDATE_MODEL  	"model"
#define PROPERTY_CODE_USER_DATA  		"userData"
#define PROPERTY_CODE_ACTIVITY_LOG  	"activityLog"
#define PROPERTY_CODE_DEVICE_RESET 		"DeviceRest"

#define PROPERTY_CODE_WIFI_REPEATER  	"wifi_repeater"
#define PROPERTY_CODE_CHANGE_WIFI  		"wifi_update"
#define PROPERTY_CODE_INFO_WIFI  		"wifi_info"
#define PROPERTY_CODE_SMART_REPEATER 	"smartRepeater"
#define PROPERTY_CODE_WIFI_RSSI			"rssi"

#define PRO_CODE_F_IR_SEND				"IRsend"
#define PRO_CODE_F_IR_HVAC				"IRhvac"

#define PRO_CODE_F_VERSION				"f_version"
#define PRO_CODE_F_CRONJOB				"f_cronjob"
#define PRO_CODE_F_JOBCURRENT			"f_cronjob_current"
#define PRO_CODE_F_CRONJOB_SETTING		"f_cronjob_setting"
#define PRO_CODE_COUNTDOWN				"job_countDown"
#define PRO_CODE_COUNTDOWN_CURRENT		"job_countDown_current"
#define PRO_CODE_COUNTDOWN_SETTING		"job_countDown_setting"
#define PRO_CODE_F_VOICE_SETTING 		"f_voice_setting"

#define PRO_CODE_ACTIVE_VOICE 			"ActiveVoice"
#define PRO_CODE_LED_SWITCH 			"led_switch"

#define NAME_VERSION_FW_OLD 			"ver_fw_old"
#define NAME_VERSION_FW_ESP 			"ver_fw_esp"
#define NAME_CONFIRM_END_OTA 			"cf_end_ota"
#define KEY_VERSION_FW_OLD 				"update_fw"

#define MAX_LEN_COMMON 					12
#define MIN_LEN_COMMON 					9
#define MAX_LEN_ESP 					10
#define MIN_LEN_ESP 					8

/* Exported functions ------------------------------------------------------- */
void PROTO_processCertificate(char* topic, char* data);
void PROTO_processCmd(char *data);

void checkUpdateVerFwEsp();
void checkEndOtaFromServer();
void reportOtaFailure();
bool Flash_saveOldVersionFirmware();
bool Flash_saveStateOtaEsp();
bool Flash_saveStateEndOta();

}

#endif /*__SMT_PROTOCOL_H*/