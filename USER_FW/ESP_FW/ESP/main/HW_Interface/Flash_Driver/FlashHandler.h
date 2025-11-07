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
#define KEY_PW_MCU              "pwMcu"
#define KEY_CERTKEY_MQTT        "mqttCertkey"
#define KEY_ENVIR_MQTT          "mqttEnvir"
#define KEY_CRONJOB             "cronjob"
#define KEY_COUNTDOWN           "countDown"
#define KEY_VOICE_SETTING       "voiceSetting"
#define KEY_ACTIVE_VOICE        "act_voice"
#define KEY_USER_ID             "userId"
#define KEY_STATE_SWITCH        "stateSwitch"
#define KEY_LOCK_TOUCH          "lockTouch"
#define KEY_MODE_START          "stateMode"
#define KEY_SWITCH_STATE        "switchState"

/* Exported functions ------------------------------------------------------- */
void Flash_Initialize();
void FlashHandler_initInfoSwitch();
void FlashHandler_resetUserSetting();
void FlashHandler_getDataIrLocal();
void FlashHandler_getDataOtaInStore();
bool FlashHandler_getData(char* nameSpace,char* key,void* dataStore);
bool FlashHandler_setData(char* nameSpace,char* key,void* dataStore,size_t dataSize);
bool FlashHandler_eraseData(char* nameSpace, const char *key);
bool FlashHandler_eraseAllData(char* nameSpace);
bool FlashHandler_getDeviceInfoInStore();
bool FlashHandler_saveDeviceInfoInStore();
bool FlashHandler_getUserData();
bool FlashHandler_saveUserData();
bool FlashHandler_getMcuPassword();
bool FlashHandler_saveMcuPassword();
bool FlashHandler_getCertKeyMqttInStore();
bool FlashHandler_saveCertKeyMqttInStore();
bool FlashHandler_getEnvironmentMqttInStore();
bool FlashHandler_saveEnvironmentMqttInStore();
bool FlashHandler_getVoiceSettingInStore();
bool FlashHandler_saveVoiceSettingInStore();
bool FlashHandler_getActiveVoice();
bool FlashHandler_saveActiveVoice();
bool FlashHandler_getMyJobsInStore();
bool FlashHandler_saveMyJobsInStore();
bool FlashHandler_getJobCountDownInStore();
bool FlashHandler_saveJobCountDownInStore();
bool FlashHandler_getStateSwitchInStore();
bool FlashHandler_saveStateSwitchInStore();
bool FlashHandler_getLockTouchInStore();
bool FlashHandler_saveLockTouchInStore();
bool FlashHandler_saveStateModeInStore();
bool FlashHandler_getStateModeInStore();
}

#endif /*__FLASH_HANDLER_H*/
