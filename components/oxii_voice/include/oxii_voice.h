#pragma once

#include <string.h>
#include <stdint.h>
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VOICE_RES_PIN       GPIO_NUM_21
#define VOICE_MD_PIN        GPIO_NUM_19

// Enum cho các MapID của voice command
typedef enum {
    VOICE_MAP_ID_TRIGGER = -1,  // trigger: ô xi, ô xy...
    
    VOICE_MAP_ID_CHUC_NGU_NGON = 1,
    VOICE_MAP_ID_CHAO_BUOI_SANG = 2,
    VOICE_MAP_ID_BAT_DEN = 3,
    VOICE_MAP_ID_TAT_DEN = 4,
    VOICE_MAP_ID_BAT_TIVI = 5,
    VOICE_MAP_ID_TAT_TIVI = 6,
    VOICE_MAP_ID_BAT_DIEU_HOA = 7,
    VOICE_MAP_ID_TAT_DIEU_HOA = 8,
    VOICE_MAP_ID_BAT_QUAT = 11,
    VOICE_MAP_ID_TAT_QUAT = 12,
    VOICE_MAP_ID_BAT_NONG_LANH = 13,
    VOICE_MAP_ID_TAT_NONG_LANH = 14,
    VOICE_MAP_ID_TANG_AM_LUONG = 19,
    VOICE_MAP_ID_GIAM_AM_LUONG = 20,
    VOICE_MAP_ID_BAT_TIENG = 21,
    VOICE_MAP_ID_TAT_TIENG = 22,
    VOICE_MAP_ID_TANG_NHIET_DO = 23,
    VOICE_MAP_ID_GIAM_NHIET_DO = 24,
} voice_map_id_t;

// Struct đơn giản để lưu voice command data
typedef struct {
    bool is_valid;          // Có phải là voice command hợp lệ không
    char command_text[128]; // Text lệnh (vd: "ô si", "bật đèn")
    int16_t score;          // Score của lệnh nhận dạng
    int16_t sg_diff;        // SG_Diff
    uint16_t energy;        // Energy
    voice_map_id_t map_id;  // MapID của lệnh
    uint32_t timestamp;     // Timestamp khi nhận được
} oxii_voice_command_t;

void oxii_voice_init(void);
void oxii_voice_get_ra_info(void);
void oxii_voice_send_data(char *data, size_t len);

// Hàm parse dữ liệu voice command
bool oxii_voice_parse_command(const char *data, oxii_voice_command_t *cmd);

// Hàm lấy voice command đã parse (non-blocking)
bool oxii_voice_get_command(oxii_voice_command_t *cmd, uint32_t timeout_ms);

// Hàm đồng bộ button labels
void oxii_voice_sync_button_labels(uint8_t *btn_labels);

// Hàm tìm button theo label từ cache
void oxii_voice_find_button_by_label(uint8_t target_label, uint8_t *array);

// Hàm khởi tạo pin
void oxii_voice_pin_init(void);

// Hàm khởi tạo pin
void oxii_voice_pin_deinit(void);

// Hàm vào chế độ boot
void oxii_voice_boot_mode_entry(void);

// Hàm thoát chế độ boot
void oxii_mcu_voice_boot_mode_release(bool status);

// Hàm xóa dữ liệu UART
void oxii_voice_uart_flush_input(void);

// Hàm đồng bộ
bool oxii_voice_synchonous(void);

// Hàm hỏi thông tin
bool oxii_voice_inquiry(void);

// Hàm thay đổi baud rate
bool oxii_voice_change_baud(uint32_t baud);

// Hàm thay đổi baud rate
void oxii_voice_change_to(uint32_t baud, bool status);

// Hàm lấy signature
bool oxii_voice_get_signature(void);

// Hàm lấy area info
bool oxii_voice_get_area_info(void);

// Hàm xóa command
bool oxii_voice_erase_command(void);

// Hàm kiểm tra dữ liệu
bool oxii_voice_check_data(void);

// Hàm gửi command
bool oxii_voice_command_send_data(void);



// Hàm thoát chế độ boot
void oxii_voice_boot_mode_release(bool status);

uint8_t oxii_voice_checksum(uint8_t* buf, uint16_t length);

#ifdef __cplusplus
}
#endif
