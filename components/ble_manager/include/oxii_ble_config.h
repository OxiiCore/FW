#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Exported macro ------------------------------------------------------------*/
// This profile is used to Mobile App read/write config from/to device
// - Read/write ssid and pwd wifi
// - Write ssid to device to connect to Access Point
// - Hard reset device
#define OXII_BLE_GATT_PROFILE_APP_ID    1

// Structure to store characteristic information
typedef struct {
    uint16_t                char_handle;
    esp_bt_uuid_t           char_uuid;
    esp_gatt_perm_t         perm;
    esp_gatt_char_prop_t    property;
    uint16_t                descr_handle;
    esp_bt_uuid_t           descr_uuid;
} gatts_char_inst_t;

typedef struct {
    uint8_t             gatts_if;
    uint16_t            conn_id;
    uint16_t            service_handle;
    esp_gatt_srvc_id_t  service_id;
    gatts_char_inst_t   chars[2];
} gatts_profile_inst_t;

#ifdef __cplusplus
}
#endif