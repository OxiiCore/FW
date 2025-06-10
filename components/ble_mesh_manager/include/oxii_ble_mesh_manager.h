#pragma once

#include <string.h>
#include <stdint.h>
#include "esp_log.h"
#include "esp_err.h"
#include "oxii_database.h"
#include "oxii_ble_mesh_config.h"
#include "oxii_tid_control.h"
#include "oxii_tid_system.h"
#include "oxii_tid_mesh.h"
#include "oxii_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Cấu trúc hàng đợi gửi BLE Mesh */
typedef struct {
    //bool is_send_to_gatt_proxy; // true nếu gửi đến GATT Proxy, false nếu gửi đến Node trong mạng
    uint8_t ttl;
    int8_t rssi;
    uint8_t net_idx;
    uint8_t app_idx;
    oxii_ble_mesh_role_t role;
    uint8_t data[OXII_MESH_MAX_MSG_SIZE];
    uint16_t length;
    uint16_t addr;
    uint32_t opcode;
} ble_mesh_tx_rx_msg_t;

typedef struct {
    bool is_alive;
    uint8_t ttl;
    int8_t rssi;
    uint8_t timeout_cnt;
    uint8_t net_idx;
    uint8_t app_idx;
    uint8_t button_state;           // 4 byte MSB là index của nút nhấn, 4 byte LSB là trạng thái
    uint8_t data_to_send[4];        // Array cho 4 nút riêng biệt
    uint8_t retry_cnt[4];           // Retry count cho từng nút
    oxii_ble_mesh_role_t role;
    uint16_t addr;
    uint32_t last_alive_time;
} oxii_ble_mesh_node_info_t;

// GATT Proxy connection callback
// typedef enum {
//     OXII_GATT_PROXY_CONNECTED,      // GATT proxy connected
//     OXII_GATT_PROXY_DISCONNECTED,   // GATT proxy disconnected  
//     OXII_GATT_PROXY_CONN_PARAMS_UPDATED  // Connection parameters updated
// } oxii_gatt_proxy_event_t;

// typedef struct {
//     uint16_t conn_id;      // Connection ID
//     uint8_t reason;        // Disconnect reason (chỉ cho DISCONNECTED event)
//     uint32_t timestamp;    // Timestamp của event
// } oxii_gatt_proxy_event_param_t;

// typedef void (*oxii_gatt_proxy_event_cb_t)(oxii_gatt_proxy_event_t event, oxii_gatt_proxy_event_param_t *param);

void oxii_ble_mesh_init(char *device_name, oxii_onboard_process_t ob_process);
void oxii_ble_mesh_queue_init(QueueHandle_t queue);

// // Register GATT proxy connection callback
// void oxii_ble_mesh_register_gatt_proxy_callback(oxii_gatt_proxy_event_cb_t callback);

// Gửi dữ liệu đến Node trong mạng BLE Mesh, thường sử dụng Key Index Secondary (1)
void oxii_ble_mesh_client_send_data(uint8_t key_idx, uint16_t addr, uint32_t opcode, uint8_t *data, uint16_t length);

// Gửi dữ liệu đến Mobile App qua GATT Proxy, thường sử dụng Key Index Primary (0)
void oxii_ble_mesh_send_data_to_mobile(uint8_t *data, uint16_t length);

// Kiểm tra xem có cần gửi dữ liệu đến mobile app không
bool oxii_ble_mesh_is_need_to_send_to_mobile(void);

// Subcribe địa chỉ nhóm (Group Address) cho một Node trong mạng BLE Mesh
void oxii_ble_mesh_subcribe_group_addr(uint16_t group_addr);

// Đồng bộ hóa các địa chỉ nhóm (Group Addresses) mà Model Server đã đăng ký
void oxii_ble_mesh_sync_model_group_subscriptions(const uint8_t *desired_list, size_t desired_count);
void oxii_ble_mesh_print_subcribed_to_group(void);

char* oxii_ble_node_info_to_json_string(oxii_ble_mesh_node_info_t *nodes, size_t num_nodes);

#ifdef __cplusplus
}
#endif /* __cplusplus */
