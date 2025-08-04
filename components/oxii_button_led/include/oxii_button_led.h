#pragma once

/* Includes ------------------------------------------------------------------*/
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OXII_TAG_SWITCH_WRITE           "W_SWITCH"
#define OXII_TAG_SWITCH_READ            "BT_TOUCH"
#define OXII_TAG_SWITCH_LOCK            "lock_touch"
#define OXII_TAG_SWITCH_WAKEUP_MODE     "STATE_MODE"

typedef enum {
    OXII_BUTTON_ACTION_NONE = 0,
    OXII_BUTTON_ACTION_SWITCH,
    OXII_BUTTON_ACTION_HARD_RESET,
} oxii_button_action_t;

typedef enum {
    OXII_SWITCH_WAKEUP_MODE_OFF = 0,       // Luôn off
    OXII_SWITCH_WAKEUP_MODE_ON,            // Luôn on
    OXII_SWITCH_WAKEUP_MODE_RESTORE,       // Khôi phục trạng thái cũ
} oxii_switch_wakeup_mode_t;

typedef enum {
    OXII_LED_INDICATOR_OFF = 0,
    OXII_LED_INDICATOR_ONBOARD_NONE,        // Chưa onboard
    OXII_LED_INDICATOR_ONBOARDING,          // Đang onboard
    OXII_LED_INDICATOR_ONBOARD_DONE,        // Đã onboard
    OXII_LED_INDICATOR_HARD_RST_PREPARE,    // chế độ Hard reset, chờ onboard
    OXII_LED_INDICATOR_MESH_GATEWAY,        // Thiết bị là Gateway
    OXII_LED_INDICATOR_MESH_NODE,           // Thiết bị là Node
} oxii_led_indicator_t;

typedef struct {
    bool is_lock;
    oxii_button_action_t action;
    oxii_switch_wakeup_mode_t wakeup_mode;
    uint8_t button_id;      // Nút nhân nhiều nút tính từ LSB
    uint8_t button_state;   // Trạng thái của nút tính từ LSB
    uint8_t btn_id;
    uint8_t btn_state;
} oxii_button_command_t;

/* Exported functions ------------------------------------------------------- */
void oxii_button_led_init(void);

oxii_button_command_t oxii_button_led_get_command(void);

// Đồng bộ từng nút với giá trị on/off của nó
void oxii_button_led_set_command(uint8_t button_id, uint8_t button_state, bool is_action_switch);

// Đồng bộ nhiều nút cùng lúc (tối ưu cho voice control)
void oxii_button_led_set_command_combined(uint8_t button_id_mask, uint8_t button_state_mask, bool is_action_switch);

/** Công tắc V4
* Hiển thị cả 3 màu 1 lúc
* Thiết bị chưa được Onboard, vẫn sử dụng bật tắt bình thường.
* Khi nào onboard thành công chỉ còn màu đơn sắc.
*
* 🔴 Đỏ : Mất kết nối tới wifi
* 🟡 Vàng : Mất kết nối tới Internet (vẫn kết nối wifi bình thường)
* 🔵 Xanh dương : Chỉ thị thiết bị là Gateway
* 🟢 Cyan : Chỉ thị thiết bị là Node
*/
void oxii_button_led_set_led_indicator(oxii_led_indicator_t indicator);

void oxii_button_led_set_switch_state(uint8_t button_id, uint8_t button_state);
void oxii_button_led_lock(bool is_lock);
// Lấy trạng thái của công tắc
void oxii_button_led_get_switch_state(void);

uint8_t oxii_button_led_get_max_button(void);

#ifdef __cplusplus
}
#endif
