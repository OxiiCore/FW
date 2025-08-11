#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Bật / tắt theo label
// Enum này sẽ không định nghĩa mà chỉ được ghi ra để
// cho dev dễ hiểu, bởi vì sẽ bổ sung thêm nhãn mới
// typedef enum {
//     CTRL_LABEL_NONE         = 0,     
//     CTRL_LIGHT_LABEL        = 1,     // Đèn
//     CTRL_TELEVISION_LABEL   = 2,     // Tivi
//     CTRL_CONDITIONER_LABEL  = 3,     // Điều hòa
//     CTRL_FAN_LABEL          = 4,     // Quạt
//     HOT_COLD_SHOWER_LABEL   = 5,     // Nước nóng lạnh
// } oxii_tid_ctrl_label_t;

// Gửi điều khiển đèn tới 1 node con
void oxii_mesh_tid_control_onoff_set(uint16_t addr, uint8_t id, uint8_t state);

// Gửi tất cả các switch ON; địa chỉ là 0xFF hoặc Group con
void oxii_mesh_tid_control_onoff_on_off_all(uint8_t tid, uint16_t addr);

// Khi người dùng bấm thì gửi SYNC tới gateway
void oxii_mesh_tid_control_onoff_sync(uint16_t addr, uint8_t id, uint8_t state);

// Gửi lệnh bật/tắt theo nhãn tới tất cả các node trong mạng
void oxii_mesh_tid_control_onoff_label_sync(uint16_t addr, uint8_t label, uint8_t state);

// Gửi lệnh cài đặt bật/tắt theo nhãn 
void oxii_mesh_tid_control_onoff_label_set(uint16_t addr, uint8_t label, uint8_t btn_id);

// Gửi lệnh bật/tắt theo group
void oxii_mesh_tid_control_onoff_group_sync(uint16_t addr, uint16_t group, uint8_t state);

// Gửi lệnh cài đặt bật tắt theo group
void oxii_mesh_tid_control_onoff_group_set(uint16_t addr, uint16_t group, uint8_t act, uint8_t* lid);

// Gửi lệnh cài đặt bật tắt theo liên kết đa thiết bị
void oxii_mesh_tid_control_onoff_group_set_linked_device(uint16_t addr, uint16_t group, uint8_t act, uint8_t* lid);

// Gửi lệnh Wifi Wakeup tới node
void oxii_mesh_tid_control_wifi_wakeup(uint16_t addr, uint8_t wifi_wakeup);

// Gửi lệnh IR SEND tới node
void oxii_mesh_tid_control_ir_send(uint16_t addr, uint8_t protocol, uint32_t data, uint8_t bits, uint8_t repeat);

// Gửi lệnh IR HVAC tới node
void oxii_mesh_tid_control_ir_hvac(uint16_t addr, uint8_t vendor, uint8_t power, uint8_t mode, uint8_t temp, uint8_t fan_speed, uint8_t swing_h, uint8_t swing_v);

#ifdef __cplusplus
}
#endif /* __cplusplus */
