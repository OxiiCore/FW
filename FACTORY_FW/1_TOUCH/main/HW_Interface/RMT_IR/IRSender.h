/*
    Class to send IR signals using the Arduino PWM
*/
#ifndef IRSender_h
#define IRSender_h
#include "rmtDriver.h"



extern "C" {
#define MAX_PULSE_U16_LEN_BUFFER 1000 

typedef struct
{
  uint16_t* buf; /*driver RMT dang su dung chung RAM 512x32 (64x8 block 32bit) bit cho ca receive va send. toi da duoc 1024 xung*/
  uint16_t len;
} raw_pul_t;






#define SPACE_END_US            0x7fff

void IRSender_sendIRbyte(uint8_t sendByte, int bitMarkLength, int zeroSpaceLength, int oneSpaceLength);
uint8_t IRSender_bitReverse(uint8_t x);
void IRSender_addByteToTemplateUs(uint16_t* template_offset, uint8_t byte, int bitMarkLength, int zeroSpaceLength, int oneSpaceLength);
void IRSender_sendRaw(uint16_t* buf, uint16_t len, uint32_t hz);
}

#endif
