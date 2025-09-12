/**
 ******************************************************************************
 * @file    voiceAuto.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __VOICE_AUTO_H
#define __VOICE_AUTO_H

/* Includes ------------------------------------------------------------------*/
#include "stdbool.h"
#include "stdint.h"
#include "cJSON.h"
#include "Global.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
#define MAX_VOICE_LOCAL_ID          4
#define MAX_VOICE_CMD_ONE_STATE     1
#define MAX_NUM_CMD_ONE_LOCAL_ID    4

#if ((MODEL_VER_NUMBER == MODEL_VER_5_VOICE_4_TOUCH_SQUARE) || (MODEL_VER_NUMBER == MODEL_VER_5_NO_VOICE_4_TOUCH_SQUARE))
    #define NUM_CMD_ARRAY_VOICE 4
#elif ((MODEL_VER_NUMBER == MODEL_VER_5_VOICE_1_TOUCH_SQUARE) || (MODEL_VER_NUMBER == MODEL_VER_5_NO_VOICE_1_TOUCH_SQUARE))
	#define NUM_CMD_ARRAY_VOICE 1
#endif

typedef struct 
{
    bool is_active;
    bool bufHardReset;
    bool bufConfigWifi;
} activeVoice_t;

typedef struct 
{
    uint8_t numMapIdState_0;
    uint8_t numMapIdState_1;
    int16_t mapIdList[2][MAX_NUM_CMD_ONE_LOCAL_ID];
} oneRuleOfLocalId_t;

typedef struct 
{
    oneRuleOfLocalId_t ruleList[MAX_VOICE_LOCAL_ID];
} voiceAutoRule_t;

typedef enum
{
    VOICE_STATE_OFF = 0,
    VOICE_STATE_ON = 1,
} state_voice_cmd;

typedef enum
{
    VOICE_MAP_ID_CHUC_NGU_NGON = 1,
    VOICE_MAP_ID_CHAO_BUOI_SANG = 2,
    VOICE_MAP_ID_BAT_DEN = 3,
    VOICE_MAP_ID_TAT_DEN = 4,
    VOICE_MAP_ID_BAT_TIVI = 5,
    VOICE_MAP_ID_TAT_TIVI = 6,
    VOICE_MAP_ID_BAT_DIEU_HOA = 7,
    VOICE_MAP_ID_TAT_DIEU_HOA = 8,
    VOICE_MAP_ID_BAT_QUAT = 11,
    VOICE_MAP_ID_TAT_QUAT = 12,
    VOICE_MAP_ID_BAT_NONG_LANH = 13,
    VOICE_MAP_ID_TAT_NONG_LANH = 14,
    VOICE_MAP_ID_TANG_AM_LUONG = 19,
    VOICE_MAP_ID_GIAM_AM_LUONG = 20,
    VOICE_MAP_ID_BAT_TIENG = 21,
    VOICE_MAP_ID_TAT_TIENG = 22,
    VOICE_MAP_ID_TANG_NHIET_DO = 23,
    VOICE_MAP_ID_GIAM_NHIET_DO = 24,
} voice_cmd_id;

typedef enum
{
    UNKNOWN_DEVICE = 0,
    TELEVISION = 1,
    FAN = 2,
    MAX_DEVICE
} type_device_ir_non_ac;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define KEY_IR_POWER_TV             "KPOWER"
#define KEY_IR_MUTE                 "KMUTE"
#define KEY_IR_VOL_UP               "KVOLUP"
#define KEY_IR_VOL_DOWN             "KVOLDW"
#define KEY_IR_CH_UP                "KCHUP"
#define KEY_IR_CH_DOWN              "KCHDW"

#define KEY_IR_POWER_FAN            "FPOWER"

/* Exported functions ------------------------------------------------------- */
void Voice_Initialize();
void voiceAuto_logVoiceAutoRule();
void voiceAuto_reportAllSetting();
void voiceAuto_checkRule(int16_t mapId);
bool voiceAuto_parseRule(cJSON* msg);
bool voiceAuto_modeActiveVoice(bool state);
void voiceAuto_reportActiveVoice();
void voiceAuto_reportVoiceAutoSetting();

void voiceAuto_enableBufferHardReset();
void voiceAuto_disableBufferHardReset();
void voiceAuto_enableBufferConfigWifi();
void voiceAuto_disableBufferConfigWifi();

}

#endif /*__VOICE_AUTO_H*/