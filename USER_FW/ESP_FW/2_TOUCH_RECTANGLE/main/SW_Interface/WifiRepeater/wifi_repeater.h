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
#include "BLE_handler.h"
#include "FlashHandler.h"
#include "timeCheck.h"
#include "freertos/event_groups.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Extern Variables ----------------------------------------------------------*/
extern EventGroupHandle_t wifi_repeater_event_group;

/* Exported types ------------------------------------------------------------*/
typedef struct 
{
    char WifiRepeater_Name[32];
    char WifiRepeater_Password[32];
    bool check_wifiRepeater;
    bool checkStateWifiDefault;
    bool checkFactoryDefault;
    bool changeWifi_Buffer;
} info_repeater_t;

typedef enum
{
    REPEATER_OFF = 0,
    REPEATER_ON
} statusWifiRepeater;

typedef enum
{   
    SMART_REPEATER_OFF = 0,
    SMART_REPEATER_ON,
} statusSmartRepeater;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define NAMESPACE_WIFI_REPEATER         "Smarthiz"
#define KEY_WIFI_REPEATER               "Repeater"
#define KEY_SMART_REPEATER              "Smart"

#define WIFI_REPEATER_CONNECTED_BIT     BIT0
#define REPEATER_CONNECTED_BIT          BIT0
#define JOIN_TIMEOUT_MS                 (2000)
#define MY_DNS_IP_ADDR                  "8.8.8.8"
#define MY_SERVER_IP_ADDR               "192.168.4.1"

#define TIME_OUT_WIFI_REPEATER_CONNECT  (3600000)

#define WIFI_REPEATER_HANDLER_IS_CONECTED   (xEventGroupGetBits(wifi_repeater_event_group) & REPEATER_CONNECTED_BIT)
#define WIFI_REPEATER_HANDLER_WAIT_CONECTED_NOMAL_FOREVER   while((xEventGroupWaitBits(wifi_repeater_event_group, REPEATER_CONNECTED_BIT, false, true, portMAX_DELAY) & REPEATER_CONNECTED_BIT) == 0)

/* Exported functions ------------------------------------------------------- */
void Wifi_enableWifiBuffer();
void Wifi_disableWifiBuffer();
void Wifi_saveConfigWifiRepeater();
void Wifi_setModeSwitchDefault();
void Wifi_changeModeWifi(bool state);
void Wifi_activeSmartRepeater();
void Wifi_changeStateSmartRepeater(bool state);
void Wifi_updateStateWifiRepeater();
void Wifi_Repeater_Initialize();
void Wifi_repeaterStart();

bool Flash_saveInfoRepeater();
bool Flash_saveSmartRepeater();
void Flash_loadInfoRepeater();
void Flash_loadSmartRepeater();
void Flash_deleteAllConfigRepeater();

#ifdef __cplusplus
}
#endif

#endif /*__WIFI_REPEATER_H*/
