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
#include "FlashHandler.h"
#include "MqttHandler.h"
#include "SMT_Protocol.h"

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

/*******************************************************************************
 * Variables
 ******************************************************************************/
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
}

void voiceAuto_reportAllSetting()
{
    voiceAuto_reportVoiceAutoSetting();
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

/***********************************************/