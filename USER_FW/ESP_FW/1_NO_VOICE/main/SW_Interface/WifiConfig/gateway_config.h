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
typedef struct 
{
    bool confirmTimeoutDisconnect = false;
    uint8_t wifiMode = 0;
} dataTimeoutDisconnect;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define TIME_OUT_HARD_RESET 180000
#define HARD_RESET_KEY_WORD "reset_ok"

#define NAMESPACE_RETURN_WIFI "return"
#define KEY_RETURN_WIFI "wifi"
#define NAMESPACE_TIME_OUT_DISCONNECT "time_out_wifi"
#define KEY_TIME_OUT_DISCONNECT "dis_connect"

/* Exported functions ------------------------------------------------------- */
void GatewayConfig_init();
void GatewayConfig_hardResetInit();
void GatewayConfig_hardResetInfo(const char *hardReset);
void GatewayConfig_removeUser(uint32_t user_ID);
void GatewayConfig_haveWifiFromBLE(char *ssid, char *password);
void GatewayConfig_wifiConnectDone();
void GatewayConfig_receivedBleDone();
void GatewayConfig_receivedHardResetDone();
void GatewayConfig_haveUserInfo(const char *userID);
bool GatewayConfig_checkUserId(int user_ID);
void GatewayConfig_processTimeoutDisconnect();
bool Flash_saveReturnConfigWifi();
void Flash_loadReturnConfigWifi();
bool Flash_saveInfoTimeoutDisconnect();
void Flash_loadInfoTimeoutDisconnect();

}

#endif /* __GATEWAY_CONFIG_H */
