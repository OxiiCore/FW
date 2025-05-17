#pragma once

#include <stdint.h>
#include <string.h>

// Hiện tại định nghĩa FW như sau

// #define HW_VERSION          "4"
// #define COMMON_VERSION      "3095"      
// #define FW_VERSION          "2095"
// #define MCU_FW_VERSION      "10"
// #define MCU2_FW_VERSION     "10"

#define HW_VERSION          "3"
#define COMMON_VERSION      "3053"      
#define FW_VERSION          "2053"
#define MCU_FW_VERSION      "6"
#define MCU2_FW_VERSION     "6"

// Lấy kích thước của 1 mảng
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))