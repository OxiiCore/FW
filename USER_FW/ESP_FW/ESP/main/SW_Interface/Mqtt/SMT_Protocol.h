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
	uint16_t old_version_ra;
	uint16_t old_version_msp;
	int8_t caseUpdateFw;
} versionFwOld;

typedef struct 
{
	bool state = false;
	char dataSend[100];
} confirmEndOta;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define PROPERTY_CODE_CHECK_ALIVE		"Check_Alive"

#define PROPERTY_CODE_W_SWITCH			"W_SWITCH"
#define PROPERTY_CODE_LOCK_TOUCH		"lock_touch"
#define PROPERTY_CODE_LOCK_STATUS		"lock_status"
#define PROPERTY_CODE_STATE_MODE 		"STATE_MODE"
#define PROPERTY_CODE_BUTTON_TOUCH 		"BT_TOUCH"

#define PROPERTY_CODE_ENERGY 			"f_pwrSwitch"
#define PROPERTY_CODE_ENERGY_DAILY 		"f_pwrDaily"
#define PROPERTY_CODE_SETTING_DAILY 	"set_daily"
#define PROPERTY_CODE_ENERGY_CONFIRM 	"f_pwrCfSwitch"
#define PROPERTY_CODE_GET_ENERGY 		"GET_ENERGY"
#define PROPERTY_CODE_PWR_CONFIG 		"pwrConfig"
#define PROPERTY_SET_PWR_THRESHOLD 		"SET_THRESHOLD"
#define PROPERTY_INFO_PWR_THRESHOLD 	"INFO_THRESHOLD"
#define PROPERTY_STATE_PWR_THRESHOLD 	"STATE_THRESHOLD"

#define PROPERTY_CODE_CALL_SWITCH  		"locateSwitch"
#define PROPERTY_CODE_ACTIVE_DEVICE  	"activeUse"
#define PROPERTY_CODE_UPDATE_FIRMWARE  	"processUpdateFirmware"
#define PROPERTY_CODE_UPDATE_MODEL  	"model"
#define PROPERTY_CODE_USER_DATA  		"userData"
#define PROPERTY_CODE_ACTIVITY_LOG  	"activityLog"
#define PROPERTY_CODE_DEVICE_RESET 		"DeviceRest"

#define PROPERTY_CODE_WIFI_REPEATER  	"wifi_repeater"
#define PROPERTY_CODE_CHANGE_WIFI  		"wifi_update"
#define PROPERTY_CODE_INFO_WIFI  		"wifi_info"
#define PROPERTY_CODE_UPDATE_BLUFI  	"blufi"
#define PROPERTY_CODE_SMART_REPEATER 	"smartRepeater"
#define PROPERTY_CODE_WIFI_RSSI			"rssi"

#define PROPERTY_CODE_CONTROL			"control"
#define PROPERTY_CODE_CONFIG			"config"

#define PROPERTY_CODE_SAVE_IR_AC  		"saveAcIR"
#define PROPERTY_CODE_SAVE_IR_NONAC  	"saveNonAcIR"
#define PROPERTY_CODE_IR_LOCAL_SETTING  "irLocalSetting"
#define PRO_CODE_F_IR_SEND				"IRsend"
#define PRO_CODE_F_IR_HVAC				"IRhvac"

#define PROPERTY_SENSOR_SCANNER 		"sensorScanner"
#define PROPERTY_SENSOR_SETTING 		"sensorOptions"
#define PROPERTY_SENSOR_DATA 			"sensorData"

#define PROPERTY_RC_TEST        		"RC_TEST"
#define PROPERTY_RC_LEARN       		"RC_LEARN"       
#define PROPERTY_RC_LEARN_RETURN 		"RC_LEARN_RETURN"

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

#define SW_JOB_VALUE_REQUEST 			2
#define SW_JOB_VALUE_OK 				1
#define SW_JOB_VALUE_FAIL 				0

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
void PROTO_replyIrSend(char* data);
void PROTO_replyIrHvac(char* data);
void PROTO_replyIrErrorCode(int error, char* propertyCode);
void PROTO_processCertificate(char* topic, char* data);
void PROTO_processCmd(char *data);
void PROTO_processControlTopic(char *data);
void PROTO_processConfigTopic(char *data);
void PROTO_processLockStatusTopic(char *data);
void PROTO_getCronJob(uint8_t valueSend);
void PROTO_getJobCounDown(uint8_t valueSend);
void PROTO_executePendingLockCommand(void);
bool PROTO_getPendingPasswordInfo(char* password, uint32_t* valid_from, uint32_t* valid_to, char* lock_name, uint32_t* key_id);
bool PROTO_getPendingDeletePasswordInfo(uint32_t* key_id, uint8_t* key_type, char* lock_name);
void PROTO_clearPendingLockCommand(void);
bool PROTO_getPendingLockMac(uint8_t* mac);  // Get MAC from pending lock command
void PROTO_saveLockMacForDisconnect(uint8_t* mac);  // Save MAC for publishing when disconnect

void checkUpdateVerFwEsp();
void checkEndOtaFromServer();
void reportOtaFailure();
bool Flash_saveOldVersionFirmware();
bool Flash_saveStateOtaEsp();
bool Flash_saveStateEndOta();

}

#endif /*__SMT_PROTOCOL_H*/