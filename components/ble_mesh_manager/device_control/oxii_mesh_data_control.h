#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Báo cáo node alive cho Gateway, data kèm theo role của thiết bị
void oxii_mesh_system_cmd_report_alive(uint16_t addr, uint8_t role);

// Node gửi yêu cầu timestamp cho Gateway
void oxii_mesh_system_cmd_get_timestamp(uint16_t addr);

// Getway gửi Node
void oxii_mesh_system_cmd_set_timestamp(uint16_t addr, uint32_t timestamp);

#ifdef __cplusplus
}
#endif /* __cplusplus */
