#pragma once

#include <stdint.h>
#include "esp_log.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

void oxii_ble_mesh_init(char *device_name);

// Reset từ trạng thái provisioned về un-provision
esp_err_t oxii_ble_mesh_node_local_reset(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */
