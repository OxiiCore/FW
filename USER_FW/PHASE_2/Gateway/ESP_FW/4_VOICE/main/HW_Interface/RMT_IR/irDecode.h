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
// typedef enum
// {
//     IR_DECODE_ID_1 = 0,
//     IR_DECODE_ID_2,
//     IR_DECODE_ID_3,
//     IR_DECODE_ID_4,
//     IR_DECODE_ID_ON_ALL,
//     IR_DECODE_ID_OFF_ALL,
//     IR_DECODE_ID_MAX
// } ir_decode_id_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
// void irDecode_Init();
// bool irDecode_checkMatchData(irDecodeData_t decode);
// void irDecode_setDecode(irDecodeData_t decode, ir_decode_id_t id);
const char* convertDecodeTypeToString(uint8_t decodeType);

}

#endif /*__IR_DECODE_H*/
