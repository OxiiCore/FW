/**
 ******************************************************************************
 * @file    wifi_repeater.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __WIFI_REPEATER_H
#define __WIFI_REPEATER_H

/* Includes ------------------------------------------------------------------*/
#include "Wifi_handler.h"
#include "MqttHandler.h"
#include "UartVoice.h"
#include "BLE_handler.h"
#include "FlashHandler.h"
#include "timeCheck.h"
#include "freertos/event_groups.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported types ------------------------------------------------------------*/
extern EventGroupHandle_t wifi_repeater_event_group;
typedef struct 
{
    char WifiRepeater_Name[32];
    char WifiRepeater_Password[32];
    bool check_wifiRepeater = false;
    bool checkStateWifiDefault = true;
    bool checkFactoryDefault = true;
    bool changeWifi_Buffer = false;
} dataInfoWifiRepeater_t;

enum statusWifiRepeater
{
    NO_CHANGE_REPEATER = -1,   
    REPEATER_OFF,
    REPEATER_ON
};

enum statusSmartRepeater
{   
    SMART_REPEATER_OFF = 0,
    SMART_REPEATER_ON,
    SMART_REPEATER_ACTIVE
};

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define NAMESPACE_WIFI_REPEATER "Smarthiz"
#define KEY_WIFI_REPEATER "Repeater"
#define KEY_SMART_REPEATER "Smart"

#define WIFI_REPEATER_CONNECTED_BIT BIT0
#define REPEATER_CONNECTED_BIT BIT0
#define JOIN_TIMEOUT_MS (2000)

#define MY_DNS_IP_ADDR 0x08080808 // 8.8.8.8
#define MY_SERVER_IP_ADDR 0xC0A80401 // 192.168.4.1

#define WIFI_REPEATER_HANDLER_IS_CONECTED (xEventGroupGetBits(wifi_repeater_event_group) & REPEATER_CONNECTED_BIT)
#define WIFI_REPEATER_HANDLER_WAIT_CONECTED_NOMAL_FOREVER while((xEventGroupWaitBits(wifi_repeater_event_group, REPEATER_CONNECTED_BIT, false, true, portMAX_DELAY) & REPEATER_CONNECTED_BIT) == 0)

#define TIME_OUT_WIFI_REPEATER_CONNECT 3600000

/* Exported functions ------------------------------------------------------- */
bool Flash_saveInfoRepeater();
bool Flash_saveSmartRepeater();
void Flash_loadInfoRepeater();
void Flash_loadSmartRepeater();
void Flash_deleteAllConfigRepeater();
void Wifi_enableWifiBuffer();
void Wifi_disableWifiBuffer();
void Wifi_saveConfigWifiRepeater();
void Wifi_loadConfigWifiRepeater();
void Wifi_setStateRepeaterDefault();
void Wifi_changeModeWifi(bool state);
void Wifi_activeSmartRepeater();
void Wifi_enableSmartRepeater();
void Wifi_disableSmartRepeater();
void Wifi_updateStateWifiRepeater();
void Wifi_repeaterSetup();
void Wifi_repeaterInit(const char* ssid, const char* passwd, const char* ap_ssid, const char* ap_passwd);
void Wifi_repeaterEnableNAT();
void Wifi_startWifiRepeaterMode();

#ifdef __cplusplus
}
#endif

#endif /* __WIFI_REPEATER_H */
