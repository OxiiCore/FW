// components/oxii_ir_remote/include/oxii_ir_remote.h
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "driver/gpio.h"
#include "esp_err.h"
// Tránh kéo cả MQTT/Event vào TU C++ của IR. Tách struct AC cmd ra file nhỏ.
#include "oxii_ir_types.h"  // contains oxii_ir_ac_cmd_t

#ifdef __cplusplus
extern "C" {
#endif

// Cấu hình pin IR
#define OXII_IR_SEND_PIN        GPIO_NUM_12

// Loại dữ liệu IR
typedef enum {
    OXII_IR_DATA_TYPE_CODE = 0,     // Simple code (32/64-bit)
    OXII_IR_DATA_TYPE_RAW,          // Raw byte array
    OXII_IR_DATA_TYPE_HEX_STRING    // Hex string
} oxii_ir_data_type_t;

// Cấu trúc IR command universal
typedef struct {
    char protocol[16];              // "NEC", "Samsung", "Fujitsu", "LG", etc.
    oxii_ir_data_type_t data_type;  // Loại dữ liệu
    
    union {
        struct {
            uint64_t code;          // IR code cho simple protocols
            uint16_t bits;          // Số bit (8-64)
        } simple;
        
        struct {
            uint8_t *data;          // Raw data cho AC protocols
            uint16_t length;        // Độ dài data
        } raw;
        
        struct {
            char *hex_string;       // Hex string (ví dụ: "1463001010FE09308001")
        } hex;
    };
    
    uint16_t repeat;                // Số lần lặp lại (default = 0)
} oxii_ir_command_t;

// ===== CORE API - Hỗ trợ tất cả hãng =====

// Khởi tạo IR
void oxii_ir_remote_init(void);

// API chính - gửi bất kỳ IR command nào
esp_err_t oxii_ir_remote_send(const oxii_ir_command_t *cmd);

// ===== HELPER FUNCTIONS =====

// Tạo command từ simple code
esp_err_t oxii_ir_create_simple_command(const char *protocol, uint64_t code, 
                                        uint16_t bits, oxii_ir_command_t *cmd);

// Tạo command từ raw data  
esp_err_t oxii_ir_create_raw_command(const char *protocol, const uint8_t *data, 
                                     uint16_t length, oxii_ir_command_t *cmd);

// Tạo command từ hex string
esp_err_t oxii_ir_create_hex_command(const char *protocol, const char *hex_string, 
                                     oxii_ir_command_t *cmd);

// Free memory của command (nếu cần)
void oxii_ir_free_command(oxii_ir_command_t *cmd);

// ===== QUICK SEND FUNCTIONS (cho convenience) =====

// Gửi simple code nhanh
esp_err_t oxii_ir_send_code(const char *protocol, uint64_t code, uint16_t bits);

// Gửi raw data nhanh  
esp_err_t oxii_ir_send_raw(const char *protocol, const uint8_t *data, uint16_t length);

// Gửi hex string nhanh
esp_err_t oxii_ir_send_hex(const char *protocol, const char *hex_string);

// Bridge IRac: gửi điều hòa theo chuẩn stdAc qua IRremoteESP8266 (C API)
esp_err_t oxii_ir_ac_send_std(const oxii_ir_ac_cmd_t* cmd);

// Lưu/đọc lệnh AC gần nhất (để VOICE dùng lại cùng vendor/mode/temp/fan)
void oxii_ir_set_last_ac_cmd(const oxii_ir_ac_cmd_t* cmd);
bool oxii_ir_get_last_ac_cmd(oxii_ir_ac_cmd_t* out_cmd);

#ifdef __cplusplus
}
#endif