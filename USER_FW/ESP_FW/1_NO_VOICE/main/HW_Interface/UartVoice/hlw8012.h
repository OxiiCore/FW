/**
 ******************************************************************************
 * @file    hlw8012.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __HLW8012_H
#define __HLW8012_H

/* Includes ------------------------------------------------------------------*/
#include "stdint.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
typedef struct
{
    uint8_t state_active = 1;
    uint32_t threshold_detect = 25;
} info_pwrThreshold;

typedef struct
{
    uint8_t state = 0;
    uint32_t value = 0;
} threshold_current;

typedef enum
{
    INACTIVE = 0,
    ACTIVE,
    SET_AUTO,
    SET_MANUAL
} stateSetPwrThreshold;

typedef struct
{
    char time[20] = "none";
    uint32_t power = 0;
} jobPowerDaily;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define TIME_OUT_SET_THRESHOLD 30000

#define MAX_POWER_DAILY_HOUR 12
#define MAX_POWER_DAILY_DAY 15

/* Exported functions ------------------------------------------------------- */
uint32_t hlw8012_getEnergy_Ws(uint32_t _pulse_count);
bool hlw8012_correctPowerMutiplier(uint32_t currentEnergy, uint32_t refEnergy);
bool hlw8012_setPowerMultiplierPercent(double percent);
uint32_t hlw8012_getPowerMutiplier();
void hlw8012_setPowerThreshold(uint8_t state, uint32_t threshold);
void hlw8012_processInfoThreshold(uint8_t state, uint32_t pulse);
void hlw8012_reportSetPowerThreshold();
void hlw8012_reportInfoThreshold();
void hlw8012_reportModeThreshold(char* info);
void hlw8012_calculatePowerThreshold(uint32_t pulse);
void FlashHandler_hlw8012EraseOldDataPowerDay();
void FlashHandler_hlw8012FlashInit();

}

#endif /*__HLW8012_H*/