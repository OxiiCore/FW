#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Exported macro ------------------------------------------------------------*/
#define OXII_BLE_GATT_MAX_MTU_SIZE    100
#define OXII_BLE_GAP_NAME_PREFIX      "SMT-"

/* Exported functions --------------------------------------------------------*/
void oxii_ble_manager_init(char *serial_number);
esp_err_t oxii_ble_manager_reset_bt_controller_only(void);
bool oxii_ble_manager_is_bluetooth_healthy(void);


void oxii_ble_manager_update_wifi_list(char *ssid, uint16_t actual_size);

#ifdef __cplusplus
}
#endif
