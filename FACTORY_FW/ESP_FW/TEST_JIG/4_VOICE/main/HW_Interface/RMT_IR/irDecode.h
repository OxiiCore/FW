/**
 ******************************************************************************
 * @file    irDecode.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __IR_DECODE_H
#define __IR_DECODE_H

/* Includes ------------------------------------------------------------------*/
#include "irRemoteLib.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
const char* convertDecodeTypeToString(uint8_t decodeType);

}

#endif /*__IR_DECODE_H*/
