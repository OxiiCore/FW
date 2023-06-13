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
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
uint32_t hlw8012_getEnergy_Ws(uint32_t _pulse_count);
bool hlw8012_correctPowerMutiplier(uint32_t currentEnergy, uint32_t refEnergy);
bool hlw8012_setPowerMultiplierPercent(double percent);
uint32_t hlw8012_getPowerMutiplier();
void hlw8012_setPowerThreshold(uint8_t state, uint32_t ws);
void hlw8012_reportInfoThreshold(uint8_t state, uint32_t pulse);

}

#endif /*__HLW8012_H*/