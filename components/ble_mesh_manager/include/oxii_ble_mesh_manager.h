#pragma once

#include <stdint.h>
#include "esp_log.h"
#include "esp_err.h"
#include "oxii_database.h"
#include "oxii_ble_mesh_config.h"
#include "oxii_tid_control.h"
#include "oxii_tid_system.h"
#include "oxii_tid_mesh.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool is_alive;
    uint8_t ttl;
    int8_t rssi;
    uint8_t timeout_cnt;
    uint8_t net_idx;
    uint8_t app_idx;
    uint16_t addr;
    oxii_ble_mesh_role_t role;
    uint8_t data[OXII_MESH_MAX_MSG_SIZE];
    uint8_t button_state;           // 4 byte MSB là index của nút nhấn, 4 byte LSB là trạng thái
    uint16_t length;
    uint32_t opcode;
    uint32_t last_alive_time;
} oxii_ble_node_info_t;

void oxii_ble_mesh_init(char *device_name, oxii_onboard_process_t ob_process);
void oxii_ble_mesh_queue_init(QueueHandle_t queue);
void oxii_ble_mesh_client_send_data(uint8_t key_idx, uint16_t addr, uint32_t opcode, uint8_t *data, uint16_t length);
char* oxii_ble_node_info_to_json_string(oxii_ble_node_info_t *nodes, size_t num_nodes);

#ifdef __cplusplus
}
#endif /* __cplusplus */
