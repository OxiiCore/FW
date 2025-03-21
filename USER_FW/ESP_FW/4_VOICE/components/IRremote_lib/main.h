#ifndef MAIN_H_
#define MAIN_H_

#include "stdint.h"

#define USE_IR_REMOTE_FULL                       // Support all IR protocols from IRremoteESP8266

#define MESSZ                       1040  
// struct TasmotaGlobal_t {
// #ifdef MQTT_DATA_STRING
//   String mqtt_data;                         // Buffer filled by Response functions
// #else
//   char mqtt_data[MESSZ];                    // MQTT publish buffer
// #endif

// } TasmotaGlobal;

struct XDRVMAILBOX {
//   bool          grpflg;
//   bool          usridx;
//   uint16_t      command_code;
  uint32_t      index;
  uint32_t      data_len;
//   int32_t       payload;
//   char         *topic;
  char         *data;
  char         *command;
} XdrvMailbox;


#endif