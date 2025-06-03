#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Gửi yêu cầu tới Gateway gỡ địa chỉ ra khỏi mạng
// Khi hard_reset sẽ gửi gói tin này
void oxii_mesh_tid_mesh_remove_addr(uint16_t addr);

// Server gửi mã CMD xuống cho 1 node nào đó; 
// Gateway phát theo địa chỉ
// Node phải gửi xác nhận lại đã nhận được
void oxii_mesh_tid_mesh_send_cmd_from_mqtt(uint16_t addr, uint8_t tid, uint8_t *buffer, uint8_t length);

#ifdef __cplusplus
}
#endif /* __cplusplus */
