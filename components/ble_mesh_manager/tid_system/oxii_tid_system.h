#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/***************************************************************
 *                      DÀNH CHO GATEWAY
 * ************************************************************/
// Gửi timestamp tới cho node
void oxii_mesh_tid_system_set_timestamp(uint16_t addr, uint32_t timestamp);

// Gửi xác nhận đã nhận được dữ liệu từ node
void oxii_mesh_tid_system_confirm_ack(uint16_t addr, uint8_t tid);

// Gửi cronjob từ server cho node
void oxii_mesh_tid_system_send_cronjob(uint16_t addr, uint8_t *buffer, uint8_t len);

/***************************************************************
 *                      DÀNH CHO NODE
 * ************************************************************/
// Gửi định kỳ từ node tới gateway; gói tin alive chứa trạng thái nút nhấn
// Định dạng 4 byte MSB là switch_id, LSB là switch_state
void oxii_mesh_tid_system_report_alive(uint16_t addr, uint8_t role, uint8_t button_state);

// Yêu cầu lấy timestamp từ gateway
void oxii_mesh_tid_system_get_timestamp(uint16_t addr);

// Gửi thông tin thiết bị tới gateway - dữ liệu được NÉN
void oxii_mesh_tid_system_sync_device_info(uint16_t addr, uint8_t *buffer, uint8_t len);

#ifdef __cplusplus
}
#endif /* __cplusplus */
