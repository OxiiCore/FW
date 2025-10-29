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
#include "UartTouch.h"
#include "FlashHandler.h"
#include "remoteControl.h"
#include "SMT_Protocol.h"
#include "irRemoteLib.h"
#include "timeCheck.h"
#include "wifi_repeater.h"
#include "ics43434.h"
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "HTG_Utility.h"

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
extern uint8_t g_switchState[NUM_SWITCH_TOUCH];
extern dataIrNonAcLocalCommon dataIrNonAcLocalCommon_Store[MAX_IR_NON_AC_COMMON];
extern dataIrNonAcLocalPrivate dataIrNonAcLocalPrivate_Store[MAX_IR_NON_AC_PRIVATE];
extern dataIrAcLocal dataIrAcLocal_Store[MAX_IR_AC];
extern info_repeater_t info_repeater;
extern ble_mesh_info_active info_active;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool checkVoiceAutoLocalSend = false;

activeVoice_t active_voice = {
    .is_active = false,
    .bufHardReset = false,
    .bufConfigWifi = false,
};

struct voiceAutoLocal 
{
    uint8_t temperature = 24;
    char mode[10] = "Cool";
    char power[5] = "Off";
    char fan[10] = "Medium";
} voiceLocalIr;

voiceAutoRule_t voiceRule = {0};

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void voiceAuto_defaultInit()
{
    for (uint8_t i = 0; i < NUM_CMD_ARRAY_VOICE; i++)
    {
        voiceRule.ruleList[i].numMapIdState_0 = MAX_VOICE_CMD_ONE_STATE;
        voiceRule.ruleList[i].numMapIdState_1 = MAX_VOICE_CMD_ONE_STATE;
        for (uint8_t j = 0; j < MAX_VOICE_CMD_ONE_STATE; j++)
        {
            voiceRule.ruleList[i].mapIdList[VOICE_STATE_OFF][j] = VOICE_MAP_ID_TAT_DEN;
            voiceRule.ruleList[i].mapIdList[VOICE_STATE_ON][j] = VOICE_MAP_ID_BAT_DEN;
        }
    }
}

void voiceAuto_irNonAcLocalSendCmd(char* ir_dataRaw)
{
    uint32_t countTimeEndCmd = 0;
                    
    cJSON *msgIr = cJSON_Parse(ir_dataRaw);
    cJSON* irSend = cJSON_GetObjectItem(msgIr,"d");
    int error = irRemoteLib_controlIrSend(irSend); 
	if (error == 0) 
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
            printf("count time: %lu\n", xTaskGetTickCount() - countTimeEndCmd);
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
	if (error == 0)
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
            printf("count time: %lu\n", xTaskGetTickCount() - countTimeEndCmd);
            countTimeEndCmd = 0;
            break;
        }
    }
}

void voiceAuto_sendIrNonAcLocal(int16_t mapId, uint8_t typeDeviceId)
{
    char data[100];
    for (int t = 0; t < MAX_IR_NON_AC_COMMON; t++)
    {
        if (dataIrNonAcLocalCommon_Store[t].MapID_Local != 0)
        {
            uint8_t type_device = UNKNOWN_DEVICE;

            if (strncmp(dataIrNonAcLocalPrivate_Store[t*MAX_IR_NON_AC_COMMAND].Key_dataLocal, "K", 1) == 0) {
                printf("type device: \"television\"\n");
                type_device = TELEVISION;
            }
            else if (strncmp(dataIrNonAcLocalPrivate_Store[t*MAX_IR_NON_AC_COMMAND].Key_dataLocal, "F", 1) == 0) {
                printf("type device: \"fan\"\n");
                type_device = FAN;
            }

            if (typeDeviceId != type_device) {
                printf("device unduplicated, continue check\n");
                continue;
            }

            if (checIrSendCommand()) return;
            for (int m = (t*MAX_IR_NON_AC_COMMAND); m < (t*MAX_IR_NON_AC_COMMAND + MAX_IR_NON_AC_COMMAND); m++)
            {
                if ((strcmp(dataIrNonAcLocalPrivate_Store[m].Key_dataLocal, KEY_IR_POWER_TV) == 0) && ((mapId == VOICE_MAP_ID_BAT_TIVI) || (mapId == VOICE_MAP_ID_TAT_TIVI))) {
                    sprintf(data,"{\"d\":{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"0x%llx\",\"Repeat\":%d}}", dataIrNonAcLocalCommon_Store[t].Protocol_Local, dataIrNonAcLocalCommon_Store[t].Bit_Local, dataIrNonAcLocalPrivate_Store[m].Data_Local, dataIrNonAcLocalCommon_Store[t].Repeat_Local);
                    log_warning("%s", data);
                    voiceAuto_irNonAcLocalSendCmd(data);
                    vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_PERIOD_MS);
                    break;
                }
                else if ((strcmp(dataIrNonAcLocalPrivate_Store[m].Key_dataLocal, KEY_IR_VOL_UP) == 0) && ((mapId == VOICE_MAP_ID_TANG_AM_LUONG))) {
                    sprintf(data,"{\"d\":{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"0x%llx\",\"Repeat\":%d}}", dataIrNonAcLocalCommon_Store[t].Protocol_Local, dataIrNonAcLocalCommon_Store[t].Bit_Local, dataIrNonAcLocalPrivate_Store[m].Data_Local, dataIrNonAcLocalCommon_Store[t].Repeat_Local);
                    log_warning("%s", data);
                    for (uint8_t k = 0; k < MAX_VOLUME; k++)
                    {
                        voiceAuto_irNonAcLocalSendCmd(data);
                        vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_PERIOD_MS);
                    }
                    break;
                }
                else if ((strcmp(dataIrNonAcLocalPrivate_Store[m].Key_dataLocal, KEY_IR_VOL_DOWN) == 0) && ((mapId == VOICE_MAP_ID_GIAM_AM_LUONG))) {
                    sprintf(data,"{\"d\":{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"0x%llx\",\"Repeat\":%d}}", dataIrNonAcLocalCommon_Store[t].Protocol_Local, dataIrNonAcLocalCommon_Store[t].Bit_Local, dataIrNonAcLocalPrivate_Store[m].Data_Local, dataIrNonAcLocalCommon_Store[t].Repeat_Local);
                    log_warning("%s", data);
                    for (uint8_t k = 0; k < MAX_VOLUME; k++)
                    {
                        voiceAuto_irNonAcLocalSendCmd(data);
                        vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_PERIOD_MS);
                    }
                    break;
                }
                else if ((strcmp(dataIrNonAcLocalPrivate_Store[m].Key_dataLocal, KEY_IR_MUTE) == 0) && ((mapId == VOICE_MAP_ID_BAT_TIENG) || (mapId == VOICE_MAP_ID_TAT_TIENG))) {
                    sprintf(data,"{\"d\":{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"0x%llx\",\"Repeat\":%d}}", dataIrNonAcLocalCommon_Store[t].Protocol_Local, dataIrNonAcLocalCommon_Store[t].Bit_Local, dataIrNonAcLocalPrivate_Store[m].Data_Local, dataIrNonAcLocalCommon_Store[t].Repeat_Local);
                    log_warning("%s", data);
                    voiceAuto_irNonAcLocalSendCmd(data);
                    vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_PERIOD_MS);
                    break;
                }
                else if ((strcmp(dataIrNonAcLocalPrivate_Store[m].Key_dataLocal, KEY_IR_POWER_FAN) == 0) && ((mapId == VOICE_MAP_ID_BAT_QUAT) || (mapId == VOICE_MAP_ID_TAT_QUAT))) {
                    sprintf(data,"{\"d\":{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"0x%llx\",\"Repeat\":%d}}", dataIrNonAcLocalCommon_Store[t].Protocol_Local, dataIrNonAcLocalCommon_Store[t].Bit_Local, dataIrNonAcLocalPrivate_Store[m].Data_Local, dataIrNonAcLocalCommon_Store[t].Repeat_Local);
                    log_warning("%s", data);
                    voiceAuto_irNonAcLocalSendCmd(data);
                    vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_PERIOD_MS);
                    break;
                }
            }
        }
    }
}

void voiceAuto_sendIrAcLocal(int16_t mapId)
{
    char data[100];
    bool confirm_temperature = false;

    for (int t = 0; t < MAX_IR_AC; t++)
    {
        if (dataIrAcLocal_Store[t].MapID_Local != 0)
        {
            if (checIrSendCommand()) return;
            switch (mapId)
            {
                case VOICE_MAP_ID_BAT_DIEU_HOA:
                    strcpy(voiceLocalIr.power,"On");
                    sprintf(data,"{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\"}}", dataIrAcLocal_Store[t].Vendor_Local, voiceLocalIr.power, voiceLocalIr.mode, voiceLocalIr.temperature);
                    break;
                case VOICE_MAP_ID_TAT_DIEU_HOA:
                    strcpy(voiceLocalIr.power,"Off");
                    sprintf(data,"{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\"}}", dataIrAcLocal_Store[t].Vendor_Local, voiceLocalIr.power);
                    break;
                case VOICE_MAP_ID_TANG_NHIET_DO:
                    if (strcmp(voiceLocalIr.power,"Off") == 0) return;
                    if (!confirm_temperature) {
                        voiceLocalIr.temperature++;
                        confirm_temperature = true;
                    }
                    if (voiceLocalIr.temperature >= 32) voiceLocalIr.temperature = 32;
                    sprintf(data,"{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\"}}", dataIrAcLocal_Store[t].Vendor_Local, voiceLocalIr.power, voiceLocalIr.mode, voiceLocalIr.temperature);
                    break;
                case VOICE_MAP_ID_GIAM_NHIET_DO:
                    if (strcmp(voiceLocalIr.power,"Off") == 0) return;
                    if (!confirm_temperature) {
                        voiceLocalIr.temperature--;
                        confirm_temperature = true;
                    }
                    if (voiceLocalIr.temperature <= 16) voiceLocalIr.temperature = 16;
                    sprintf(data,"{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\"}}", dataIrAcLocal_Store[t].Vendor_Local, voiceLocalIr.power, voiceLocalIr.mode, voiceLocalIr.temperature);
                    break;
            }
            log_warning("%s", data);
            voiceAuto_irAcLocalSendCmd(data);
            vTaskDelay(TIME_DELAY_IR_SEND/ portTICK_PERIOD_MS);
        }
    }
}

void voiceAuto_logVoiceAutoRule()
{
    printf("Log voice rule, num of rule: %d, size %d\n", NUM_CMD_ARRAY_VOICE, sizeof(voiceRule));
    for (uint8_t i = 0; i < NUM_CMD_ARRAY_VOICE; i++)
    {
        printf(" Lid: [%d].\n", i+1);
        printf("   State 0: num %d, mapId: ", MAX_VOICE_CMD_ONE_STATE);
        for (uint8_t j = 0; j < MAX_VOICE_CMD_ONE_STATE; j++)
        {
            printf("%d, ", voiceRule.ruleList[i].mapIdList[VOICE_STATE_OFF][j]);
        }
        printf("\n");
        printf("   State 1: num %d, mapId: ", MAX_VOICE_CMD_ONE_STATE);
        for (uint8_t j = 0; j < MAX_VOICE_CMD_ONE_STATE; j++)
        {
            printf("%d, ",voiceRule.ruleList[i].mapIdList[VOICE_STATE_ON][j]);
        }
        printf("\n");
    }
    printf("\n");
}

void Voice_Initialize()
{
    voiceAuto_defaultInit();
    if (!FlashHandler_getVoiceSettingInStore())
    {
        FlashHandler_saveVoiceSettingInStore();
    }
    voiceAuto_logVoiceAutoRule();

    if (!FlashHandler_getActiveVoice())
    {
        FlashHandler_saveActiveVoice();
    }
    if (active_voice.is_active) ICS_i2sInit();
}

void voiceAuto_reportAllSetting()
{
    voiceAuto_reportActiveVoice();
    voiceAuto_reportVoiceAutoSetting();
}

void voiceAuto_checkRule(int16_t mapId)
{
    bool check_state_voice_cmd = false;

    for (uint8_t i = 0; i < NUM_CMD_ARRAY_VOICE; i++)
    {
        for (uint8_t j = 0; j < MAX_VOICE_CMD_ONE_STATE; j++)
        {
            if (mapId == voiceRule.ruleList[i].mapIdList[VOICE_STATE_OFF][j])
            {
                check_state_voice_cmd = true;
                uartTouch_sendSwitchState(i+1, VOICE_STATE_OFF, false);
                g_switchState[i] = VOICE_STATE_OFF;
                vTaskDelay(25/portTICK_PERIOD_MS);
                break;
            }
            else if (mapId == voiceRule.ruleList[i].mapIdList[VOICE_STATE_ON][j])
            {
                check_state_voice_cmd = true;
                uartTouch_sendSwitchState(i+1, VOICE_STATE_ON, false);
                g_switchState[i] = VOICE_STATE_ON;
                vTaskDelay(25/portTICK_PERIOD_MS);
                break;
            }
        }
    }

    if (check_state_voice_cmd)
    {
        Oxii_Delay_Ms_Random(200, 400);
        uartTouch_updateStateVoiceCmd();
    }

    // voice thực hiện cho data IR local
    switch (mapId)
    {
        case VOICE_MAP_ID_BAT_TIVI:
            voiceAuto_sendIrNonAcLocal(VOICE_MAP_ID_BAT_TIVI, TELEVISION);
            break;
        case VOICE_MAP_ID_TAT_TIVI:
            voiceAuto_sendIrNonAcLocal(VOICE_MAP_ID_TAT_TIVI, TELEVISION);
            break;
        case VOICE_MAP_ID_BAT_DIEU_HOA:
            voiceAuto_sendIrAcLocal(VOICE_MAP_ID_BAT_DIEU_HOA);
            break;
        case VOICE_MAP_ID_TAT_DIEU_HOA:
            voiceAuto_sendIrAcLocal(VOICE_MAP_ID_TAT_DIEU_HOA);
            break;
        case VOICE_MAP_ID_BAT_QUAT:
            voiceAuto_sendIrNonAcLocal(VOICE_MAP_ID_BAT_QUAT, FAN);
            break;
        case VOICE_MAP_ID_TAT_QUAT:
            voiceAuto_sendIrNonAcLocal(VOICE_MAP_ID_TAT_QUAT, FAN);
            break;
        case VOICE_MAP_ID_TANG_AM_LUONG:
            voiceAuto_sendIrNonAcLocal(VOICE_MAP_ID_TANG_AM_LUONG, TELEVISION);
            break;
        case VOICE_MAP_ID_GIAM_AM_LUONG:
            voiceAuto_sendIrNonAcLocal(VOICE_MAP_ID_GIAM_AM_LUONG, TELEVISION);
            break;
        case VOICE_MAP_ID_BAT_TIENG:
            voiceAuto_sendIrNonAcLocal(VOICE_MAP_ID_BAT_TIENG, TELEVISION);
            break;
        case VOICE_MAP_ID_TAT_TIENG:
            voiceAuto_sendIrNonAcLocal(VOICE_MAP_ID_TAT_TIENG, TELEVISION);
            break;
        case VOICE_MAP_ID_TANG_NHIET_DO:
            voiceAuto_sendIrAcLocal(VOICE_MAP_ID_TANG_NHIET_DO);
            break;
        case VOICE_MAP_ID_GIAM_NHIET_DO:
            voiceAuto_sendIrAcLocal(VOICE_MAP_ID_GIAM_NHIET_DO);
            break;
    }
}

bool voiceAuto_parseRule(cJSON* msg)
{
    if (cJSON_IsArray(msg))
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
                uint8_t lid = cJSON_GetObjectItem(item_check, "lid")->valueint;
                cJSON* map = cJSON_GetObjectItem(item_check, "map");

                if ((lid < 1) || (lid > 4))
                {
                    log_error("Voice setting invalid");
                    return false;
                }

                if (cJSON_HasObjectItem(map, "state_0") && cJSON_HasObjectItem(map, "state_1"))
                {
                    cJSON* arr_0 = cJSON_GetObjectItem(map, "state_0");
                    cJSON* arr_1 = cJSON_GetObjectItem(map, "state_1");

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
            uint8_t lid = cJSON_GetObjectItem(item_write, "lid")->valueint;
            cJSON* map = cJSON_GetObjectItem(item_write, "map");
            cJSON* arr_0 = cJSON_GetObjectItem(map, "state_0");
            cJSON* arr_1 = cJSON_GetObjectItem(map, "state_1");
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
        if (!FlashHandler_saveVoiceSettingInStore())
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

bool voiceAuto_modeActiveVoice(bool state)
{
    if (state && active_voice.is_active) 
    {
        log_error("Mode active voice is running...");
        voiceAuto_reportActiveVoice();
        vTaskDelay(100/portTICK_PERIOD_MS);
        return false;
    }
    else if (state && !active_voice.is_active) 
    {
        log_warning("Enable mode active voice");
        active_voice.is_active = true;
        FlashHandler_saveActiveVoice();

        // đã chạy active voice thì không chạy ble mesh và wifi repeater
        BLE_Mesh_comMode(false);
        Wifi_changeModeWifi(false);
    }
    if (!state && !active_voice.is_active) 
    {
        log_error("Mode active voice is not run...");
        voiceAuto_reportActiveVoice();
        vTaskDelay(100/portTICK_PERIOD_MS);
        return false;
    }
    else if (!state && active_voice.is_active) 
    {
        log_warning("Disable mode active voice");
        active_voice.is_active = false;
        FlashHandler_saveActiveVoice();
    }
    voiceAuto_reportActiveVoice();
    vTaskDelay(100/portTICK_PERIOD_MS);
    return true;
}

void voiceAuto_reportActiveVoice()
{
    char buf[10] = "";
    sprintf(buf, "%d", active_voice.is_active);
    MQTT_PublishDataCommon(buf, PRO_CODE_ACTIVE_VOICE);
}

void voiceAuto_reportVoiceAutoSetting()
{
    char voice_setting[250] = "";

    sprintf(voice_setting,"{\"d\":[");
    for (uint8_t i = 0; i < NUM_CMD_ARRAY_VOICE; i++)
    {
        char buf_sub[100] = "";
        sprintf(buf_sub, "{\"lid\":%d,\"map\":{\"state_0\":[%d],\"state_1\":[%d]}},", i+1, voiceRule.ruleList[i].mapIdList[VOICE_STATE_OFF][0], voiceRule.ruleList[i].mapIdList[VOICE_STATE_ON][0]);
        strncat(voice_setting, buf_sub, strlen(buf_sub));
    }
    voice_setting[strlen(voice_setting) - 1] = '\0'; //remove ','
    strcat(voice_setting, "]}");
    
    MQTT_publishWithData(voice_setting, PRO_CODE_F_VOICE_SETTING);
}

/*******************************************************************************
 * Flash Handle Functions
 ******************************************************************************/
void voiceAuto_enableBufferHardReset()
{
    active_voice.is_active = false;
    active_voice.bufHardReset = true;
    FlashHandler_saveActiveVoice();
    voiceAuto_reportActiveVoice();
}

void voiceAuto_disableBufferHardReset()
{
    active_voice.is_active = true;
    active_voice.bufHardReset = false;
    FlashHandler_saveActiveVoice();
    voiceAuto_reportActiveVoice();
}

void voiceAuto_enableBufferConfigWifi()
{
    active_voice.is_active = false;
    active_voice.bufConfigWifi = true;
    FlashHandler_saveActiveVoice();
    voiceAuto_reportActiveVoice();
}

void voiceAuto_disableBufferConfigWifi()
{
    active_voice.is_active = true;
    active_voice.bufConfigWifi = false;
    FlashHandler_saveActiveVoice();
    voiceAuto_reportActiveVoice();
    // khi hủy bộ đệm để cấu hình wifi thì hủy tất cả những bộ đệm liên quan
    info_repeater.changeWifi_Buffer = false;
    Flash_saveInfoRepeater();
    info_active.bleMesh_bufConfigWifi = false;
	BLE_Mesh_saveInfoActive();
}

/***********************************************/