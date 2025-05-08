#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Name space and key name to set/get data from NVS --------------------------- */
#define OXII_DATABASE_NAME_SPACE_GENERAL  "DEVICE_GENARAL"
#define OXII_DATABASE_KEY_DEVICE_INFO     "InfoIdPassword"   // serial number, password
#define OXII_DATABASE_KEY_USER_ID         "userId"           // user id

/* Type define ---------------------------------------------------------------- */
typedef struct {
    char serial_number[32];
    char password[32];
} oxii_device_info_t;

/**
 * @brief Khởi tạo hệ thống database sử dụng NVS (Non-Volatile Storage)
 * 
 * Hàm này sẽ khởi tạo NVS flash và chuẩn bị cho việc lưu trữ dữ liệu.
 * Cần được gọi một lần duy nhất khi khởi động hệ thống.
 */
void oxii_database_init(void);

/**
 * @brief Đọc dữ liệu từ database theo namespace và key
 * 
 * Hàm này sẽ đọc dữ liệu từ NVS flash dựa trên namespace và key được cung cấp.
 * Dữ liệu sẽ được đọc vào buffer được cung cấp.
 * 
 * @param name_space Tên namespace trong NVS flash để đọc dữ liệu
 * @param key Khóa để xác định dữ liệu cần đọc trong namespace
 * @param data Buffer để lưu dữ liệu đọc được
 */
void oxii_database_read(const char* name_space, const char* key, void* data);

oxii_device_info_t oxii_database_read_device_info(void);
uint16_t oxii_database_read_user_id(void);

#ifdef __cplusplus
}
#endif 