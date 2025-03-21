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

extern "C" {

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

#define BLE_MES_GATEWAY_OK              "Gateway_OK"
#define BLE_MES_GATEWAY_FALSE           "Gateway_FALSE"

#define END_OF_BLE_CONTROL_CMD          0x04
#define BEGIN_OF_BLE_CONTROL_CMD        0X01

#define END_OF_CMD                      0x04
#define BEGIN_OF_CMD                    '_'
#define LEN_OF_PRE_CMD                  5
#define PARAM_SEPARATE                  0x06
#define START_PARAM_CHAR                ':'

#define MAX_PARAM_NUM                   10
#define NUM_OF_PRO                      2

/* Exported functions ------------------------------------------------------- */
void BLE_init();
void BLE_startConfigMode();
void BLE_stopBle();
void BLE_sentToMobile(const char *sentMes);
void BLE_startControlMode();
void BLE_reAdvertising();
void BLE_releaseBle();
void BLE_startModeHardReset();

}

#endif /*__BLE_HANDLER_H*/
