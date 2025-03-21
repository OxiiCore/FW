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
#define MAX_VOICE_LOCAL_ID 4
#define MAX_VOICE_CMD_ONE_STATE 1
#define MAX_NUM_CMD_VOICE_FOR_ONE_LOCAL_ID 20

#if ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_4_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_4_TOUCH_SQUARE_EW))
    #define NUM_CMD_ARRAY_VOICE 4
#elif ((MODEL_VER_NUMBER == MODEL_VER3_VOICE_1_TOUCH_SQUARE_EW) || (MODEL_VER_NUMBER == MODEL_VER3_NO_VOICE_1_TOUCH_SQAURE_EW))
	#define NUM_CMD_ARRAY_VOICE 1
#endif

typedef struct 
{
    uint8_t numMapIdState_0;
    uint8_t numMapIdState_1;
    int16_t mapIdList[2][MAX_NUM_CMD_VOICE_FOR_ONE_LOCAL_ID];  // 2 state
} oneRuleOfLocalId_t;

typedef struct 
{
    oneRuleOfLocalId_t ruleList[MAX_VOICE_LOCAL_ID];
} voiceAutoRule_t;

typedef enum
{
    VOICE_MAP_ID_MO_TAT_CA = 39,
    VOICE_MAP_ID_DONG_TAT_CA = 40,
    VOICE_MAP_ID_MO_CUA_HAT_LEN = 41,
    VOICE_MAP_ID_MO_CUA_HAT_RA = 42,
    VOICE_MAP_ID_DUNG_CUA_HAT = 43,
    VOICE_MAP_ID_DONG_CUA_HAT = 44,
    VOICE_MAP_ID_MO_CUA_LAT_VAO = 45,
    VOICE_MAP_ID_MO_CUA_LAT_SANG = 46,
    VOICE_MAP_ID_DUNG_CUA_LAT = 47,
    VOICE_MAP_ID_DONG_CUA_LAT = 48,
    VOICE_MAP_ID_MO_CUA_QUAY = 49,
    VOICE_MAP_ID_DUNG_CUA_QUAY = 50,
    VOICE_MAP_ID_DONG_CUA_QUAY = 51,
    VOICE_MAP_ID_MO_CUA_GO = 52,
    VOICE_MAP_ID_BAT_KINH_DIEN_HAI = 53,
    VOICE_MAP_ID_TAT_KINH_DIEN_HAI = 54,
    VOICE_MAP_ID_MO_CUA_SONG_SONG = 55,
    VOICE_MAP_ID_DUNG_CUA_SONG_SONG = 56,
    VOICE_MAP_ID_DONG_CUA_SONG_SONG = 57,
    VOICE_MAP_ID_MO_CUA_GAP = 58,
    VOICE_MAP_ID_DUNG_CUA_GAP = 59, 
    VOICE_MAP_ID_DONG_CUA_GAP = 60,
} voice_command;

typedef enum
{
    UNKNOWN_DEVICE = 0,
    TELEVISION = 1,
    FAN = 2,
    MAX_DEVICE
} type_device_ir_non_ac;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define NAME_VOICE_AUTO_DEFAULT "voice_au"
#define KEY_VOICE_AUTO_DEFAULT "default"

#define KEY_IR_POWER "KPOWER"
#define KEY_IR_MUTE "KMUTE"
#define KEY_IR_VOL_UP "KVOLUP"
#define KEY_IR_VOL_DOWN "KVOLDW"
#define KEY_IR_CH_UP "KCHUP"
#define KEY_IR_CH_DOWN "KCHDW"

#define KEY_IR_POWER_FAN "FPOWER"

/* Exported functions ------------------------------------------------------- */
void voiceAuto_init();
void voiceAuto_reportAllSetting();
void voiceAuto_checkRule(int16_t mapId);
bool voiceAuto_parseRule(cJSON* msg);
bool Flash_saveVoiceAutoDefault();
bool Flash_loadVoiceAutoDefault();

}

#endif /*__VOICE_AUTO_H*/