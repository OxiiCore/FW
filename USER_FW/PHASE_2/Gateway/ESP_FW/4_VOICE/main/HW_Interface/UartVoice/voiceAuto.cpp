/**
 ******************************************************************************
 * @file    voiceAuto.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "voiceAuto.h"
#include "Global.h"
#include "UartVoice.h"
#include "FlashHandler.h"
#include "remoteControl.h"
#include "SMT_Protocol.h"
#include "irRemoteLib.h"
#include "timeCheck.h"
#include "wifi_repeater.h"
#include "scenario.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Voice_Auto"

#ifndef DISABLE_LOG_ALL
#define VOICE_AUTO_LOG_INFO_ON
#endif

#ifdef VOICE_AUTO_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define TIME_DELAY_IR_SEND 50
#define MAX_VOLUME 5

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool checkStateIrSendCmd;
extern dataIrNonAcLocalCommon dataIrNonAcLocalCommon_Store[MAX_IR_NON_AC_COMMON];
extern dataIrNonAcLocalPrivate dataIrNonAcLocalPrivate_Store[MAX_IR_NON_AC_PRIVATE];
extern dataIrAcLocal dataIrAcLocal_Store[MAX_IR_AC];
extern dataInfoWifiRepeater_t infoWifiRepeater;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool voiceAutoCheckModeDefault = true;
bool checkVoiceAutoLocalSend = false;

struct voiceAutoLocal 
{
    uint8_t temperature = 24;
    char mode[10] = "Cool";
    char power[5] = "Off";
    char fan[10] = "Medium";
} voiceLocalIr;

voiceAutoRule_t voiceRule = {
    0
    /*----------------------- For Test -----------------------*/
    // {"d":[{"lid": 1,"map":{"state_0":[4,8],"state_1":[7,3]}},
    //       {"lid": 2,"map":{"state_0":[4,14],"state_1":[13,3]}},
    //       {"lid": 3,"map":{"state_0":[4,6],"state_1":[5,3]}},
    //       {"lid": 4,"map":{"state_0":[4,12],"state_1":[11,3]}}]
    // }
};

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void voiceAuto_defaultInit()
{
    for (uint8_t i = 0; i < NUM_CMD_ARRAY_VOICE; i++)
    {
        voiceRule.ruleList[i].numMapIdState_0 = 1;
        voiceRule.ruleList[i].numMapIdState_1 = 1;
        // voiceRule.ruleList[i].mapIdList[0][0] = TAT_DEN;
        // voiceRule.ruleList[i].mapIdList[1][0] = BAT_DEN;

      
    }
}

void voiceAuto_irNonAcLocalSendCmd(char* ir_dataRaw)
{
    uint32_t countTimeEndCmd = 0;
                    
    cJSON *msgIr = cJSON_Parse(ir_dataRaw);
    cJSON* irSend = cJSON_GetObjectItem(msgIr,"d");
    int error = irRemoteLib_controlIrSend(irSend); 
	if(error == 0) 
    {
		PROTO_replyIrSend(ir_dataRaw);
        checkVoiceAutoLocalSend = true;
	}
	else 
    {
        checkStateIrSendCmd = false;
		PROTO_replyIrErrorCode(error, PRO_CODE_F_IR_SEND);
	}

    cJSON_Delete(msgIr);
    while (checkVoiceAutoLocalSend)
    {
        if (countTimeEndCmd == 0) countTimeEndCmd = xTaskGetTickCount();
        if (!checkStateIrSendCmd) {
            printf("count time: %d\n", xTaskGetTickCount() - countTimeEndCmd);
            countTimeEndCmd = 0;
            break;
        }
    }
}

void voiceAuto_irAcLocalSendCmd(char* ir_dataRaw)
{
    uint32_t countTimeEndCmd = 0;

    cJSON *msgIr = cJSON_Parse(ir_dataRaw);
    cJSON* irHvac = cJSON_GetObjectItem(msgIr,"d");
	int error = irRemoteLib_controlIrHvac(irHvac); 
	if(error == 0)
	{
		PROTO_replyIrHvac(ir_dataRaw);
        checkVoiceAutoLocalSend = true;
	}
	else
    {
        checkStateIrSendCmd = false;
		PROTO_replyIrErrorCode(error, PRO_CODE_F_IR_HVAC);
	}
    cJSON_Delete(msgIr);
    while (checkVoiceAutoLocalSend)
    {
        if (countTimeEndCmd == 0) countTimeEndCmd = xTaskGetTickCount();
        if (!checkStateIrSendCmd) {
            printf("count time: %d\n", xTaskGetTickCount() - countTimeEndCmd);
            countTimeEndCmd = 0;
            break;
        }
    }
}

void voiceAuto_sendIrNonAcLocal(int16_t mapId, uint8_t typeDeviceId)
{
    // char data[100];
    // for (int t = 0; t < MAX_IR_NON_AC_COMMON; t++)
    // {
    //     if (dataIrNonAcLocalCommon_Store[t].MapID_Local != 0)
    //     {
    //         uint8_t type_device = UNKNOWN_DEVICE;

    //         if (strncmp(dataIrNonAcLocalPrivate_Store[t*MAX_IR_NON_AC_COMMAND].Key_dataLocal, "K", 1) == 0) {
    //             printf("type device: \"television\"\n");
    //             type_device = TELEVISION;
    //         }
    //         else if (strncmp(dataIrNonAcLocalPrivate_Store[t*MAX_IR_NON_AC_COMMAND].Key_dataLocal, "F", 1) == 0) {
    //             printf("type device: \"fan\"\n");
    //             type_device = FAN;
    //         }

    //         if (typeDeviceId != type_device) {
    //             printf("device unduplicated, continue check\n");
    //             continue;
    //         }

    //         if (checIrSendCommand()) return;
    //         for (int m = (t*MAX_IR_NON_AC_COMMAND); m < (t*MAX_IR_NON_AC_COMMAND + MAX_IR_NON_AC_COMMAND); m++)
    //         {
    //             if ((strcmp(dataIrNonAcLocalPrivate_Store[m].Key_dataLocal, KEY_IR_POWER) == 0) && ((mapId == BAT_TIVI) || (mapId == TAT_TIVI))) {
    //                 sprintf(data,"{\"d\":{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"0x%llx\",\"Repeat\":%d}}", dataIrNonAcLocalCommon_Store[t].Protocol_Local, dataIrNonAcLocalCommon_Store[t].Bit_Local, dataIrNonAcLocalPrivate_Store[m].Data_Local, dataIrNonAcLocalCommon_Store[t].Repeat_Local);
    //                 log_warning("%s", data);
    //                 voiceAuto_irNonAcLocalSendCmd(data);
    //                 vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_RATE_MS);
    //                 break;
    //             }
    //             else if ((strcmp(dataIrNonAcLocalPrivate_Store[m].Key_dataLocal, KEY_IR_VOL_UP) == 0) && ((mapId == TANG_AM_LUONG))) {
    //                 sprintf(data,"{\"d\":{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"0x%llx\",\"Repeat\":%d}}", dataIrNonAcLocalCommon_Store[t].Protocol_Local, dataIrNonAcLocalCommon_Store[t].Bit_Local, dataIrNonAcLocalPrivate_Store[m].Data_Local, dataIrNonAcLocalCommon_Store[t].Repeat_Local);
    //                 log_warning("%s", data);
    //                 for (uint8_t k = 0; k < MAX_VOLUME; k++)
    //                 {
    //                     voiceAuto_irNonAcLocalSendCmd(data);
    //                     vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_RATE_MS);
    //                 }
    //                 break;
    //             }
    //             else if ((strcmp(dataIrNonAcLocalPrivate_Store[m].Key_dataLocal, KEY_IR_VOL_DOWN) == 0) && ((mapId == GIAM_AM_LUONG))) {
    //                 sprintf(data,"{\"d\":{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"0x%llx\",\"Repeat\":%d}}", dataIrNonAcLocalCommon_Store[t].Protocol_Local, dataIrNonAcLocalCommon_Store[t].Bit_Local, dataIrNonAcLocalPrivate_Store[m].Data_Local, dataIrNonAcLocalCommon_Store[t].Repeat_Local);
    //                 log_warning("%s", data);
    //                 for (uint8_t k = 0; k < MAX_VOLUME; k++)
    //                 {
    //                     voiceAuto_irNonAcLocalSendCmd(data);
    //                     vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_RATE_MS);
    //                 }
    //                 break;
    //             }
    //             else if ((strcmp(dataIrNonAcLocalPrivate_Store[m].Key_dataLocal, KEY_IR_MUTE) == 0) && ((mapId == BAT_TIENG) || (mapId == TAT_TIENG))) {
    //                 sprintf(data,"{\"d\":{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"0x%llx\",\"Repeat\":%d}}", dataIrNonAcLocalCommon_Store[t].Protocol_Local, dataIrNonAcLocalCommon_Store[t].Bit_Local, dataIrNonAcLocalPrivate_Store[m].Data_Local, dataIrNonAcLocalCommon_Store[t].Repeat_Local);
    //                 log_warning("%s", data);
    //                 voiceAuto_irNonAcLocalSendCmd(data);
    //                 vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_RATE_MS);
    //                 break;
    //             }
    //             else if ((strcmp(dataIrNonAcLocalPrivate_Store[m].Key_dataLocal, KEY_IR_POWER_FAN) == 0) && ((mapId == BAT_QUAT) || (mapId == TAT_QUAT))) {
    //                 sprintf(data,"{\"d\":{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"0x%llx\",\"Repeat\":%d}}", dataIrNonAcLocalCommon_Store[t].Protocol_Local, dataIrNonAcLocalCommon_Store[t].Bit_Local, dataIrNonAcLocalPrivate_Store[m].Data_Local, dataIrNonAcLocalCommon_Store[t].Repeat_Local);
    //                 log_warning("%s", data);
    //                 voiceAuto_irNonAcLocalSendCmd(data);
    //                 vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_RATE_MS);
    //                 break;
    //             }
    //         }
    //     }
    // }
}

void voiceAuto_sendIrAcLocal(int16_t mapId)
{
    // char data[100];
    // bool confirm_temperature = false;

    // for (int t = 0; t < MAX_IR_AC; t++)
    // {
    //     if (dataIrAcLocal_Store[t].MapID_Local != 0)
    //     {
    //         if (checIrSendCommand()) return;
    //         switch (mapId)
    //         {
    //             case BAT_DIEU_HOA:
    //                 strcpy(voiceLocalIr.power,"On");
    //                 sprintf(data,"{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\"}}", dataIrAcLocal_Store[t].Vendor_Local, voiceLocalIr.power, voiceLocalIr.mode, voiceLocalIr.temperature);
    //                 break;
    //             case TAT_DIEU_HOA:
    //                 strcpy(voiceLocalIr.power,"Off");
    //                 sprintf(data,"{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\"}}", dataIrAcLocal_Store[t].Vendor_Local, voiceLocalIr.power);
    //                 break;
    //             // case SUOI_AM:
    //             //     if (strcmp(voiceLocalIr.power,"Off") == 0) return;
    //             //     strcpy(voiceLocalIr.mode,"Heat");
    //             //     if (!confirm_temperature) {
    //             //         voiceLocalIr.temperature = 28;
    //             //         confirm_temperature = true;
    //             //     }
    //             //     strcpy(voiceLocalIr.fan,"Max");
    //             //     sprintf(data,"{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\",\"FanSpeed\":\"%s\"}}", dataIrAcLocal_Store[t].Vendor_Local, voiceLocalIr.power, voiceLocalIr.mode, voiceLocalIr.temperature, voiceLocalIr.fan);
    //             //     break;
    //             // case LAM_MAT:
    //             //     if (strcmp(voiceLocalIr.power,"Off") == 0) return;
    //             //     strcpy(voiceLocalIr.mode,"Cool");
    //             //     if (!confirm_temperature) {
    //             //         voiceLocalIr.temperature = 20;
    //             //         confirm_temperature = true;
    //             //     }
    //             //     strcpy(voiceLocalIr.fan,"Max");
    //             //     sprintf(data,"{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\",\"FanSpeed\":\"%s\"}}", dataIrAcLocal_Store[t].Vendor_Local, voiceLocalIr.power, voiceLocalIr.mode, voiceLocalIr.temperature, voiceLocalIr.fan);
    //             //     break;
    //             case TANG_NHIET_DO:
    //                 if (strcmp(voiceLocalIr.power,"Off") == 0) return;
    //                 if (!confirm_temperature) {
    //                     voiceLocalIr.temperature++;
    //                     confirm_temperature = true;
    //                 }
    //                 if (voiceLocalIr.temperature >= 32) voiceLocalIr.temperature = 32;
    //                 sprintf(data,"{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\"}}", dataIrAcLocal_Store[t].Vendor_Local, voiceLocalIr.power, voiceLocalIr.mode, voiceLocalIr.temperature);
    //                 break;
    //             case GIAM_NHIET_DO:
    //                 if (strcmp(voiceLocalIr.power,"Off") == 0) return;
    //                 if (!confirm_temperature) {
    //                     voiceLocalIr.temperature--;
    //                     confirm_temperature = true;
    //                 }
    //                 if (voiceLocalIr.temperature <= 16) voiceLocalIr.temperature = 16;
    //                 sprintf(data,"{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\"}}", dataIrAcLocal_Store[t].Vendor_Local, voiceLocalIr.power, voiceLocalIr.mode, voiceLocalIr.temperature);
    //                 break;
    //         }
    //         log_warning("%s", data);
    //         voiceAuto_irAcLocalSendCmd(data);
    //         vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_RATE_MS);
    //     }
    // }
}

void voiceAuto_logVoiceAutoRule()
{
    printf("Log voice rule, num of rule: %d, size %d\n", NUM_CMD_ARRAY_VOICE, sizeof(voiceRule));
    for(uint8_t i = 0; i < NUM_CMD_ARRAY_VOICE; i++)
    {
        printf("Lid: [%d].\n",i+1);
        printf("   State 0: num %d, mapId: ",voiceRule.ruleList[i].numMapIdState_0);
        for(uint8_t j = 0; j < voiceRule.ruleList[i].numMapIdState_0; j++)
        {
            printf("%d, ",voiceRule.ruleList[i].mapIdList[0][j]);
        }
        printf("\n");
        printf("   State 1: num %d, mapId: ",voiceRule.ruleList[i].numMapIdState_1);
        for(uint8_t j = 0; j < voiceRule.ruleList[i].numMapIdState_1; j++)
        {
            printf("%d, ",voiceRule.ruleList[i].mapIdList[1][j]);
        }
        printf("\n");
    }
    printf("\n");
}

void voiceAuto_init()
{
    voiceAuto_defaultInit();
    if(!Flash_loadVoiceAutoDefault())
    {
        Flash_saveVoiceAutoDefault();
    }
    if(!FlashHandler_getVoiceSettingInStore())
    {
        FlashHandler_saveVoiceSettingInStore();
    }   
    voiceAuto_logVoiceAutoRule();
}

void voiceAuto_reportAllSetting()
{
    // tạm thời chưa xử lý
}

void voiceAuto_checkRule(int16_t mapId)
{
    // if((mapId == BAT_MANG) || (mapId == TAT_MANG))
    // {
    //     if (mapId == BAT_MANG) 
    //     {
    //         Wifi_changeModeWifi(true);
    //     }
    //     else
    //     {
    //         Wifi_changeModeWifi(false);
    //     }
    //     return;
    // }

    // if ((mapId >= BAT_KICH_BAN_MOT) || (mapId <= DONG_TAT_CA))
    if ((mapId >= 2) || (mapId <= 20))
    {
        Scenario_processVoiceCommand(mapId);
        return;
    }
    
    // if (voiceAutoCheckModeDefault)
    // {
    //     log_warning("Voice Auto Default Is Running");
    //     for(uint8_t k = 0; k < NUM_CMD_ARRAY_VOICE; k++)
    //     {
    //         if(mapId == BAT_DEN)
    //         {
    //             uartVoice_sendSwitchState(k+1, 1);
    //             MQTT_PublishActivityLog(k+1, 1, "esp_voiceStateSwitch");
    //             vTaskDelay(25/ portTICK_RATE_MS);
    //         }
    //         else if(mapId == TAT_DEN)
    //         {
    //             uartVoice_sendSwitchState(k+1, 0);
    //             MQTT_PublishActivityLog(k+1, 0, "esp_voiceStateSwitch");
    //             vTaskDelay(25/ portTICK_RATE_MS);
    //         }
    //     }
    // }
    // else 
    // {
    //     for(uint8_t i = 0; i < NUM_CMD_ARRAY_VOICE; i++)
    //     {
    //         bool isInState_0 = false;
    //         for(uint8_t j = 0; j < voiceRule.ruleList[i].numMapIdState_0; j++)
    //         {
    //             if(mapId == voiceRule.ruleList[i].mapIdList[0][j])
    //             {
    //                 //co the check neu on thi off
    //                 uartVoice_sendSwitchState(i+1, 0);
    //                 MQTT_PublishActivityLog(i+1, 0, "esp_voiceStateSwitch");
    //                 vTaskDelay(25/ portTICK_RATE_MS);
    //                 isInState_0 = true; //neu id co trong lenh tat roi thi k co trong lenh bat nua
    //                 break;
    //             }
    //         }
    //         if(isInState_0)
    //         {
    //             continue;
    //         }
    //         for(uint8_t j = 0; j < voiceRule.ruleList[i].numMapIdState_1; j++)
    //         {
    //             if(mapId == voiceRule.ruleList[i].mapIdList[1][j])
    //             {
    //                 //co the check neu off thi on
    //                 uartVoice_sendSwitchState(i+1, 1);
    //                 MQTT_PublishActivityLog(i+1, 1, "esp_voiceStateSwitch");
    //                 vTaskDelay(25/ portTICK_RATE_MS);
    //                 break;
    //             }
    //         }
    //     }
    // }

    // voice thực hiện cho data IR local
    // switch (mapId)
    // {
    //     case BAT_TIVI:
    //         voiceAuto_sendIrNonAcLocal(BAT_TIVI, TELEVISION);
    //         break;
    //     case TAT_TIVI:
    //         voiceAuto_sendIrNonAcLocal(TAT_TIVI, TELEVISION);
    //         break;
    //     case BAT_DIEU_HOA:
    //         voiceAuto_sendIrAcLocal(BAT_DIEU_HOA);
    //         break;
    //     case TAT_DIEU_HOA:
    //         voiceAuto_sendIrAcLocal(TAT_DIEU_HOA);
    //         break;
    //     // case SUOI_AM:
    //     //     voiceAuto_sendIrAcLocal(SUOI_AM);
    //     //     break;
    //     // case LAM_MAT:
    //     //     voiceAuto_sendIrAcLocal(LAM_MAT);
    //     //     break;
    //     case BAT_QUAT:
    //         voiceAuto_sendIrNonAcLocal(BAT_QUAT, FAN);
    //         break;
    //     case TAT_QUAT:
    //         voiceAuto_sendIrNonAcLocal(TAT_QUAT, FAN);
    //         break;
    //     case TANG_AM_LUONG:
    //         voiceAuto_sendIrNonAcLocal(TANG_AM_LUONG, TELEVISION);
    //         break;
    //     case GIAM_AM_LUONG:
    //         voiceAuto_sendIrNonAcLocal(GIAM_AM_LUONG, TELEVISION);
    //         break;
    //     case BAT_TIENG:
    //         voiceAuto_sendIrNonAcLocal(BAT_TIENG, TELEVISION);
    //         break;
    //     case TAT_TIENG:
    //         voiceAuto_sendIrNonAcLocal(TAT_TIENG, TELEVISION);
    //         break;
    //     case TANG_NHIET_DO:
    //         voiceAuto_sendIrAcLocal(TANG_NHIET_DO);
    //         break;
    //     case GIAM_NHIET_DO:
    //         voiceAuto_sendIrAcLocal(GIAM_NHIET_DO);
    //         break;
    // }
}

bool voiceAuto_parseRule(cJSON* msg)
{
    if(cJSON_IsArray(msg))
    {
        uint8_t numLid = cJSON_GetArraySize(msg);
        if ((numLid == 0) || (numLid > NUM_CMD_ARRAY_VOICE))
        {
            log_error("Voice setting invalid");
            return false;
        }

        for (uint8_t check_lid = 0; check_lid < numLid; check_lid++)
        {
            cJSON* item_check = cJSON_GetArrayItem(msg, check_lid);
            if (cJSON_HasObjectItem(item_check, "lid") && cJSON_HasObjectItem(item_check, "map"))
            {
                uint8_t lid = cJSON_GetObjectItem(item_check,"lid")->valueint;
                cJSON* map = cJSON_GetObjectItem(item_check, "map");

                if ((lid < 1) || (lid > 4))
                {
                    log_error("Voice setting invalid");
                    return false;
                }

                if(cJSON_HasObjectItem(map,"state_0") && cJSON_HasObjectItem(map,"state_1"))
                {
                    cJSON* arr_0 = cJSON_GetObjectItem(map,"state_0");
                    cJSON* arr_1 = cJSON_GetObjectItem(map,"state_1");

                    if (!cJSON_IsArray(arr_0) || !cJSON_IsArray(arr_1))
                    {
                        log_error("Voice setting invalid");
                        return false;
                    }
                    else
                    {
                        uint8_t numState_0 = cJSON_GetArraySize(arr_0);
                        uint8_t numState_1 = cJSON_GetArraySize(arr_1);

                        if ((numState_0 > MAX_VOICE_CMD_ONE_STATE) || (numState_1 > MAX_VOICE_CMD_ONE_STATE) || (numState_0 != numState_1)) 
                        {
                            log_error("Voice setting invalid");
                            return false;
                        }
                    }
                }
                else
                {
                    log_error("Voice setting invalid");
                    return false;
                }
            }
            else
            {
                log_error("Voice setting invalid");
                return false;
            }
        }
        
        for (uint8_t write_lid = 0; write_lid < numLid; write_lid++)
        {
            cJSON* item_write = cJSON_GetArrayItem(msg, write_lid);
            uint8_t lid = cJSON_GetObjectItem(item_write,"lid")->valueint;
            cJSON* map = cJSON_GetObjectItem(item_write, "map");
            cJSON* arr_0 = cJSON_GetObjectItem(map,"state_0");
            cJSON* arr_1 = cJSON_GetObjectItem(map,"state_1");
            uint8_t numState_0 = cJSON_GetArraySize(arr_0);
            uint8_t numState_1 = cJSON_GetArraySize(arr_1);

            voiceRule.ruleList[lid - 1].numMapIdState_0 = numState_0;
            voiceRule.ruleList[lid - 1].numMapIdState_1 = numState_1;

            for (uint8_t i = 0; i < numState_0; i++)
            {
                voiceRule.ruleList[lid - 1].mapIdList[0][i] = cJSON_GetArrayItem(arr_0,i)->valueint;
            }
            for (uint8_t j = 0; j < numState_1; j++)
            {
                voiceRule.ruleList[lid - 1].mapIdList[1][j] = cJSON_GetArrayItem(arr_1,j)->valueint;
            }
        }

        printf("Check rule voice setting ok\n");
        if(!FlashHandler_saveVoiceSettingInStore())
        {
            log_error("Voice setting save fail");
            return false;
        }
        else voiceAuto_logVoiceAutoRule();
    }
    else 
    {
        log_error("Voice setting invalid");
        return false;
    }

    return true;
}

/*******************************************************************************
 * Flash Functions
 ******************************************************************************/
bool Flash_saveVoiceAutoDefault()
{
    if (FlashHandler_setData(NAME_VOICE_AUTO_DEFAULT, KEY_VOICE_AUTO_DEFAULT, &voiceAutoCheckModeDefault, sizeof(voiceAutoCheckModeDefault))) {
        log_info("Set voice auto default success\n");
        return true;
    }
    else {
        log_error("Set voice auto default fail\n");
        return false;
    }
}

bool Flash_loadVoiceAutoDefault()
{
    if (FlashHandler_getData(NAME_VOICE_AUTO_DEFAULT, KEY_VOICE_AUTO_DEFAULT, &voiceAutoCheckModeDefault)) {
        printf("Get voice auto default: %s\n", (voiceAutoCheckModeDefault == true) ? "Yes" : "No");
        return true;
    }
    else {
        printf("Get voice auto default: no data\n");
        return false;
    }
}

/***********************************************/