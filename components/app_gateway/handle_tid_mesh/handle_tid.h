#pragma once

#include <stdint.h>
#include "oxii_app_gateway.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*tid_handler_t)(ble_mesh_tx_rx_msg_t *msg);

// Khai báo các hàm xử lý TID
void handle_system_alive(ble_mesh_tx_rx_msg_t *msg);
void handle_timestamp_get(ble_mesh_tx_rx_msg_t *msg);
void handle_onoff_sync(ble_mesh_tx_rx_msg_t *msg);
void handle_device_info(ble_mesh_tx_rx_msg_t *msg);
void handle_onoff_label_sync(ble_mesh_tx_rx_msg_t *msg);
void handle_cronjob_set(ble_mesh_tx_rx_msg_t *msg);
void handle_onoff_label_set(ble_mesh_tx_rx_msg_t *msg);
void handle_onoff_group_sync(ble_mesh_tx_rx_msg_t *msg);
void handle_onoff_group_set(ble_mesh_tx_rx_msg_t *msg);
void handle_onoff_group_set_linked_device(ble_mesh_tx_rx_msg_t *msg);
void handle_mesh_set_cronjob(const char* json_data, size_t length);

// Hàm lấy handler từ TID
tid_handler_t get_tid_handler(uint8_t tid);

// Hàm xử lý TID tối ưu - thay thế switch case
bool process_tid_message(ble_mesh_tx_rx_msg_t *msg);

// Các hàm quản lý node (được di chuyển từ oxii_app_gateway.c)
void tid_check_alive_node(ble_mesh_tx_rx_msg_t *node, uint8_t btn_state);
int8_t tid_check_mesh_node_exist(uint16_t addr);
void tid_update_list_node_to_mqtt(void);

// Hàm xử lý batched MQTT để tránh spam (hỗ trợ single-node và multi-node operations)
void tid_process_batched_mqtt(void);

// Khai báo extern để truy cập các biến từ app_gateway
extern oxii_ble_mesh_node_info_t gateway[MAX_DEVICE_ON_BLE_MESH];
extern uint8_t number_of_node;
extern oxii_button_label_group_t btn_label_group;
extern bool is_mqtt_connected;
extern char net_key[35];
extern char app_key[35];

#ifdef __cplusplus
}
#endif
