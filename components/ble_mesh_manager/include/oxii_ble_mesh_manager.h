#ifndef OXII_BLE_MESH_MANAGER_H
#define OXII_BLE_MESH_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

void oxii_ble_mesh_init(char *device_name);
esp_err_t oxii_ble_mesh_deinit(void);

#endif /* OXII_BLE_MESH_MANAGER_H */ 