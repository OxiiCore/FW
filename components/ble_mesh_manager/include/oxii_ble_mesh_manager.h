#pragma once

#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

void oxii_ble_mesh_init(char *device_name, bool is_provisioning);

#ifdef __cplusplus
}
#endif /* __cplusplus */
