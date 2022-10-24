/**
 ******************************************************************************
 * @file    util.c
 * @author  Makipos Co.,LTD.
 * @version 1.0
 * @date    Jan 26, 2021
 * @brief
 * @history
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "utils.h"
#include "stdbool.h"
/*******************************************************************************
 * Definitions
 ******************************************************************************/

 /*******************************************************************************
 * Variables
 ******************************************************************************/
extern uint32_t g_sysTime;
/*******************************************************************************
 * Prototypes
 ******************************************************************************/

/*******************************************************************************
 * Code
 ******************************************************************************/

uint32_t util_elapsedTime(uint32_t newTime,uint32_t oldTime)
{
	if(newTime >= oldTime)
	{
		return (newTime - oldTime);
	}else
	{
		return (newTime + (0xffffffff - oldTime +1));
	}
}

bool util_timeIsAfter(uint32_t newTime,uint32_t oldTime)
{
	return (util_elapsedTime(newTime , oldTime) < 100000)? true:false;
}

uint8_t util_CalculateChecksum(uint8_t *buf, uint32_t len)
{
	uint8_t chk = 0;
	uint32_t i = 0;
	for (i = 0; i < len; i++) {
		chk ^= buf[i];
	}
	return chk;
}

void util_softDelay(uint32_t ms)
{
	uint32_t lastTime = g_sysTime;
	while(util_elapsedTime(g_sysTime, lastTime)<ms);
}

uint8_t tools_decodeCheckSum(uint8_t high, uint8_t low){
	if (high > 0x40)
		high = high - 0x37;
	else
		high = high - 0x30;
	if (low > 0x40)
		low = low - 0x37;
	else
		low = low - 0x30;
	return ((high << 4) + low); // ket qua tra ve khac voi return (high <<4+low)
}
void tools_encodeCheckSum(uint8_t checksum, char *high, char *low){

	*high = (checksum & 0xF0) >> 4;
	*low = checksum & 0x0F;
	if ( *high < 0x0A)
		*high = *high + 0x30;
	else
		*high = *high + 0x37;
	if ( *low < 0x0A)
		*low = *low + 0x30;
	else
		*low = *low + 0x37;

}

float util_interpolate(float y1, float x1, float y2, float x2, float x)
{
	if(x2 == x1) return 0;
	return ((y2- y1)*(x - x1)/(x2 - x1) + y1); //return y
}
/***********************************************/
