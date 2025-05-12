#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Name space and key name to set/get data from NVS --------------------------- */
#define OXII_DATABASE_NAME_SPACE_GENERAL    "DEVICE_GENARAL"

#define OXII_DATABASE_KEY_DEVICE_INFO       "InfoIdPassword"    // serial number, password, FW_VERSION
#define OXII_DATABASE_KEY_USER_ID           "USER_ID"           // 16-bit
#define OXII_DATABASE_KEY_HARD_RST          "HARD_RST"          // hard reset: 0 -> false, 1 -> true

#define OXII_DATABASE_NAME_SPACE_ONBOARD    "ONBOARD"
#define OXII_DATABASE_KEY_ONBOARD_PROCESS   "ONBOARD_PROCESS"   // 16-bit
#define OXII_DATABASE_KEY_ONBOARD_MESH_ROLE "MESH_ROLE"          // 16-bit (None, Gateway, Sub-gateway, Node)

/* Type define ---------------------------------------------------------------- */
typedef struct {
    char serial_number[20];
    char password[20];
    char fw_version[10];
} oxii_device_info_t;

/* Hard reset -------------------------------------------------------------- */
typedef enum {
    OXII_HARD_RST_NONE = 0,
    OXII_HARD_RST_ACTIVE,
    OXII_HARD_RST_DONE,
} oxii_hard_rst_t;

/* Onboarding process ------------------------------------------------------------- */
typedef enum {
    OXII_ONBOARD_PROCESS_NONE = 0,       // Chưa onboard thiết bị
    OXII_ONBOARD_PROCESS_PROVISIONING,   // Đang cấu hình mạng mesh
    OXII_ONBOARD_PROCESS_CFG_MESH_DONE,  // Đã cấu hình mạng mesh xong
} oxii_onboard_process_t;

/* BLE mesh role ------------------------------------------------------------- */
typedef enum {
    OXII_BLE_MESH_ROLE_NONE = 0,
    OXII_BLE_MESH_ROLE_GATEWAY,
    OXII_BLE_MESH_ROLE_SUB_GATEWAY,
    OXII_BLE_MESH_ROLE_NODE,
} oxii_ble_mesh_role_t;

void oxii_database_init(void);
void oxii_database_reset_default(void);

oxii_device_info_t oxii_database_read_device_info(void);
void               oxii_database_write_device_info(oxii_device_info_t device_info);

uint16_t oxii_database_read_user_id(void);
void     oxii_database_write_user_id(uint16_t user_id);

oxii_hard_rst_t oxii_database_read_is_hard_rst(void);
void            oxii_database_write_is_hard_rst(oxii_hard_rst_t is_hard_rst);

oxii_onboard_process_t oxii_database_read_onboard_process(void);
void                   oxii_database_write_onboard_process(oxii_onboard_process_t process);

oxii_ble_mesh_role_t oxii_database_read_mesh_role(void);
void                 oxii_database_write_mesh_role(oxii_ble_mesh_role_t mesh_role);












#ifdef __cplusplus
}
#endif 