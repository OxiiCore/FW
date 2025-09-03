/**
 ******************************************************************************
 * @file    gateway_config.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __GATEWAY_CONFIG_H
#define __GATEWAY_CONFIG_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    STATE_CONFIG_WIFI_OK = 0,
    STATE_HARD_RESET_RUNNING = 1,
    STATE_FACTORY_RUNNING = 2,
    STATE_CONFIG_WIFI_RUNNING = 3,
} state_config_wifi_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define TIME_OUT_HARD_RESET             180000
#define HARD_RESET_KEY_WORD             "reset_ok"

#define NAMESPACE_CONFIG_WIFI           "Config"
#define KEY_CONFIG_WIFI                 "Wifi"

/* Exported functions ------------------------------------------------------- */
void Gateway_Initialize();

bool GatewayConfig_takeSemaphoreHardReset(const char *tag);
bool GatewayConfig_takeSemaphoreConfigWifi(const char *tag);
bool GatewayConfig_giveSemaphoreHardReset(const char *tag);
bool GatewayConfig_giveSemaphoreConfigWifi(const char *tag);

void GatewayConfig_creatTaskConfigWifiViaBleMesh();
void GatewayConfig_configWifiInit();
void GatewayConfig_hardResetInit();
void GatewayConfig_haveStateGateway(char *state_gateway);
void GatewayConfig_hardResetInfo(const char *hardReset);
void GatewayConfig_removeUser(uint32_t user_ID);
void GatewayConfig_haveWifiFromBLE(char *ssid, char *password);
void GatewayConfig_wifiConnectDone();
void GatewayConfig_receivedBleDone();
void GatewayConfig_receivedHardResetDone();
void GatewayConfig_haveUserInfo(const char *userID);
bool GatewayConfig_checkUserId(int user_ID);

bool Flash_saveConfigWifi();
void Flash_loadConfigWifi();

}

#endif /*__GATEWAY_CONFIG_H*/
