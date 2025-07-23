#pragma once
// Định nghĩa các phiên bản phần cứng mà Firmware hỗ trợ
// Bắt buộc phải DEFINE trước khi Sử dụng

#define OXII_SOCKET_M2_V1
// #define OXII_SWITCH_V4



#if defined(OXII_SOCKET_M2_V1)
#define HW_VERSION                  2
#define COMMON_VERSION              4009
#define DEFAULT_COMMON_VERSION      2004
#define DEFAULT_MAIN_VERSION        2004
#define DEFAULT_TOUCH_VERSION       1
#define DEFAULT_VOICE_VERSION       1
#define MODEL_NAME                  "SOCKET_VER_4"
#define MODEL_VER_NUMBER            15  
#elif defined(OXII_SWITCH_V4)
#define OXII_SUPPORT_VOICE          1
#define HW_VERSION                  4
#define COMMON_VERSION              4009
#define DEFAULT_COMMON_VERSION      2004
#define DEFAULT_MAIN_VERSION        2004
#define DEFAULT_TOUCH_VERSION       1
#define DEFAULT_VOICE_VERSION       1
#define MODEL_NAME                  "VOICE_TOUCH_VER_4"
#define MODEL_VER_NUMBER            14
#else
#error "Please define HW_VERSION"
#endif
