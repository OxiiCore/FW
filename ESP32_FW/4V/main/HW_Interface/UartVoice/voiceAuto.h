#ifndef VOICE_AUTO_H
#define VOICE_AUTO_H
#include "stdbool.h"
#include "stdint.h"
#include "cJSON.h"

extern "C" {
#define MAX_VOICE_LOCAL_ID 4
#define MAX_NUM_CMD_VOICE_FOR_ONE_LOCAL_ID 20
#define NAME_VOICE_AUTO_DEFAULT "voice_au"
#define KEY_VOICE_AUTO_DEFAULT "default"

#define KEY_IR_POWER "KPOWER"
#define KEY_IR_MUTE "KMUTE"
#define KEY_IR_VOL_UP "KVOLUP"
#define KEY_IR_VOL_DOWN "KVOLDW"
#define KEY_IR_CH_UP "KCHUP"
#define KEY_IR_CH_DOWN "KCHDW"

typedef struct 
{
    uint8_t numMapIdState_0;
    uint8_t numMapIdState_1;
    int16_t mapIdList[2][MAX_NUM_CMD_VOICE_FOR_ONE_LOCAL_ID];  //2 state
} oneRuleOfLocalId_t;

typedef struct 
{
    oneRuleOfLocalId_t ruleList[MAX_VOICE_LOCAL_ID];
} voiceAutoRule_t;

enum
{
    BAT_DEN = 3,
    TAT_DEN,
    BAT_TIVI,
    TAT_TIVI,
    BAT_DIEU_HOA,
    TAT_DIEU_HOA,
    SUOI_AM,
    LAM_MAT,
    TANG_AM_LUONG = 19,
    GIAM_AM_LUONG,
    BAT_TIENG,
    TAT_TIENG,
    TANG_NHIET_DO,
    GIAM_NHIET_DO,
    BAT_MANG,
    TAT_MANG
};

void voiceAuto_init();
void voiceAuto_checkRule(int16_t mapId);
bool voiceAuto_parseRule(cJSON* msg);
bool Flash_saveVoiceAutoDefault();
void Flash_loadVoiceAutoDefault();

}
#endif