/**
 ******************************************************************************
 * @file    IRSender.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*
    Class to send IR signals using the Arduino PWM
*/

#ifndef __IR_SENDER_H
#define __IR_SENDER_H

/* Includes ------------------------------------------------------------------*/
#include "rmtDriver.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
typedef struct
{
  uint16_t* buf; /*driver RMT dang su dung chung RAM 512x32 (64x8 block 32bit) bit cho ca receive va send. toi da duoc 1024 xung*/
  uint16_t len;
} raw_pul_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define MAX_PULSE_U16_LEN_BUFFER 1000 
#define SPACE_END_US            0x7fff

/* Exported functions ------------------------------------------------------- */
void IRSender_sendIRbyte(uint8_t sendByte, int bitMarkLength, int zeroSpaceLength, int oneSpaceLength);
uint8_t IRSender_bitReverse(uint8_t x);
void IRSender_addByteToTemplateUs(uint16_t* template_offset, uint8_t byte, int bitMarkLength, int zeroSpaceLength, int oneSpaceLength);
void IRSender_sendRaw(uint16_t* buf, uint16_t len, uint32_t hz);

}

#endif /*__IR_SENDER_H*/
