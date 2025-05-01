#ifndef OXII_RADIO_BITS_H
#define OXII_RADIO_BITS_H

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#ifdef __cplusplus
extern "C" {
#endif

// Event bits cho BLE (8 bits 0 - 7)
#define OXII_RADIO_EVT_BLE_CONNECTED_BIT      BIT0
#define OXII_RADIO_EVT_BLE_DISCONNECTED_BIT   BIT1
#define OXII_RADIO_EVT_BLE_DATA_RECEIVED_BIT  BIT2
#define OXII_RADIO_EVT_BLE_DATA_SENT_BIT      BIT3

// Event bits cho WiFi (8 bits 8 - 15)
#define OXII_RADIO_EVT_WIFI_CONNECTED_BIT     BIT8
#define OXII_RADIO_EVT_WIFI_DISCONNECTED_BIT  BIT9
#define OXII_RADIO_EVT_WIFI_GOT_IP_BIT        BIT10
#define OXII_RADIO_EVT_WIFI_LOST_IP_BIT       BIT11
#define OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT     BIT12

// Event bits cho giao tiếp giữa BLE và WiFi (8 bits 16 - 23)
#define OXII_RADIO_EVT_BLE_WIFI_SYNC_BIT            BIT16
#define OXII_RADIO_EVT_BLE_WIFI_DATA_READY_BIT      BIT17

#ifdef __cplusplus
}
#endif

#endif // OXII_RADIO_BITS_H 