#ifndef IR_REMOTE_LIB_H
#define IR_REMOTE_LIB_H
#include "stdint.h"
#include "cJSON.h"
#include "IRrecv.h"
#include "IRutils.h"
typedef void (*irRemoteLib_FuncHardwareIrSend)(uint16_t*, uint16_t, uint32_t);
typedef struct 
{
    decode_type_t decode_type;  // NEC, SONY, RC5, UNKNOWN
  // value, address, & command are all mutually exclusive with state.
  // i.e. They MUST NOT be used at the same time as state, so we can use a union
  // structure to save us a handful of valuable bytes of memory.
  union {
    struct {
      uint64_t value;    // Decoded value
      uint32_t address;  // Decoded device address.
      uint32_t command;  // Decoded command.
    };
    uint8_t state[kStateSizeMax];  // Multi-byte results.
  };
  uint16_t bits;              // Number of bits in decoded value
  bool repeat;  // Is the result a repeat code?
  bool isEnable;
} irDecodeData_t;
void irRemoteLib_registerFuncHardwareIrSend(irRemoteLib_FuncHardwareIrSend func);
int irRemoteLib_test();
int irRemoteLib_controlIrSend(cJSON* irData);
int irRemoteLib_controlIrHvac(cJSON* irData);
void irRemoteLib_initFuncReceive();
irDecodeData_t irRemoteLib_decodeTest(uint16_t* rawbuf, uint16_t rawlen);
#endif