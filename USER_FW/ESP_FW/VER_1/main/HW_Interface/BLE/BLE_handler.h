/**
 ******************************************************************************
 * @file    BLE_handler.h
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/

#ifndef __BLE_HANDLER_H
#define __BLE_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_defs.h"
#include "esp_bt_main.h"
#include "esp_gatt_common_api.h"

/* Extern variable ---------------------------------------------------------- */
extern char g_new_ssid[32], g_new_pwd[32];
extern bool g_haveNewSsid;

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define BLE_MES_WIFI_OK                 "Wifi_OK"

#define BLE_MES_RESET_OK                "Reset_OK"
#define BLE_MES_RESET_FALSE             "Reset_FALSE"

#define BLE_MES_USER_OK                 "User_OK"
#define BLE_MES_USER_EXIST              "User_EXIST"
#define BLE_MES_USER_FALSE              "User_FALSE"

/* Exported functions ------------------------------------------------------- */
void BLE_init();
void BLE_start();
void BLE_stopBle();
void BLE_sentToMobile(const char *sentMes);
void BLE_stopBleControlMode();
void BLE_startBleControlMode();
void BLE_reAdvertising();
void BLE_releaseBle();
void BLE_startModeHardReset();
void BLE_advWhenHaveConnect(bool isHaveWifi);

#endif /*__BLE_HANDLER_H*/
