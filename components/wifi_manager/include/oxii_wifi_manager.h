#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "esp_wifi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported macro ------------------------------------------------------------*/
typedef struct {
    char ssid[32];
    char mac[20];
    char ip[20];
    int8_t  rssi; 
} oxii_wifi_ap_info_t;

/* Exported functions prototypes ---------------------------------------------*/

void oxii_wifi_manager_init(void);

void oxii_wifi_manager_scan(void);
void oxii_wifi_manager_get_ssid_list(char *ssid_list_out, uint16_t *actual_size);

// Lấy thông tin kết nối với Access Point: tên, ip, mac, rssi
oxii_wifi_ap_info_t oxii_wifi_manager_get_info_ap(void);

#ifdef __cplusplus
}
#endif

