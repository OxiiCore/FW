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
#define NAMESPACE_NVS_DEFAULT "infonvs"
#define KEY_NVS_DEFAULT "default"
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
void FlashHandler_init();
void FlashHandler_checkStateNvsDefault();
void FlashHandler_getDataIrLocal();
void FlashHandler_getOldVersionFirmware();
void FlashHandler_saveStateNvsFlashDefault();
bool FlashHandler_getData(char* nameSpace,char* key,void* dataStore);
bool FlashHandler_getDataFromPartition(char* partition, char* nameSpace,char* key,void* dataStore);
bool FlashHandler_setData(char* nameSpace,char* key,void* dataStore,size_t dataSize);
bool FlashHandler_setDataToPartition(char* partition, char* nameSpace,char* key,void* dataStore,size_t dataSize);
bool FlashHandler_getDeviceInfoInStore();
bool FlashHandler_saveDeviceInfoInStore();
bool FlashHandler_getComMode();
bool FlashHandler_saveComMode();
void FlashHandle_initInfoPwd();
bool FlashHandler_getRegisterStt();
bool FlashHandler_saveRegisterStt();
bool FlashHandler_getMcuOtaStt();
bool FlashHandler_saveMcuOtaStt();
bool FlashHandler_saveMcuPassword();
bool FlashHandler_getMcuPassword();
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
