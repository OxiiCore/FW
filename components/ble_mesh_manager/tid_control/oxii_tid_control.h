#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Gửi điều khiển đèn tới 1 node con
void oxii_mesh_tid_control_onoff_set(uint16_t addr, uint8_t id, uint8_t state);

// Gửi tất cả các switch ON; địa chỉ là 0xFF hoặc Group con
void oxii_mesh_tid_control_onoff_on_all(uint16_t addr);

// Gửi tất cả các switch OFF; địa chỉ là 0xFF hoặc Group con
void oxii_mesh_tid_control_onoff_off_all(uint16_t addr);

// Khi người dùng bấm thì gửi SYNC tới gateway
void oxii_mesh_tid_control_onoff_sync(uint16_t addr, uint8_t id, uint8_t state);


void oxii_mesh_tid_control_onoff_sync_to_mobile(uint16_t addr, uint8_t id, uint8_t state);

#ifdef __cplusplus
}
#endif /* __cplusplus */
