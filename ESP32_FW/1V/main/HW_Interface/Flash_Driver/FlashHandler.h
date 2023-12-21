/**
 ******************************************************************************
 * @file    FlashHandler.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __FLASH_HANDLER_H
#define __FLASH_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define NAMESPACE_GENARAL       "DEVICE_GENARAL"
#define KEY_DEVICE_INFO_ID_PWS  "InfoIdPassword"
#define KEY_COM_MODE            "ComMode"
#define KEY_REGISTER_STATUS     "RegisterStt"
#define KEY_FIRM_MCU_STATUS     "newFirmMcu"
#define KEY_PW_MCU              "pwMcu"
#define KEY_CERTKEY_MQTT        "mqttCertkey"
#define KEY_ENVIR_MQTT          "mqttEnvir"
#define KEY_SCHEDULE            "schedule"
#define KEY_CRONJOB             "cronjob"
#define KEY_ICON_ENABLE         "iconEnable"
#define KEY_IR_ID_SETTING       "irIdSetting"
#define KEY_VOICE_SETTING       "voiceSetting"
#define KEY_POWER_MULTIPLIER    "powerMulti"
#define KEY_POWER_THRESHOLD     "pwrThreshold"
#define KEY_STATE_THRESHOLD     "stateThreshold"
#define KEY_USER_ID             "userId"

#define NAMESPACE_DATA_POWER    "data_power"
#define KEY_DATA_POWER_MCU      "power_mcu"
#define KEY_INFO_POWER_DAILY 	"infoPwrDaily"
#define KEY_POWER_BY_HOUR 	    "pwrByHour"
#define KEY_POWER_BY_DAY 	    "pwrByDay"
#define KEY_POWER_DAILY_OLD 	"pwrDay_old"

/* Exported functions ------------------------------------------------------- */
void FlashHandler_init();
void FlashHandler_initInfoSwitch();
void FlashHandler_resetUserSetting();
void FlashHandler_eraseOldDataIrLocal();
void FlashHandler_getDataIrLocal();
void FlashHandler_getDataOtaInStore();
bool FlashHandler_getData(char* nameSpace,char* key,void* dataStore);
bool FlashHandler_getDataFromPartition(char* partition, char* nameSpace,char* key,void* dataStore);
bool FlashHandler_setData(char* nameSpace,char* key,void* dataStore,size_t dataSize);
bool FlashHandler_setDataToPartition(char* partition, char* nameSpace,char* key,void* dataStore,size_t dataSize);
bool FlashHandler_eraseData(char* nameSpace, const char *key);
bool FlashHandler_eraseDataForPartition(char* partition, char* nameSpace, const char *key);
bool FlashHandler_getDeviceInfoInStore();
bool FlashHandler_saveDeviceInfoInStore();
bool FlashHandler_getUserData();
bool FlashHandler_saveUserData();
bool FlashHandler_getComMode();
bool FlashHandler_saveComMode();
bool FlashHandler_getRegisterStt();
bool FlashHandler_saveRegisterStt();
bool FlashHandler_getMcuOtaStt();
bool FlashHandler_saveMcuOtaStt();
bool FlashHandler_getPowerMutiplier();
bool FlashHandler_savePowerMutiplier();
bool FlashHandler_getPowerThreshold();
bool FlashHandler_savePowerThreshold();
bool FlashHandler_getStateThreshold();
bool FlashHandler_saveStateThreshold();
bool FlashHandler_getPowerInStore();
bool FlashHandler_savePowerInStore();
bool FlashHandler_getInfoPowerDaily();
bool FlashHandler_saveInfoPowerDaily();
bool FlashHandler_getPowerByHour();
bool FlashHandler_savePowerByHour();
bool FlashHandler_getPowerByDay();
bool FlashHandler_savePowerByDay();
bool FlashHandler_getMcuPassword();
bool FlashHandler_saveMcuPassword();
bool FlashHandler_getMcuPassword();
bool FlashHandler_saveMcuPassword();
bool FlashHandler_getCertKeyMqttInStore();
bool FlashHandler_saveCertKeyMqttInStore();
bool FlashHandler_getEnvironmentMqttInStore();
bool FlashHandler_saveEnvironmentMqttInStore();
bool FlashHandler_getIconEnableInStore();
bool FlashHandler_saveIconEnableInStore();
bool FlashHandler_getIrSettingInStore();
bool FlashHandler_saveIrSettingInStore();
bool FlashHandler_getVoiceSettingInStore();
bool FlashHandler_saveVoiceSettingInStore();
bool FlashHandler_getMyJobsInStore();
bool FlashHandler_saveMyJobsInStore();
uint32_t FlashHandler_getSizeMyJobs();

}

#endif /* __FLASH_HANDLER_H */
