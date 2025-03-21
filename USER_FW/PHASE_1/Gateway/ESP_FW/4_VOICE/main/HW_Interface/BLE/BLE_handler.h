/**
 ******************************************************************************
 * @file    BLE_handler.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*
Note:
esp-idf have problem. when write long val to characteristic, some data can lost.
So in write event, save value. Do not read from char value.
*/

#ifndef __BLE_HANDLER_H
#define __BLE_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "HTG_Utility.h"
#include "esp_eddystone_api.h"

extern "C" {

/* Extern variable ---------------------------------------------------------- */
extern char g_new_ssid[32], g_new_pwd[32];
extern bool g_haveNewSsid;

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define BLE_MES_WIFI_OK "Wifi_OK"

#define BLE_MES_RESET_OK "Reset_OK"
#define BLE_MES_RESET_FALSE "Reset_FALSE"

#define BLE_MES_USER_OK "User_OK"
#define BLE_MES_USER_EXIST "User_EXIST"
#define BLE_MES_USER_FALSE "User_FALSE"
#define BLE_MES_BLE_CONTROL_MODE_OK "BLE_OK"

#define TIME_SEND_DATA_SENSOR 10000

/* Exported functions ------------------------------------------------------- */
void BLE_init();
void BLE_start();
void BLE_StopBLE();
void BLE_sentToMobile(const char *sentMes);
void BLE_startBleControlMode();
void BLE_sendToBleControlChar(const char *sentMes);
void BLE_setPropertyData(const char *pcode, const char *pdata);
void BLE_setNewListWifi(uint8_t* list, uint16_t len);
void BLE_reAdvertising();
void BLE_releaseBle();
void BLE_sendInfoWhenBleStart();
void BLE_startModeHardReset();
void BLE_beaconSetBeacon(uint16_t major, uint16_t minor);
void BLE_advWhenHaveConnect(bool isHaveWifi);
void BLE_scanBeaconStart();
void BLE_scanBeaconStop();
// void BLE_sensorActive(bool state);
// void BLE_sendInfoSensor();
// void BLE_sendDataSensor();

}

#endif /*__BLE_HANDLER_H*/
