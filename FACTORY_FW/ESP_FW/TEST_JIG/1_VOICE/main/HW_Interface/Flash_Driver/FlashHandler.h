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
#define KEY_POWER_MULTIPLIER    "powerMulti"
#define KEY_USER_ID             "userId"

/* Exported functions ------------------------------------------------------- */
bool FlashHandler_eraseNvs();
void Flash_Initialize();
void FlashHandler_initInfoSwitch();
bool FlashHandler_getData(char* nameSpace,char* key,void* dataStore);
bool FlashHandler_setData(char* nameSpace,char* key,void* dataStore,size_t dataSize);
bool FlashHandler_eraseData(char* nameSpace, const char *key);
bool FlashHandler_eraseAllData(char* nameSpace);
bool FlashHandler_getDeviceInfoInStore();
bool FlashHandler_saveDeviceInfoInStore();
bool FlashHandler_getPowerMutiplier();
bool FlashHandler_savePowerMutiplier();
bool FlashHandler_getCertKeyMqttInStore();
bool FlashHandler_saveCertKeyMqttInStore();
bool FlashHandler_getEnvironmentMqttInStore();
bool FlashHandler_saveEnvironmentMqttInStore();

}

#endif /*__FLASH_HANDLER_H*/
