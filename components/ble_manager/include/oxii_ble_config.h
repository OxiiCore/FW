#ifndef OXII_BLE_CONFIG_H
#define OXII_BLE_CONFIG_H


/* Exported macro ------------------------------------------------------------*/
#define OXII_BLE_GATT_PROFILE_NUM       2

// This profile is used to Mobile App read/write config from/to device
// - Read/write ssid and pwd wifi
// - Write ssid to device to connect to Access Point
// - Hard reset device
#define OXII_BLE_GATT_PROFILE_CONFIG    0   
#define OXII_BLE_GATT_PROFILE_APP_ID    1

#define OXII_BLE_GATT_SERVICE_UUID_CFG_WIFI     0x12AB
#define OXII_BLE_GATT_CHAR_UUID_WIFI_SSID_LIST  0xAB01
#define OXII_BLE_GATT_CHAR_UUID_CMD             0xAB02

#define OXII_BLE_GATT_CHAR_NUM          2    // Number of characteristics in WiFi config service
#define OXII_BLE_GATT_NUMBER_HANDLE     8   // 1*2 service + 2*2 characteristic + 2 descriptor = 8 handles


// Command use to communicate with mobile app
// The first character of the command is '_'
#define OXII_BLE_CMD_CFG_WIFI_PRE                 "UWF" // "_UWF:{ssid}0x06{pwd}"
#define OXII_BLE_CMD_CFG_GATEWAY_PRE              "SGW" 
#define OXII_BLE_CMD_CFG_USER_ID_PRE              "AID"
#define OXII_BLE_CMD_CFG_END_PRE                  "END"
#define OXII_BLE_CMD_CFG_HARD_RESET_PRE           "RST"

#define OXII_BLE_RESPONSE_WIFI_OK                 "Wifi_OK"
#define OXII_BLE_RESPONSE_WIFI_FALSE              "Wifi_FALSE"
#define OXII_BLE_RESPONSE_RESET_OK                "Reset_OK"
#define OXII_BLE_RESPONSE_RESET_FALSE             "Reset_FALSE"
#define OXII_BLE_RESPONSE_USER_OK                 "User_OK"
#define OXII_BLE_RESPONSE_USER_EXIST              "User_EXIST"
#define OXII_BLE_RESPONSE_USER_FALSE              "User_FALSE"
#define OXII_BLE_RESPONSE_GATEWAY_OK              "Gateway_OK"
#define OXII_BLE_RESPONSE_GATEWAY_FALSE           "Gateway_FALSE"

/**
 * @brief Enum defining the possible commands for the BLE characteristic
 */
typedef enum {
    OXII_BLE_CMD_UNKNOWN = 0,
    OXII_BLE_CMD_NOT_ENOUGH_DATA,
    OXII_BLE_CMD_SET_WIFI,
    OXII_BLE_CMD_SET_GATEWAY,
    OXII_BLE_CMD_SET_USER_ID,   
    OXII_BLE_CMD_SET_END,
    OXII_BLE_CMD_HARD_RESET,
} oxii_ble_cmd_t;


#endif /* OXII_BLE_CONFIG_H */
