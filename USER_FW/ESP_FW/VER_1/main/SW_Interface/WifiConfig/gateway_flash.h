/**
 ******************************************************************************
 * @file    gateway_flash.h
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/

#ifndef __GATEWAY_FLASH_H
#define __GATEWAY_FLASH_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
typedef struct 
{
    bool checkStateWifiDefault;
    bool checkFactoryDefault;
} infoFactoryDefault_t;

typedef struct 
{
    bool confirmTimeoutDisconnect;
    uint8_t wifiMode;
} dataTimeoutDisconnect;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define NAMESPACE_GATEWAY_FLASH         "gateway_f"
#define KEY_GATEWAY_DEFAULT             "g_default"

#define NAMESPACE_RETURN_WIFI           "return_cf"
#define KEY_RETURN_WIFI                 "wifi_cf"

/* Exported functions ------------------------------------------------------- */
bool GatewayFlash_saveInfoFactoryDefault();
void GatewayFlash_loadInfoFactoryDefault();
bool GatewayFlash_saveReturnConfigWifi();
void GatewayFlash_loadReturnConfigWifi();
void GatewayFlash_deleteAllConfig();
void GatewayFlash_setModeDefault();

#endif /*__GATEWAY_FLASH_H*/
