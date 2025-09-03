/**
 ******************************************************************************
 * @file    Wifi_handler.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __WIFI_HANDLER_H
#define __WIFI_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

extern "C" {

/* Extern Variables --------------------------------------------------------- */
extern EventGroupHandle_t wifi_event_group;
extern bool g_haveWifiList;

/* Exported types ------------------------------------------------------------*/
typedef enum
{
	Wifi_State_None,
	Wifi_State_Started,
	Wifi_State_Got_IP,
} Wifi_State;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define CONNECTED_BIT BIT0
/*	WIFI connected bit
		this bit is clear when 
		1, wifi is not conected 
		2, In wifi config mode	*/ 

#define WIFI_LIST_MAX_LEN 500
#define MAX_TIME_NOT_CONNECTED 120000
#define WIFI_RECONNECT_INTERVAL 15000
#define WIFI_RECONNECT_NEW_WIFI 5000
#define TIME_OUT_CONFIG_WIFI 120000
#define TIME_OUT_GET_DATA_WIFI 25000

#define WIFI_HANDLER_IS_CONECTED	(xEventGroupGetBits(wifi_event_group) & CONNECTED_BIT)
#define WIFI_HANDLER_WAIT_CONECTED_NOMAL_FOREVER 	while((xEventGroupWaitBits(wifi_event_group, CONNECTED_BIT, false, true, portMAX_DELAY) & CONNECTED_BIT) == 0)

/* Exported functions ------------------------------------------------------- */
void Wifi_Initialize();
void Wifi_start();
void Wifi_stop();
void Wifi_startConnect(char* ssid, char*password);
Wifi_State getWifiState();
void Wifi_reConnect();
int8_t Wifi_checkRssi();
void Wifi_startScan();
void Wifi_startConfigMode();
void Wifi_getMacStr();
void Wifi_getInfoStaCfg();
void setProductId_defaultMac();
void Wifi_retryToConnect();
void Wifi_updateInfoWifi();
void Wifi_setStateDefault();
void Wifi_testJig(char *ssid, char *password);

}

#endif /*__WIFI_HANDLER_H*/
