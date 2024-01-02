#ifndef HLW8012_H_
#define HLW8012_H_

#include "stdint.h"
extern "C" {

uint32_t hlw8012_getEnergy_Ws(uint32_t _pulse_count);
bool hlw8012_correctPowerMutiplier(uint32_t currentEnergy, uint32_t refEnergy);
bool hlw8012_setPowerMultiplierPercent(double percent);
uint32_t hlw8012_getPowerMutiplier();
}
#endif