/**
 ******************************************************************************
 * @file    FlashHandler.h
 * @author  Makipos Co.,LTD.
 * @date    Nov 29, 2019
 ******************************************************************************/


#ifndef __FLASH_HANDLER_H
#define __FLASH_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
extern "C" {
/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
void FlashHandler_init();
void FlashHandler_resetUserSetting();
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
void FlashHandle_initInfoPwd();
bool FlashHandler_getRegisterStt();
bool FlashHandler_saveRegisterStt();
bool FlashHandler_getMcuOtaStt();
bool FlashHandler_saveMcuOtaStt();
bool FlashHandler_saveMcuPassword();
bool FlashHandler_getMcuPassword();
bool FlashHandler_getPowerInStore();
bool FlashHandler_savePowerInStore();
bool FlashHandler_getCertKeyMqttInStore();
bool FlashHandler_saveCertKeyMqttInStore();
bool FlashHandler_saveEnvironmentMqttInStore();
bool FlashHandler_getEnvironmentMqttInStore();
bool FlashHandler_getMyJobsInStore();
bool FlashHandler_saveMyJobsInStore();
uint32_t FlashHandler_getSizeMyJobs();

bool FlashHandler_saveIconEnableInStore();
bool FlashHandler_getIconEnableInStore();
bool FlashHandler_getIrSettingInStore();
bool FlashHandler_saveIrSettingInStore();

bool FlashHandler_getVoiceSettingInStore();
bool FlashHandler_saveVoiceSettingInStore();
bool FlashHandler_getPowerMutiplier();
bool FlashHandler_savePowerMutiplier();
}
#endif /* __FLASH_HANDLER_H */
