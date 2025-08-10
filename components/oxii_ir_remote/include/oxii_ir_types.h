#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Tối thiểu struct dùng cho IR AC để dùng trong IR bridge C++ mà không kéo theo esp_event
#ifndef OXII_IR_AC_CMD_T_DEFINED
#define OXII_IR_AC_CMD_T_DEFINED 1
typedef struct {
    char vendor[16];      // Vendor name: "DAIKIN", "SAMSUNG", etc.
    char power[16];       // "On" / "Off"
    char mode[16];        // "Cool", "Heat", "Dry", "Fan", "Auto"
    char temp[16];        // "24"
    char fan_speed[16];   // "Low", "Medium", "High", "Auto"
    char swing_h[16];     // "Off", "On"
    char swing_v[16];     // "Off", "On"
} oxii_ir_ac_cmd_t;
#endif

#ifdef __cplusplus
}
#endif


