/**
 ******************************************************************************
 * @file    AutoRule.c
 * @author  Makipos Co.,LTD.
 * @date    June 19, 2019
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "FlashHandle.h"
#include "cJSON.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "freertos/queue.h"
#include "HTG_Utility.h"
#include "BLD_mcu.h"
#include "MqttHandler.h"
#include "myCronJob.h"
#include "OutputControl.h"
#include "irDecode.h"
#include "voiceAuto.h"
#include "timeCheck.h"
#include "remoteControl.h"
#include "MKP_W_Protocol.h"
/*******************************************************************************
 * Definitions
 ******************************************************************************/
#ifndef DISABLE_LOG_I
#define FLASH_HANDLER_LOG_INFO_ON
#endif

#ifdef FLASH_HANDLER_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI("FLASH_HANDLER", format, ##__VA_ARGS__)
#define log_err(format, ...) ESP_LOGE("FLASH_HANDLER", format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_err(format, ...)
#endif

#define NAMESPACE_GENARAL "DEVICE_GENARAL"
#define KEY_DEVICE_INFO_ID_PWS "InfoIdPassword"
#define KEY_COM_MODE        "ComMode"
#define KEY_REGISTER_STATUS "RegisterStt"
#define KEY_FIRM_MCU_STATUS "newFirmMcu"
#define KEY_PW_MCU "pwMcu"
#define KEY_CERTKEY_MQTT       "mqttCertkey"
#define KEY_ENVIR_MQTT       "mqttEnvir"
#define KEY_SCHEDULE "schedule"
#define KEY_ICON_ENABLE "iconEnable"
#define KEY_IR_ID_SETTING "irIdSetting"
#define KEY_VOICE_SETTING "voiceSetting"
#define KEY_POWER_MULTIPLIER "powerMulti"


typedef struct DataInfoIdStr
{
    char productId[PRODUCT_ID_LEN];
    char password[PASSWORD_LEN];
    // bool isCreated;
}DataIdInfo_t;

/*******************************************************************************
 * External Variables
 ******************************************************************************/
extern char g_password[PASSWORD_LEN];
extern char g_product_Id[PRODUCT_ID_LEN]; 
extern dataIrNonAcLocalCommon dataIrNonAcLocalCommon_Store[MAX_IR_NON_AC_COMMON];
extern dataIrNonAcLocalPrivate dataIrNonAcLocalPrivate_Store[MAX_IR_NON_AC_PRIVATE];
extern dataIrAcLocal dataIrAcLocal_Store[MAX_IR_AC];
extern VersionFwOld VersionFwOld_t;
extern ConfirmEndOta ConfirmEndOta_t;
extern bool checkStateOtaEsp;
/*******************************************************************************
 * Variables
 ******************************************************************************/
bool checkStateNvsFlash = false;

/*******************************************************************************
 * Local Function Prototypes
 ******************************************************************************/


/*******************************************************************************
 * Local Function
 ******************************************************************************/



/*******************************************************************************
 * Public Function
 ******************************************************************************/
void FlashHandler_init()
{
    nvs_flash_init();
    nvs_flash_init_partition(PARTITION_IRDATA);
    FlashHandler_checkStateNvsDefault();
    FlashHandler_getDataIrLocal();
    FlashHandler_getOldVersionFirmware();
}

void FlashHandler_checkStateNvsDefault()
{
    esp_err_t err, err_t;
    bool getPower, getDevInfo;
    FlashHandler_getData(NAMESPACE_NVS_DEFAULT, KEY_NVS_DEFAULT, &checkStateNvsFlash);
    printf("nvs default: %s\n", (checkStateNvsFlash == true ? "true" : "false"));
    if (!checkStateNvsFlash) 
    {
        getPower = FlashHandler_getPowerMutiplier();
        getDevInfo = FlashHandler_getDeviceInfoInStore();
        vTaskDelay(100/ portTICK_RATE_MS);
        err = nvs_flash_erase();
        err_t = nvs_flash_erase_partition(PARTITION_IRDATA);
        if((err == ESP_OK) && (err_t == ESP_OK))
        {
            printf("erase partition nvs OK\n");
            vTaskDelay(100/ portTICK_RATE_MS);
            nvs_flash_init();
            nvs_flash_init_partition(PARTITION_IRDATA);
            if(getPower) FlashHandler_savePowerMutiplier();
            if(getDevInfo) FlashHandler_saveDeviceInfoInStore();
        }
        else printf("erase partition nvs Fail\n");
    }
}

void FlashHandler_getDataIrLocal()
{
    uint16_t countCmdIrNonAc = 0;
    printf("size of data IR Non AC local common: %d\n", sizeof(dataIrNonAcLocalCommon_Store));
    if (FlashHandler_getDataFromPartition(PARTITION_IRDATA, NAME_IR_NON_AC_COMMON, KEY_IR_DATA, &dataIrNonAcLocalCommon_Store)) 
    {
        log_info("Get IR Non AC local common success");
        for (int i = 0; i < MAX_IR_NON_AC_COMMON; i++){
            printf("protocol: %s,bits: %d,repeat: %d,mapID: %d\n", dataIrNonAcLocalCommon_Store[i].Protocol_Local, 
                                                                    dataIrNonAcLocalCommon_Store[i].Bit_Local, 
                                                                    dataIrNonAcLocalCommon_Store[i].Repeat_Local, 
                                                                    dataIrNonAcLocalCommon_Store[i].MapID_Local);
        }
    }
    else ESP_LOGW("FLASH_HANDLER", "IR Non AC local common: no data");

    printf("size of data IR Non AC local private: %d\n", sizeof(dataIrNonAcLocalPrivate_Store));
    if (FlashHandler_getDataFromPartition(PARTITION_IRDATA, NAME_IR_NON_AC_PRIVATE, KEY_IR_DATA, &dataIrNonAcLocalPrivate_Store)) 
    {
        log_info("Get IR Non AC local private success");
        for (int j = 0; j < MAX_IR_NON_AC_PRIVATE; j++){
            if (dataIrNonAcLocalPrivate_Store[j].Data_Local != 0) {
                countCmdIrNonAc++;
                // printf("data[%d]: 0x%llx,key: %s\n", j, dataIrNonAcLocalPrivate_Store[j].Data_Local, dataIrNonAcLocalPrivate_Store[j].Key_dataLocal);
            }
        }
        printf("count cmd IR Non AC: %d\n", countCmdIrNonAc);
    }
    else ESP_LOGW("FLASH_HANDLER", "IR Non AC local private: no data");

    printf("size of data IR AC local: %d\n", sizeof(dataIrAcLocal_Store));
    if (FlashHandler_getDataFromPartition(PARTITION_IRDATA, NAME_IR_AC_DATA, KEY_IR_DATA, &dataIrAcLocal_Store)) 
    {
        log_info("Get IR AC local success");
        for (int k = 0; k < MAX_IR_AC; k++){
            printf("vendor: %s,mapID: %d\n", dataIrAcLocal_Store[k].nameIrAcLocal, dataIrAcLocal_Store[k].mapIdIrAcLocal);
        }
    }
    else ESP_LOGW("FLASH_HANDLER", "IR AC local: no data");
}

void FlashHandler_getOldVersionFirmware()
{
    if (FlashHandler_getData(NAME_VERSION_FW_OLD, KEY_VERSION_FW_OLD, &VersionFwOld_t)){
        log_info("Get Old version firmware success");
        printf("Old Version ESP: %d\n", VersionFwOld_t.VersionEspOld);
        printf("Old Version MCU: %d\n", VersionFwOld_t.VersionMcuOld);
    }
    else {
        ESP_LOGW("FLASH_HANDLER", "Get Old version firmware: no data");
    }
    if (FlashHandler_getData(NAME_VERSION_FW_ESP, KEY_VERSION_FW_OLD, &checkStateOtaEsp)){
        log_info("Get state version firmware esp success");
        printf("State OTA ESP: %d\n", checkStateOtaEsp);
    }
    else {
        ESP_LOGW("FLASH_HANDLER", "Get state version firmware esp: no data");
    }
    if (FlashHandler_getData(NAME_CONFIRM_END_OTA, KEY_VERSION_FW_OLD, &ConfirmEndOta_t)){
        log_info("Get state end ota success");
        printf("State End OTA: %d\n", ConfirmEndOta_t.state);
    }
    else {
        ESP_LOGW("FLASH_HANDLER", "Get state end ota: no data");
    }
}

void FlashHandler_saveStateNvsFlashDefault()
{
    if (FlashHandler_setData(NAMESPACE_NVS_DEFAULT, KEY_NVS_DEFAULT, &checkStateNvsFlash, sizeof(checkStateNvsFlash))){
        log_info("Set state nvs flash default success");
    }
    else {
        log_err("Set state nvs flash default fail");
    }
}

bool FlashHandler_getData(char* nameSpace,char* key,void* dataStore)
{
    log_info("Getting data store in flash");
    nvs_handle my_handle;
    esp_err_t err;

    // Open
    err = nvs_open(nameSpace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK)
    {
        log_err("open nvs error");
        return false;
    }

    // Read the size of memory space required for blob
    size_t required_size = 0; // value will default to 0, if not set yet in NVS
    err = nvs_get_blob(my_handle, key, NULL, &required_size);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND)
    {
        log_err("nvs_get_blob error");
        return false;
    }

    // Read previously saved blob if available
    if (required_size > 0)
    {
        log_info("Found data store in flash");
        err = nvs_get_blob(my_handle, key, dataStore, &required_size);
        if (err != ESP_OK)
        {
            log_err("nvs_get_blob error");
            return false;
        }
    }

    // Commit
    err = nvs_commit(my_handle);
    if (err != ESP_OK)
    {
        log_err("nvs_commit error");
        return false;
    }
    // Close
    nvs_close(my_handle);
    log_info("Get data store in flash done");
    if (required_size >0)
    {
        return true;
    }
    
    return false;
}

bool FlashHandler_getDataFromPartition(char* partition, char* nameSpace,char* key,void* dataStore)
{
    log_info("Getting data store in flash (partition: %s)", partition);
    nvs_handle my_handle;
    esp_err_t err;

    // Open
    err = nvs_open_from_partition(partition, nameSpace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK)
    {
        log_err("open partition: %s error", partition);
        return false;
    }

    // Read the size of memory space required for blob
    size_t required_size = 0; // value will default to 0, if not set yet in NVS
    err = nvs_get_blob(my_handle, key, NULL, &required_size);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND)
    {
        log_err("nvs_get_blob error");
        return false;
    }

    // Read previously saved blob if available
    if (required_size > 0)
    {
        log_info("Found data store in flash (partition: %s)", partition);
        err = nvs_get_blob(my_handle, key, dataStore, &required_size);
        if (err != ESP_OK)
        {
            log_err("nvs_get_blob error");
            return false;
        }
    }

    // Commit
    err = nvs_commit(my_handle);
    if (err != ESP_OK)
    {
        log_err("nvs_commit error");
        return false;
    }
    // Close
    nvs_close(my_handle);
    log_info("Get data store in partition: %s done", partition);
    if (required_size >0)
    {
        return true;
    }
    
    return false;
}

bool FlashHandler_getSizeDataFromKey(char* nameSpace,char* key, size_t* size)
{
    nvs_handle my_handle;
    esp_err_t err;

    // Open
    err = nvs_open(nameSpace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK)
    {
        log_err("open nvs error");
        return false;
    }

    // Read the size of memory space required for blob
    size_t required_size = 0; // value will default to 0, if not set yet in NVS
    err = nvs_get_blob(my_handle, key, NULL, &required_size);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND)
    {
        log_err("nvs_get_blob error");
        return false;
    }

    *size = required_size;

    // Commit
    err = nvs_commit(my_handle);
    if (err != ESP_OK)
    {
        log_err("nvs_commit error");
        return false;
    }
    // Close
    nvs_close(my_handle);

    return true;
}

bool FlashHandler_setData(char* nameSpace,char* key,void* dataStore,size_t dataSize)
{
    log_info("Saving data to flash");
    nvs_handle my_handle;
    esp_err_t err;

    // Open
    err = nvs_open(nameSpace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK)
    {
        log_err("open nvs error");
        return false;
    }

    // Read the size of memory space required for blob
    size_t required_size = 0; // value will default to 0, if not set yet in NVS
    // Write value including previously saved blob if available
    required_size = dataSize;
    log_info("store data size: %d", required_size);
    err = nvs_set_blob(my_handle, key, dataStore, required_size);

    if (err != ESP_OK)
    {
        log_err("nvs_set_blob error %d", err);
        return false;
    }

    // Commit
    err = nvs_commit(my_handle);
    if (err != ESP_OK)
    {
        log_err("nvs_commit error");
        return false;
    }
    // Close
    nvs_close(my_handle);
    log_info("Data is saved\n");
    return true;
}

bool FlashHandler_setDataToPartition(char* partition, char* nameSpace,char* key,void* dataStore,size_t dataSize)
{
    log_info("Saving data to flash (partition: %s)", partition);
    nvs_handle my_handle;
    esp_err_t err;

    // Open
    err = nvs_open_from_partition(partition, nameSpace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK)
    {
        log_err("open partition: %s error", partition);
        return false;
    }

    // Read the size of memory space required for blob
    size_t required_size = 0; // value will default to 0, if not set yet in NVS
    // Write value including previously saved blob if available
    required_size = dataSize;
    log_info("store data size: %d", required_size);
    err = nvs_set_blob(my_handle, key, dataStore, required_size);

    if (err != ESP_OK)
    {
        log_err("nvs_set_blob error %d", err);
        return false;
    }

    // Commit
    err = nvs_commit(my_handle);
    if (err != ESP_OK)
    {
        log_err("nvs_commit error");
        return false;
    }
    // Close
    nvs_close(my_handle);
    log_info("Data is saved partition: %s\n", partition);
    return true;
}

bool FlashHandler_getDeviceInfoInStore()
{
    DataIdInfo_t deviceInfo;
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_DEVICE_INFO_ID_PWS,&deviceInfo))
    {
        log_info("got data in store id:%s, pw: %s",deviceInfo.productId,deviceInfo.password);
        strcpy(g_password,deviceInfo.password);
        strcpy(g_product_Id,deviceInfo.productId);
        return true;
    }
    else
    {
        return false;
    }
    
}
bool FlashHandler_saveDeviceInfoInStore()
{
    DataIdInfo_t deviceInfo;
    strcpy(deviceInfo.productId,g_product_Id);
    strcpy(deviceInfo.password,g_password);
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_DEVICE_INFO_ID_PWS,&deviceInfo,sizeof(deviceInfo)))
    {
        log_info("save data in store done id:%s, pw: %s",deviceInfo.productId,deviceInfo.password);
        return true;
    }
    else
    {
        log_err("save device info false");
        return false;
    }
}

bool FlashHandler_getComMode()
{
    ComMode_t comMode;
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_COM_MODE,&comMode))
    {
        log_info("got com mode in store: %d",comMode);
        g_comMode = comMode;
        return true;
    }
    else
    {
        log_info("commode have not set yet");
        return false;
    }
    
}
bool FlashHandler_saveComMode()
{
    ComMode_t comMode = g_comMode;
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_COM_MODE,&g_comMode,sizeof(g_comMode)))
    {
        log_info("save com mode [%d] in store done",comMode);
        return true;
    }
    else
    {
        log_err("save com mode false");
        return false;
    }
    
}
extern uint8_t g_registerStatus;
bool FlashHandler_getRegisterStt()
{
    uint8_t regStt = NOT_REGISTER;
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_REGISTER_STATUS,&regStt))
    {
        log_info("got register status in store: %d",regStt);
        g_registerStatus = regStt;
        return true;
    }
    else
    {
        log_info("register status have not set yet");
        return false;
    }
    
}
bool FlashHandler_saveRegisterStt()
{
    uint8_t regStt = g_registerStatus;
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_REGISTER_STATUS,&regStt,sizeof(regStt)))
    {
        log_info("save register status [%d] in store done",regStt);
        return true;
    }
    else
    {
        log_err("save register status false");
        return false;
    }  
}


extern uint8_t g_newFirmMcuOta;
bool FlashHandler_getMcuOtaStt()
{
    uint8_t mcuFirmStt = NO_HAD_FIRM_MCU;
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_FIRM_MCU_STATUS,&mcuFirmStt))
    {
        log_info("got mcu firm ota status in store: %d",mcuFirmStt);
        g_newFirmMcuOta = mcuFirmStt;
        return true;
    }
    else
    {
        log_info("mcu firm ota status have not set yet");
        return false;
    }
    
}
bool FlashHandler_saveMcuOtaStt()
{
    uint8_t mcuFirmStt = g_newFirmMcuOta;
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_FIRM_MCU_STATUS,&mcuFirmStt,sizeof(mcuFirmStt)))
    {
        log_info("save mcu firm ota status [%d] in store done",mcuFirmStt);
        return true;
    }
    else
    {
        log_err("save mcu firm ota status false");
        return false;
    }  
}

extern uint32_t _power_multiplier;
bool FlashHandler_getPowerMutiplier()
{
    uint32_t multi = 0;
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_POWER_MULTIPLIER,&multi))
    {
        log_info("got power mutiplier in store: %u",multi);
        _power_multiplier = multi;
        return true;
    }
    else
    {
        log_info("got power mutiplier have not set yet");
        return false;
    }
    
}
bool FlashHandler_savePowerMutiplier()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_POWER_MULTIPLIER,&_power_multiplier,sizeof(_power_multiplier)))
    {
        log_info("save  power mutiplier [%u] in store done",_power_multiplier);
        return true;
    }
    else
    {
        log_err("save  power mutiplier false");
        return false;
    }  
}


extern uint8_t mcuPassWord[32];
bool FlashHandler_getMcuPassword()
{
    uint8_t mcuPw[32];
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_PW_MCU,(void*)mcuPw))
    {
        log_info("got mcu password in store ok");
        memcpy(mcuPassWord, mcuPw, 32);
        return true;
    }
    else
    {
        log_info("mcu password have not set yet");
        return false;
    }
    
}
bool FlashHandler_saveMcuPassword()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_PW_MCU,mcuPassWord,sizeof(mcuPassWord)))
    {
        log_info("save mcu password status in store done");
        return true;
    }
    else
    {
        log_err("save mcu password status false");
        return false;
    }  
}




void FlashHandle_initInfoPwd()
{
    if (!FlashHandler_getDeviceInfoInStore())
    {
        FlashHandler_saveDeviceInfoInStore();      //luu pwd random, id default la MAC nen phai goi sau ham get MAC, khi scan ma vach thi change id
    }
    if(!FlashHandler_getRegisterStt())
    {
        FlashHandler_saveRegisterStt();  //defaule NOT_REGISTER
    }
    if(!FlashHandler_getMcuOtaStt())
    {
        FlashHandler_saveMcuOtaStt();  //defaule NOT_REGISTER
    }
    if (!FlashHandler_getComMode())
	{
		FlashHandler_saveComMode();
	}
    if(!FlashHandler_getIconEnableInStore())
    {
        FlashHandler_saveIconEnableInStore();
    }
    if(!FlashHandler_getPowerMutiplier())
    {
        FlashHandler_savePowerMutiplier();
    }
    bldMcu_initPw();
    Flash_loadDataActiveDevice();
}



extern mqtt_certKey_t certKeyMqtt;
bool FlashHandler_getCertKeyMqttInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_CERTKEY_MQTT,&certKeyMqtt))
    {
        // printf("got cert :%s, ",(char*)(certKeyMqtt.cert));
        // printf("got key :%s, ",(char*)(certKeyMqtt.key));
        return true;
    }
    else
    {
        printf("get cert key fail\n");
        return false;
    }
    
}
bool FlashHandler_saveCertKeyMqttInStore()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_CERTKEY_MQTT,&certKeyMqtt,sizeof(certKeyMqtt)))
    {
        log_info("save cert key mqtt ok");
        return true;
    }
    else
    {
        log_err("save cert key false");
        return false;
    }
    
}

extern mqtt_environment_t envir;
bool FlashHandler_getEnvironmentMqttInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_ENVIR_MQTT,&envir))
    {
        printf("got environment :%s, ",(char*)(envir.environment));
        return true;
    }
    else
    {
        printf("get environment fail\n");
        return false;
    }
    
}
bool FlashHandler_saveEnvironmentMqttInStore()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_ENVIR_MQTT,&envir,sizeof(mqtt_environment_t)))
    {
        log_info("save environment mqtt ok");
        return true;
    }
    else
    {
        log_err("save environment false");
        return false;
    }
    
}

extern icon_enale_t iconEnable;
bool FlashHandler_getIconEnableInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_ICON_ENABLE,&iconEnable))
    {
        printf("got icon enable OK: e: %d, r:[%d,%d]\n", iconEnable.enable,iconEnable.range[0], iconEnable.range[1]);
        return true;
    }
    else
    {
        printf("get icon enable fail\n");
        return false;
    }
    
}
bool FlashHandler_saveIconEnableInStore()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_ICON_ENABLE,&iconEnable,sizeof(icon_enale_t)))
    {
        log_info("save icon enable ok: e: %d, r:[%d,%d]\n", iconEnable.enable,iconEnable.range[0], iconEnable.range[1]);
        return true;
    }
    else
    {
        log_err("save icon enable false");
        return false;
    }
}
extern irDecodeData_t irDecodeData[IR_DECODE_ID_MAX];
bool FlashHandler_getIrSettingInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_IR_ID_SETTING,irDecodeData))
    {
        printf("got ir setting OK\n");
        return true;
    }
    else
    {
        printf("get ir setting fail\n");
        return false;
    }
    
}
bool FlashHandler_saveIrSettingInStore()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_IR_ID_SETTING,irDecodeData,sizeof(irDecodeData)))
    {
        log_info("save ir setting ok");
        return true;
    }
    else
    {
        log_err("save ir setting false");
        return false;
    }
}
extern voiceAutoRule_t voiceRule;
bool FlashHandler_getVoiceSettingInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_VOICE_SETTING,&voiceRule))
    {
        printf("got voice setting OK\n");
        return true;
    }
    else
    {
        printf("get voice setting fail\n");
        return false;
    }
    
}
bool FlashHandler_saveVoiceSettingInStore()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_VOICE_SETTING,&voiceRule,sizeof(voiceAutoRule_t)))
    {
        log_info("save voice setting ok");
        return true;
    }
    else
    {
        log_err("save voice setting false");
        return false;
    }
}
extern my_jobs_t myJobs;
bool FlashHandler_getMyJobsInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_SCHEDULE,&myJobs))
    {
        printf("got MyJobs OK\n");
        return true;
    }
    else
    {
        printf("get MyJobs fail\n");
        return false;
    }
    
}
bool FlashHandler_saveMyJobsInStore()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_SCHEDULE,&myJobs,sizeof(my_jobs_t)))
    {
        log_info("save MyJobs ok");
        return true;
    }
    else
    {
        log_err("save MyJobs false");
        return false;
    }
}

uint32_t FlashHandler_getSizeMyJobs()
{
    uint32_t size = 0;
    if(FlashHandler_getSizeDataFromKey(NAMESPACE_GENARAL,KEY_SCHEDULE,&size) == true)
    {
        printf("get size job ok: %d\n",size);
    }
    else
    {
        printf("get size job fail");
    }
    return size;
}
/***********************************************/
