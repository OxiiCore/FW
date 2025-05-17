#pragma once

#include <stdint.h>
#include "esp_log.h"
#include "esp_err.h"
#include "oxii_database.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t ttl;
    uint8_t rssi;
    uint16_t addr;
    oxii_ble_mesh_role_t role;
} oxii_ble_node_info_t;

void oxii_ble_mesh_init(char *device_name);

char* oxii_ble_node_info_to_json_string(oxii_ble_node_info_t* nodes, size_t num_nodes);

#ifdef __cplusplus
}
#endif /* __cplusplus */
