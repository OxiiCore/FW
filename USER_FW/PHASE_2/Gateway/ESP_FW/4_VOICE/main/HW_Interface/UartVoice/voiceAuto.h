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
    // BAT_DEN = 3,
    // TAT_DEN,
    // BAT_TIVI = 5,
    // TAT_TIVI,
    // BAT_DIEU_HOA = 7,
    // TAT_DIEU_HOA,
    // // SUOI_AM = 9,
    // // LAM_MAT,
    // BAT_QUAT = 11,
    // TAT_QUAT,
    // TANG_AM_LUONG = 19,
    // GIAM_AM_LUONG,
    // BAT_TIENG = 21,
    // TAT_TIENG,
    // TANG_NHIET_DO = 23,
    // GIAM_NHIET_DO,
    // // BAT_MANG = 25,
    // // TAT_MANG,
    // BAT_KICH_BAN_MOT = 25,
    // BAT_KICH_BAN_HAI = 26,
    // BAT_KICH_BAN = 27,
    // TAT_KICH_BAN,
    // MO_KINH_DIEN = 29,
    // DONG_KINH_DIEN,
    // MO_CUA_TRUOT_DOC = 31,
    // DONG_CUA_TRUOT_DOC,
    // MO_CUA_TRUOT_NGANG = 33,
    // DONG_CUA_TRUOT_NGANG,
    // MO_CUA_HAT = 35,
    // DONG_CUA_HAT,
    // MO_REM = 37,
    // DONG_REM,
    // MO_TAT_CA = 39,
    // DONG_TAT_CA,
    MO_TAT_CA_CUA_RA =1,
    DONG_TAT_CA_CUA_VAO,
    MO_CUA_HAT_LEN_TREN = 3,
    MO_CUA_HAT_RA_NGOAI,
    DONG_CUA_HAT_VAO = 5,
    MO_CUA_LAT_VAO_TRONG ,
    MO_CUA_LAT_SANG_NGANG = 7,
    DONG_CUA_LAT_VAO,
    MO_CUA_BAN_LE_RA = 9,
    DONG_CUA_BAN_LE_VAO,
    BAT_KINH_DIEN_MOT_LEN = 11,
    TAT_KINH_DIEN_MOT_DI,
    BAT_KINH_DIEN_HAI_LEN = 13,
    TAT_KINH_DIEN_HAI_DI,
    BAT_TAT_CA_KINH_DIEN = 15,
    TAT_TAT_CA_KINH_DIEN,
    MO_CUA_TRUOT_NGANG_RA = 17,
    DONG_CUA_TRUOT_NGANG_VAO, 
    MO_CUA_MAI_RA = 19,
    DONG_CUA_MAI_VAO,

    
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