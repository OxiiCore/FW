#pragma once

#include <stdint.h>
#include <string.h>

#define FW_VERSION_MAJOR 4
#define FW_VERSION_MINOR 0
#define FW_VERSION_PATCH 0

// Chuyển số thành chuỗi và ghép lại
#define _STR(x) #x
#define STR(x) _STR(x)

// Tạo chuỗi phiên bản "MAJOR.MINOR.PATCH"
#define FW_VERSION_STRING STR(FW_VERSION_MAJOR) "." STR(FW_VERSION_MINOR) "." STR(FW_VERSION_PATCH)

// Lấy kích thước của 1 mảng
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))