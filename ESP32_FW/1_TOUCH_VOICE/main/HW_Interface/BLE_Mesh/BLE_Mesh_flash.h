
#ifndef __BLE_MESH_FLASH_H
#define __BLE_MESH_FLASH_H

#include "nvs.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NVS_BLE_MESH "BLE_Mesh"
#define NVS_BLE_MESH_KEY "Mesh_key"

int BLE_Mesh_nvs_open(nvs_handle_t *handle);
int BLE_Mesh_nvs_store(nvs_handle_t handle, const char *key, const void *data, size_t length);
int BLE_Mesh_nvs_get_length(nvs_handle_t handle, const char *key, size_t *length);
int BLE_Mesh_nvs_restore(nvs_handle_t handle, const char *key, void *data, size_t length, bool *exist);
int BLE_Mesh_nvs_erase(nvs_handle_t handle, const char *key);

#ifdef __cplusplus
}
#endif

#endif /* __BLE_MESH_FLASH_H */
