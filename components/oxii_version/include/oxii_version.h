#pragma once
// Định nghĩa các phiên bản phần cứng mà Firmware hỗ trợ
// Bắt buộc phải DEFINE trước khi Sử dụng

// #define OXII_SOCKET_M2_V1
#define OXII_SWITCH_V4



#if defined(OXII_SOCKET_M2_V1)
#define HW_VERSION          2
#define COMMON_VERSION      4000 
#elif defined(OXII_SWITCH_V4)
#define OXII_SUPPORT_VOICE  1
#define HW_VERSION          4
#define COMMON_VERSION      4000
#else
#error "Please define HW_VERSION"
#endif
