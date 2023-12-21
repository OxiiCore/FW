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

#if ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_4_NUT))
    #define NUM_CMD_ARRAY_VOICE 4
#elif ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_1_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_1_NUT))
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
    BAT_DEN = 3,
    TAT_DEN,
    BAT_TIVI = 5,
    TAT_TIVI,
    BAT_DIEU_HOA = 7,
    TAT_DIEU_HOA,
    // SUOI_AM,
    // LAM_MAT,
    BAT_QUAT = 11,
    TAT_QUAT,
    TANG_AM_LUONG = 19,
    GIAM_AM_LUONG,
    BAT_TIENG = 21,
    TAT_TIENG,
    TANG_NHIET_DO = 23,
    GIAM_NHIET_DO,
    // BAT_MANG,
    // TAT_MANG
} voice_cmd_ir;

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
void voiceAuto_checkRule(int16_t mapId);
bool voiceAuto_parseRule(cJSON* msg);
bool Flash_saveVoiceAutoDefault();
bool Flash_loadVoiceAutoDefault();

}

#endif /*__VOICE_AUTO_H*/