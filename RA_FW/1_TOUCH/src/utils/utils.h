/**
 ******************************************************************************
 * @file    util.h
 * @author  Makipos Co.,LTD.
 * @version 1.0
 * @date    Jan 26, 2021
 * @brief
 * @history
 ******************************************************************************/


#ifndef APPS_UTILITIES_UTIL_H_
#define APPS_UTILITIES_UTIL_H_

/* Includes ------------------------------------------------------------------*/
#include "stdint.h"
#include "stdbool.h"
/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
uint32_t util_elapsedTime(uint32_t newTime,uint32_t oldTime);
bool util_timeIsAfter(uint32_t newTime,uint32_t oldTime);
uint8_t util_CalculateChecksum(uint8_t *buf, uint32_t len);
int util_mySoftwareReset(void);
void util_softDelay(uint32_t ms);
float util_interpolate(float y1, float x1, float y2, float x2, float x);
#endif /* APPS_UTILITIES_UTIL_H_ */
