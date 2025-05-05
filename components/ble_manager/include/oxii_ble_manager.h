#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Exported macro ------------------------------------------------------------*/
#define OXII_BLE_GATT_MAX_MTU_SIZE    50
#define OXII_BLE_GAP_NAME_PREFIX      "SMT-"

/* Exported functions --------------------------------------------------------*/
void oxii_ble_manager_init(char *serial_number);

void oxii_ble_manager_update_chars_value(char *ssid, uint16_t actual_size);

#ifdef __cplusplus
}
#endif
