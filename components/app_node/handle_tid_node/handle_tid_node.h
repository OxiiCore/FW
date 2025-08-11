#pragma once

#include <stdint.h>
#include "oxii_app_node.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*node_tid_handler_t)(ble_mesh_tx_rx_msg_t *msg);

// Khai báo các hàm xử lý TID cho node
void node_handle_onoff_set(ble_mesh_tx_rx_msg_t *msg);
void node_handle_timestamp_set(ble_mesh_tx_rx_msg_t *msg);
void node_handle_device_info(ble_mesh_tx_rx_msg_t *msg);
void node_handle_cronjob_set(ble_mesh_tx_rx_msg_t *msg);
void node_handle_onoff_label_sync(ble_mesh_tx_rx_msg_t *msg);
void node_handle_onoff_label_set(ble_mesh_tx_rx_msg_t *msg);
void node_handle_onoff_all(ble_mesh_tx_rx_msg_t *msg);
void node_handle_wifi_wakeup(ble_mesh_tx_rx_msg_t *msg);
void node_handle_onoff_group_sync(ble_mesh_tx_rx_msg_t *msg);
void node_handle_onoff_group_set(ble_mesh_tx_rx_msg_t *msg);
void node_handle_onoff_group_set_linked_device(ble_mesh_tx_rx_msg_t *msg);
void node_handle_ir_send(ble_mesh_tx_rx_msg_t *msg);
void node_handle_ir_hvac(ble_mesh_tx_rx_msg_t *msg);

// Hàm lấy handler từ TID
node_tid_handler_t node_get_tid_handler(uint8_t tid);

// Hàm xử lý TID tối ưu cho node
bool node_process_tid_message(ble_mesh_tx_rx_msg_t *msg);

// Khai báo extern để truy cập biến từ app_node
extern oxii_button_command_t button_cmd;

#ifdef __cplusplus
}
#endif 