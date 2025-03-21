/**
 ******************************************************************************
 * @file    scenario.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __SCENARIO_H
#define __SCENARIO_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    STATE_1 = 1,
    STATE_2 = 2,
    STATE_3 = 3,
    STATE_4 = 4,
    STATE_5 = 5,
    STATE_6 = 6,
    MAX_STATE_EW,
} stateSwitchEuroWindow;

typedef enum
{
    CUA_SO_HAT = 0,
    CUA_SO_LAT = 1,
    CUA_SO_QUAY = 2,
    CUA_GO = 3,
    KINH_DIEN = 4,
    CUA_SONG_SONG = 5,
    CUA_GAP = 6,
    CAM_BIEN = 7,
    MAX_SETTING_EW,
} nameSwitchEuroWindow;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define ADR_GATEWAY             0x0030

#define ADR_CUA_SO_HAT          0x0300
#define ADR_CUA_SO_LAT          0x0302
#define ADR_CUA_SO_QUAY         0x0304
#define ADR_CUA_GO              0x0306
#define ADR_KINH_DIEN           0x0308
#define ADR_CUA_SONG_SONG       0x030A
#define ADR_CUA_GAP             0x030C
#define ADR_CAM_BIEN            0x030E

#define ADR_BEGIN_SW_EW         ADR_CUA_SO_HAT

/* Exported functions ------------------------------------------------------- */
void Scenario_checkStateSensorDetect();
void Scenario_processVoiceCommand(int16_t mapId);
void Scenario_initialize();
void Scenario_sendCommandManualAll(uint8_t state);

#ifdef __cplusplus
}
#endif

#endif /*__SCENARIO_H*/
