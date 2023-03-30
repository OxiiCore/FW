#ifndef _IRDECODE_H_
#define _IRDECODE_H_
#include "irRemoteLib.h"
extern "C" {

typedef enum
{
    IR_DECODE_ID_1 = 0,
    IR_DECODE_ID_2,
    IR_DECODE_ID_3,
    IR_DECODE_ID_4,
    IR_DECODE_ID_ON_ALL,
    IR_DECODE_ID_OFF_ALL,
    IR_DECODE_ID_MAX
} ir_decode_id_t;

void irDecode_Init();
bool irDecode_checkMatchData(irDecodeData_t decode);
void irDecode_setDecode(irDecodeData_t decode, ir_decode_id_t id);
const char* convertDecodeTypeToString(uint8_t decodeType);

}
#endif
