/**
 ******************************************************************************
 * @file    FlashHandler.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "FlashHandler.h"
#include "cJSON.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "freertos/queue.h"
#include "HTG_Utility.h"
#include "BLD_mcuTouch.h"
#include "MqttHandler.h"
#include "myCronJob.h"
#include "OutputControl.h"
#include "irDecode.h"
#include "voiceAuto.h"
#include "timeCheck.h"
#include "remoteControl.h"
#include "SMT_Protocol.h"
#include "wifi_repeater.h"
#include "gateway_config.h"
#include "WatchDog.h"
#include "BLE_Mesh_flash.h"
#include "UartTouch.h"
#include "Touch.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "FLASH_HANDLER"

#ifndef DISABLE_LOG_ALL
#define FLASH_HANDLER_LOG_INFO_ON
#endif

#ifdef FLASH_HANDLER_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool checkStateOtaEsp;
extern bool isHardReset;
extern char g_password[PASSWORD_LEN];
extern char g_product_Id[PRODUCT_ID_LEN];
extern char enviroment_default[10];
extern uint8_t mcuPassWord[32];
extern uint32_t g_user_ID;
extern dataIrNonAcLocalCommon dataIrNonAcLocalCommon_Store[MAX_IR_NON_AC_COMMON];
extern dataIrNonAcLocalPrivate dataIrNonAcLocalPrivate_Store[MAX_IR_NON_AC_PRIVATE];
extern dataIrAcLocal dataIrAcLocal_Store[MAX_IR_AC];
extern versionFwOld versionFwOld_t;
extern confirmEndOta confirmEndOta_t;
extern mqtt_certKey_t certKeyMqtt;
extern mqtt_environment_t envir;
extern voiceAutoRule_t voiceRule;
extern schedule_t mySchedule;
extern schCountDown_t myJobCountDown;
extern activeVoice_t active_voice;

extern uint8_t g_stateMode;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef struct DataInfoIdStr
{
    char productId[PRODUCT_ID_LEN];
    char password[PASSWORD_LEN];
} DataIdInfo_t;

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void Flash_Initialize()
{
    nvs_flash_init();
    Flash_loadDataActiveDevice();
    Flash_loadInfoRepeater();
    Flash_loadSmartRepeater();
    Flash_loadConfigWifi();
    FlashHandler_initInfoSwitch();
    FlashHandler_getDataIrLocal();
    FlashHandler_getDataOtaInStore();
    BLE_Mesh_loadAllData();
}

void FlashHandler_initInfoSwitch()
{
    if (!FlashHandler_getDeviceInfoInStore())
    {
        FlashHandler_saveDeviceInfoInStore();      
    }
    if (!FlashHandler_getUserData())
    {
        FlashHandler_saveUserData(); 
    }
    if (!FlashHandler_getLockTouchInStore())
    {
        FlashHandler_saveLockTouchInStore();
    }
    if (!FlashHandler_getStateModeInStore())
    {
        FlashHandler_saveStateModeInStore();
    }
    FlashHandler_getStateSwitchInStore();
    Boodloader_pwMcuMspInit();
}

void FlashHandler_resetUserSetting()
{
    // reset state switch
    uartTouch_resetAllStateSwitch();
    // set wifi default
    Wifi_setStateDefault();
    // repeater data
    Flash_deleteAllConfigRepeater();
    // ir data
    FlashHandler_eraseData(NAME_IR_NON_AC_COMMON, KEY_IR_DATA);
    FlashHandler_eraseData(NAME_IR_NON_AC_PRIVATE, KEY_IR_DATA);
    FlashHandler_eraseData(NAME_IR_AC_DATA, KEY_IR_DATA);
    // gateway config data
    FlashHandler_eraseData(NAMESPACE_CONFIG_WIFI, KEY_CONFIG_WIFI);
    // genaral data
    FlashHandler_eraseData(NAMESPACE_GENARAL, KEY_CRONJOB);
    FlashHandler_eraseData(NAMESPACE_GENARAL, KEY_VOICE_SETTING);
    FlashHandler_eraseData(NAMESPACE_GENARAL, KEY_ACTIVE_VOICE);
    FlashHandler_eraseData(NAMESPACE_GENARAL, KEY_USER_ID);
    // reset ble mesh
    BLE_Mesh_deleteAllSetting();

    printf("\n\nReset User Setting Success\n\n");
    if (isHardReset) return;
    vTaskDelay(1000/ portTICK_RATE_MS);
    ESP_resetChip();
}

void FlashHandler_getDataIrLocal()
{
    uint16_t countCmdIrNonAc = 0;
    log_warning("size of data IR Non AC local common: %d", sizeof(dataIrNonAcLocalCommon_Store));
    if (FlashHandler_getData(NAME_IR_NON_AC_COMMON, KEY_IR_DATA, &dataIrNonAcLocalCommon_Store)) 
    {
        // log_info("Get IR Non AC local common success");
        for (int i = 0; i < MAX_IR_NON_AC_COMMON; i++){
            printf(" model: %s,protocol: %s,bits: %d,repeat: %d,mapID: %d\n", dataIrNonAcLocalCommon_Store[i].Model_Protocol,
                                                                            dataIrNonAcLocalCommon_Store[i].Protocol_Local, 
                                                                            dataIrNonAcLocalCommon_Store[i].Bit_Local, 
                                                                            dataIrNonAcLocalCommon_Store[i].Repeat_Local, 
                                                                            dataIrNonAcLocalCommon_Store[i].MapID_Local);
        }
    }
    else FlashHandler_setData(NAME_IR_NON_AC_COMMON, KEY_IR_DATA, &dataIrNonAcLocalCommon_Store, sizeof(dataIrNonAcLocalCommon_Store));

    log_warning("size of data IR Non AC local private: %d", sizeof(dataIrNonAcLocalPrivate_Store));
    if (FlashHandler_getData(NAME_IR_NON_AC_PRIVATE, KEY_IR_DATA, &dataIrNonAcLocalPrivate_Store)) 
    {
        // log_info("Get IR Non AC local private success");
        for (int j = 0; j < MAX_IR_NON_AC_PRIVATE; j++){
            if (dataIrNonAcLocalPrivate_Store[j].Data_Local != 0) {
                countCmdIrNonAc++;
                // printf("data[%d]: 0x%llx,key: %s\n", j, dataIrNonAcLocalPrivate_Store[j].Data_Local, dataIrNonAcLocalPrivate_Store[j].Key_dataLocal);
            }
        }
        printf(" count cmd IR Non AC: %d\n", countCmdIrNonAc);
    }
    else FlashHandler_setData(NAME_IR_NON_AC_PRIVATE, KEY_IR_DATA, &dataIrNonAcLocalPrivate_Store, sizeof(dataIrNonAcLocalPrivate_Store));

    log_warning("size of data IR AC local: %d", sizeof(dataIrAcLocal_Store));
    if (FlashHandler_getData(NAME_IR_AC_DATA, KEY_IR_DATA, &dataIrAcLocal_Store)) 
    {
        // log_info("Get IR AC local success");
        for (int k = 0; k < MAX_IR_AC; k++){
            printf(" model: %s,vendor: %s,mapID: %d\n", dataIrAcLocal_Store[k].Model_Vendor, dataIrAcLocal_Store[k].Vendor_Local, dataIrAcLocal_Store[k].MapID_Local);
        }
    }
    else FlashHandler_setData(NAME_IR_AC_DATA, KEY_IR_DATA, &dataIrAcLocal_Store, sizeof(dataIrAcLocal_Store));
}

void FlashHandler_getDataOtaInStore()
{
    if (FlashHandler_getData(NAME_VERSION_FW_OLD, KEY_VERSION_FW_OLD, &versionFwOld_t)){
        log_warning("Get Old version firmware success");
        printf(" Old Version ESP: %d, Old Version RA: %d, Old Version MSP: %d\n", versionFwOld_t.old_version_esp, versionFwOld_t.old_version_ra, versionFwOld_t.old_version_msp);
    }
    else {
        log_error("Get Old version firmware: no data");
    }
    if (FlashHandler_getData(NAME_VERSION_FW_ESP, KEY_VERSION_FW_OLD, &checkStateOtaEsp)){
        log_warning("Get state version firmware esp success");
        printf(" State OTA ESP: %d\n", checkStateOtaEsp);
    }
    else {
        log_error("Get state version firmware esp: no data");
    }
    if (FlashHandler_getData(NAME_CONFIRM_END_OTA, KEY_VERSION_FW_OLD, &confirmEndOta_t)){
        log_warning("Get state end ota success");
        printf(" State End OTA: %d\n Info: \"%s\"\n", confirmEndOta_t.state, confirmEndOta_t.dataSend);
    }
    else {
        log_error("Get state end ota: no data");
    }
}

bool FlashHandler_getData(char* nameSpace,char* key,void* dataStore)
{
    // log_info("Getting data store in flash");
    nvs_handle my_handle;
    esp_err_t err;

    // Open
    err = nvs_open(nameSpace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK)
    {
        log_error("open nvs error");
        return false;
    }

    // Read the size of memory space required for blob
    size_t required_size = 0; // value will default to 0, if not set yet in NVS
    err = nvs_get_blob(my_handle, key, NULL, &required_size);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND)
    {
        log_error("nvs_get_blob error");
        return false;
    }

    // Read previously saved blob if available
    if (required_size > 0)
    {
        // log_info("Found data store in flash");
        err = nvs_get_blob(my_handle, key, dataStore, &required_size);
        if (err != ESP_OK)
        {
            log_error("nvs_get_blob error");
            return false;
        }
    }

    // Commit
    err = nvs_commit(my_handle);
    if (err != ESP_OK)
    {
        log_error("nvs_commit error");
        return false;
    }
    // Close
    nvs_close(my_handle);
    // log_info("Get data store in flash done");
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
        log_error("open nvs error");
        return false;
    }

    // Read the size of memory space required for blob
    size_t required_size = 0; // value will default to 0, if not set yet in NVS
    err = nvs_get_blob(my_handle, key, NULL, &required_size);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND)
    {
        log_error("nvs_get_blob error");
        return false;
    }

    *size = required_size;

    // Commit
    err = nvs_commit(my_handle);
    if (err != ESP_OK)
    {
        log_error("nvs_commit error");
        return false;
    }
    // Close
    nvs_close(my_handle);

    return true;
}

bool FlashHandler_setData(char* nameSpace,char* key,void* dataStore,size_t dataSize)
{
    // log_info("Saving data to flash");
    nvs_handle my_handle;
    esp_err_t err;

    // Open
    err = nvs_open(nameSpace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK)
    {
        log_error("open nvs error");
        return false;
    }

    // Read the size of memory space required for blob
    size_t required_size = 0; // value will default to 0, if not set yet in NVS
    // Write value including previously saved blob if available
    required_size = dataSize;
    // log_info("store data size: %d", required_size);
    err = nvs_set_blob(my_handle, key, dataStore, required_size);

    if (err != ESP_OK)
    {
        log_error("nvs_set_blob error %d", err);
        return false;
    }

    // Commit
    err = nvs_commit(my_handle);
    if (err != ESP_OK)
    {
        log_error("nvs_commit error");
        return false;
    }
    // Close
    nvs_close(my_handle);
    // log_info("Data is saved\n");
    return true;
}

bool FlashHandler_eraseData(char* nameSpace, const char *key)
{
    nvs_handle_t my_handle;
    esp_err_t err = ESP_OK;

    err = nvs_open(nameSpace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK)
    {
        log_error("open nvs error");
        return false;
    }
    if (key) 
    {
        err = nvs_erase_key(my_handle, key);
        if (err == ESP_ERR_NVS_NOT_FOUND) 
        {
            log_info("Erase, namespace \"%s\", key \"%s\" not exists", nameSpace, key);
            return false;
        }
    }
    if (err != ESP_OK) 
    {
        log_error("Erase, nvs_erase_%s_%s failed, err %s", nameSpace, key, esp_err_to_name(err));
        return false;
    }

    err = nvs_commit(my_handle);
    if (err != ESP_OK) 
    {
        log_error("Erase, nvs_commit failed, err %s", esp_err_to_name(err));
        return false;
    }
    if (key) 
    {
        log_info("Erase done, namespace \"%s\", key \"%s\"", nameSpace, key);
    } 
    return true;
}

bool FlashHandler_eraseAllData(char* nameSpace)
{
    nvs_handle_t my_handle;
    esp_err_t err = ESP_OK;

    err = nvs_open(nameSpace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK)
    {
        log_error("open nvs error");
        return false;
    }

    err = nvs_erase_all(my_handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) 
    {
        log_info("Erase, namespace \"%s\" not exists", nameSpace);
        return false;
    }
    if (err != ESP_OK) 
    {
        log_error("Erase, nvs_erase_%s failed, err %s", nameSpace, esp_err_to_name(err));
        return false;
    }

    err = nvs_commit(my_handle);
    if (err != ESP_OK) 
    {
        log_error("Erase, nvs_commit failed, err %s", esp_err_to_name(err));
        return false;
    }

    log_info("Erase done, namespace \"%s\"", nameSpace);
    return true;
}

bool FlashHandler_getDeviceInfoInStore()
{
    DataIdInfo_t deviceInfo;
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_DEVICE_INFO_ID_PWS,&deviceInfo))
    {
        log_info("got data in store id: %s, pw: %s", deviceInfo.productId, deviceInfo.password);
        strcpy(g_password,deviceInfo.password);
        // strcpy(g_product_Id,deviceInfo.productId);
        return true;
    }
    else
    {
        log_error("get device info false");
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
        log_info("save data in store done id: %s, pw: %s", deviceInfo.productId, deviceInfo.password);
        return true;
    }
    else
    {
        log_error("save device info false");
        return false;
    }
}

bool FlashHandler_getUserData()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_USER_ID,&g_user_ID))
    {
        log_info("got user data in store done");
        return true;
    }
    else
    {
        log_error("got user data have not set yet");
        return false;
    }
}

bool FlashHandler_saveUserData()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_USER_ID,&g_user_ID,sizeof(g_user_ID)))
    {
        log_info("save user data in store done");
        return true;
    }
    else
    {
        log_error("save user data false");
        return false;
    }  
}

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
        log_error("mcu password have not set yet");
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
        log_error("save mcu password status false");
        return false;
    }  
}

bool FlashHandler_getCertKeyMqttInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_CERTKEY_MQTT,&certKeyMqtt))
    {
        // log_info("got cert:\n\r%s\n", certKeyMqtt.cert);
        // log_info("got key:\n\r%s\n", certKeyMqtt.key);
        // Thông báo lấy cert key mqtt thành công
        log_warning("got cert key mqtt thành công");
        return true;
    }
    else
    {
        log_error("get cert key fail\n");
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
        log_error("save cert key false");
        return false;
    }
}

bool FlashHandler_getEnvironmentMqttInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_ENVIR_MQTT,&envir))
    {
        strcpy(enviroment_default, envir.environment);
        log_warning("=============>got enviroment default: %s", enviroment_default);
        return true;
    }
    else
    {
        log_error("get environment fail\n");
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
        log_error("save environment false");
        return false;
    }
}

bool FlashHandler_getVoiceSettingInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_VOICE_SETTING,&voiceRule))
    {
        log_warning("got voice setting OK");
        return true;
    }
    else
    {
        log_error("get voice setting fail\n");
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
        log_error("save voice setting false");
        return false;
    }
}

bool FlashHandler_getActiveVoice()
{
    if (FlashHandler_getData(NAMESPACE_GENARAL, KEY_ACTIVE_VOICE, &active_voice)) {
        log_warning("Get mode active voice: %s, buffer_hard_reset: %d, buffer_config_wifi: %d", (active_voice.is_active == true) ? "Yes" : "No", 
                                                                                                    active_voice.bufHardReset, 
                                                                                                    active_voice.bufConfigWifi);
        return true;
    }
    else {
        log_error("Get mode active voice: no data\n");
        return false;
    }
}

bool FlashHandler_saveActiveVoice()
{
    if (FlashHandler_setData(NAMESPACE_GENARAL, KEY_ACTIVE_VOICE, &active_voice, sizeof(active_voice))) {
        log_info("Set active voice success\n");
        return true;
    }
    else {
        log_error("Set active voice fail\n");
        return false;
    }
}

bool FlashHandler_getMyJobsInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_CRONJOB,&mySchedule))
    {
        log_warning("got MyJobs OK");
        return true;
    }
    else
    {
        log_error("get MyJobs fail\n");
        return false;
    }
}

bool FlashHandler_saveMyJobsInStore()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_CRONJOB,&mySchedule,sizeof(mySchedule)))
    {
        log_info("save MyJobs ok");
        return true;
    }
    else
    {
        log_error("save MyJobs false");
        return false;
    }
}

bool FlashHandler_getJobCountDownInStore()
{
    if(FlashHandler_getData(NAMESPACE_GENARAL,KEY_COUNTDOWN,&myJobCountDown))
    {
        log_warning("got job countdown ok");
        return true;
    }
    else
    {
        log_error("get job countdown fail\n");
        return false;
    }
}

bool FlashHandler_saveJobCountDownInStore()
{
    if(FlashHandler_setData(NAMESPACE_GENARAL,KEY_COUNTDOWN,&myJobCountDown,sizeof(myJobCountDown)))
    {
        log_info("save job countdown ok");
        return true;
    }
    else
    {
        log_error("save job countdown false");
        return false;
    }
}

/*******************************************************************************
 * Switch State Functions
 ******************************************************************************/
// g_switchState được định nghĩa trong UartTouch.cpp
extern uint8_t g_switchState[4];  // NUM_SWITCH_TOUCH = 4
// g_lockTouch được định nghĩa trong Touch.cpp
extern bool g_lockTouch;

bool FlashHandler_getStateSwitchInStore()
{
    // Đọc trạng thái switch từ flash
    // g_switchState là uint8_t array, lưu trữ dưới dạng uint8_t
    uint8_t switchStateBuffer[4] = {0, 0, 0, 0};  // NUM_SWITCH_TOUCH = 4
    
    if(FlashHandler_getData(NAMESPACE_GENARAL, KEY_SWITCH_STATE, &switchStateBuffer))
    {
        log_info("Get switch state from flash success");
        // Copy vào biến global
        for (uint8_t i = 0; i < 4; i++)
        {
            g_switchState[i] = switchStateBuffer[i];
        }
        return true;
    }
    else
    {
        log_warning("Get switch state from flash: no data, using default");
        // Khởi tạo mặc định tất cả là OFF
        for (uint8_t i = 0; i < 4; i++)
        {
            g_switchState[i] = 0;
        }
        return false;
    }
}

bool FlashHandler_saveStateSwitchInStore()
{
    // g_switchState là uint8_t array
    uint8_t switchStateBuffer[4] = {0, 0, 0, 0};  // NUM_SWITCH_TOUCH = 4
    for (uint8_t i = 0; i < 4; i++)
    {
        switchStateBuffer[i] = g_switchState[i];
    }
    
    if(FlashHandler_setData(NAMESPACE_GENARAL, KEY_SWITCH_STATE, &switchStateBuffer, sizeof(switchStateBuffer)))
    {
        log_info("Save switch state to flash success");
        return true;
    }
    else
    {
        log_error("Save switch state to flash failed");
        return false;
    }
}

bool FlashHandler_saveLockTouchInStore()
{
    if (FlashHandler_setData(NAMESPACE_GENARAL, KEY_LOCK_TOUCH, &g_lockTouch, sizeof(g_lockTouch)))
    {
        log_info("save lock touch ok");
        return true;
    }
    else
    {
        log_error("save lock touch false");
        return false;
    }
}

bool FlashHandler_getLockTouchInStore()
{
    if (FlashHandler_getData(NAMESPACE_GENARAL, KEY_LOCK_TOUCH, &g_lockTouch))
    {
        printf("got lock touch: %d\n", g_lockTouch);
        return true;
    }
    else
    {
        log_error("get lock touch fail");
        return false;
    }
}

bool FlashHandler_getStateModeInStore()
{
    if (FlashHandler_getData(NAMESPACE_GENARAL, KEY_MODE_START, &g_stateMode))
    {
        printf("got mode start: %d\n", g_stateMode);
        return true;
    }
    else
    {
        log_error("get mode start fail");
        return false;
    }
}

bool FlashHandler_saveStateModeInStore()
{
    if (FlashHandler_setData(NAMESPACE_GENARAL, KEY_MODE_START, &g_stateMode, sizeof(g_stateMode)))
    {
        log_info("save mode start ok");
        return true;
    }
    else
    {
        log_error("save mode start false");
        return false;
    }
}
/***********************************************/

