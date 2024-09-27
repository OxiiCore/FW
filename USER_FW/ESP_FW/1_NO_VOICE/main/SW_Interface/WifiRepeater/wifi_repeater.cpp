/**
 ******************************************************************************
 * @file    wifi_repeater.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include <stdio.h>
#include <string.h>
#include "esp_system.h"
#include "esp_log.h"
#include "esp_vfs_dev.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_wifi.h"
#include "lwip/opt.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include "gateway_config.h"
#include "WatchDog.h"
#include "MKP_W_Protocol.h"

#if IP_NAPT
#include "lwip/lwip_napt.h"
#endif

#include "wifi_repeater.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Wifi_Repeater"

#ifndef DISABLE_LOG_ALL
#define WIFI_REPEATER_LOG_INFO_ON
#endif

#ifdef WIFI_REPEATER_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool begin_active_device;
extern bool time_waitConnect;
extern bool isWifiCofg;
extern bool isHardReset;
extern bool returnConfigWifi;
extern bool advertising_special;
extern char IP_Device[20];

extern dataTimeoutDisconnect infoTimeoutDisconnect;
extern Wifi_State wifiState;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool stateSmartRepeater = true;
char* ssid = NULL;
char* passwd = NULL;
char* ap_ssid = NULL;
char* ap_passwd = NULL;
char g_WifiRepeater_Name[32], g_WifiRepeater_Password[32];
uint8_t connect_count = 0;
dataInfoWifiRepeater_t infoWifiRepeater;

/* FreeRTOS event group to signal when we are connected*/
EventGroupHandle_t wifi_repeater_event_group;

/*******************************************************************************
 * Wifi Repeater Event
 ******************************************************************************/
static esp_err_t wifi_repeater_event_handler(void *ctx, system_event_t *event)
{
  switch(event->event_id) {
    case SYSTEM_EVENT_STA_START:
        esp_wifi_connect();
        break;
    case SYSTEM_EVENT_STA_GOT_IP:
        log_info("got ip:" IPSTR, IP2STR(&event->event_info.got_ip.ip_info.ip));
        sprintf(IP_Device, "%d.%d.%d.%d", IP2STR(&event->event_info.got_ip.ip_info.ip));
        wifiState = Wifi_State_Got_IP;
        time_waitConnect = false;
        xEventGroupSetBits(wifi_repeater_event_group, WIFI_REPEATER_CONNECTED_BIT);
        MQTT_Start();
        // BLE_startBleControlMode(); // tạm thời ngắt BLE để tăng tính ổn định cho wifi repeater
        // uartVoice_sendWifiState(); // tạm thời không dùng đến
        break;
    case WIFI_EVENT_STA_CONNECTED:
        log_warning("connecting...");
        time_waitConnect = true;
        break;
    case SYSTEM_EVENT_STA_DISCONNECTED:
        log_warning("disconnected - retry to connect to the AP");
        wifiState = Wifi_State_Started;
        time_waitConnect = false;
        xEventGroupClearBits(wifi_repeater_event_group, WIFI_REPEATER_CONNECTED_BIT);
        // uartVoice_sendWifiState(); // tạm thời không dùng đến
        break;
    case SYSTEM_EVENT_AP_STACONNECTED:
        connect_count++;
        log_warning("%d. station connected", connect_count);
        break;
    case SYSTEM_EVENT_AP_STADISCONNECTED:
        connect_count--;
        log_warning("station disconnected - %d remain", connect_count);
        break;
    default:
        break;
  }
  return ESP_OK;
}

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
char* param_set_default(const char* def_val) 
{
    char * retval = (char *)malloc(strlen(def_val)+1);
    strcpy(retval, def_val);
    return retval;
}

bool Flash_saveInfoRepeater()
{
    if (FlashHandler_setData(NAMESPACE_WIFI_REPEATER, KEY_WIFI_REPEATER, &infoWifiRepeater, sizeof(infoWifiRepeater))){
        log_info("Set info repeater success");
        return true;
    }
    else {
        log_error("Set info repeater fail");
        return false;
    }
}

bool Flash_saveSmartRepeater()
{
    if (FlashHandler_setData(NAMESPACE_WIFI_REPEATER, KEY_SMART_REPEATER, &stateSmartRepeater, sizeof(stateSmartRepeater))){
        log_info("Set smart repeater success");
        return true;
    }
    else {
        log_error("Set smart repeater fail");
        return false;
    }
}

void Flash_loadInfoRepeater()
{
    FlashHandler_getData(NAMESPACE_WIFI_REPEATER, KEY_WIFI_REPEATER, &infoWifiRepeater);
    printf("Repeater_Name: %s,Repeater_PW: %s,Wifi_Mode: %d,State_Default: %d,Factory_Default: %d,Wifi_Buffer: %d\n", infoWifiRepeater.WifiRepeater_Name, 
                                                                                                                        infoWifiRepeater.WifiRepeater_Password,
                                                                                                                        infoWifiRepeater.check_wifiRepeater,
                                                                                                                        infoWifiRepeater.checkStateWifiDefault,
                                                                                                                        infoWifiRepeater.checkFactoryDefault,
                                                                                                                        infoWifiRepeater.changeWifi_Buffer);
}

void Flash_loadSmartRepeater()
{
    FlashHandler_getData(NAMESPACE_WIFI_REPEATER, KEY_SMART_REPEATER, &stateSmartRepeater);
    printf("Smart_Repeater: %d\n", stateSmartRepeater);
}

void Flash_deleteAllConfigRepeater()
{
    FlashHandler_eraseData(NAMESPACE_WIFI_REPEATER, KEY_WIFI_REPEATER);
    FlashHandler_eraseData(NAMESPACE_WIFI_REPEATER, KEY_SMART_REPEATER);
}

void Wifi_enableWifiBuffer()
{
    infoWifiRepeater.check_wifiRepeater = false;
    infoWifiRepeater.changeWifi_Buffer = true;
    Flash_saveInfoRepeater();
}

void Wifi_disableWifiBuffer()
{
    infoWifiRepeater.changeWifi_Buffer = false;
    infoWifiRepeater.check_wifiRepeater = true;
    Flash_saveInfoRepeater();
}

void Wifi_saveConfigWifiRepeater()
{
    strcpy(infoWifiRepeater.WifiRepeater_Name, g_new_ssid);
    strcpy(infoWifiRepeater.WifiRepeater_Password, g_new_pwd);
    Flash_saveInfoRepeater();
}

void Wifi_loadConfigWifiRepeater()
{
    strcpy(g_WifiRepeater_Name, infoWifiRepeater.WifiRepeater_Name);
    strcpy(g_WifiRepeater_Password, infoWifiRepeater.WifiRepeater_Password);
}

void Wifi_setStateSwitchDefault()
{
    infoWifiRepeater.checkFactoryDefault = false;
    infoWifiRepeater.check_wifiRepeater = false;
	Flash_saveInfoRepeater();
}

void Wifi_changeModeWifi(bool state)
{
    if (isHardReset)
    {
        log_error("Hard Reset is running");
		return;
    }
    else if (isWifiCofg || returnConfigWifi || infoWifiRepeater.checkFactoryDefault || infoTimeoutDisconnect.confirmTimeoutDisconnect) 
	{
		log_error("Config wifi is running,don't change wifi repeater");
		return;
    }
    else if (advertising_special) 
    {
        log_error("Check locate is running,don't change wifi repeater");
		return;
    }
    else if(infoWifiRepeater.check_wifiRepeater && state)
    {
        log_warning("Wifi Repeater Is Running");
        MQTT_PublishWifiRepeaterState(1, REPEATER_ON);
        return;
    }
    else if(!infoWifiRepeater.check_wifiRepeater && !state)
    {
        log_warning("Wifi Normal Is Running");
        MQTT_PublishWifiRepeaterState(1, REPEATER_OFF);
        return;
    }
    else if(infoWifiRepeater.check_wifiRepeater && !state)
    {
        log_warning("Disable Wifi Repeater");
        infoWifiRepeater.check_wifiRepeater = state;
        Flash_saveInfoRepeater();
        MQTT_PublishWifiRepeaterState(1, REPEATER_OFF);
    }
    else if(!infoWifiRepeater.check_wifiRepeater && state)
    {
        log_warning("Enable Wifi Repeater");
        infoWifiRepeater.check_wifiRepeater = state;
        Flash_saveInfoRepeater();
        MQTT_PublishWifiRepeaterState(1, REPEATER_ON);
    }
    ESP_resetChip();
}

void Wifi_activeSmartRepeater()
{
    if (isHardReset || isWifiCofg || returnConfigWifi || infoWifiRepeater.checkFactoryDefault || infoTimeoutDisconnect.confirmTimeoutDisconnect) return;
    else 
    {
        char buf[10] = "";
        log_warning("Active Smart Repeater");
        infoWifiRepeater.check_wifiRepeater = false;
        Flash_saveInfoRepeater();
        sprintf(buf, "%d", SMART_REPEATER_ACTIVE);
        MQTT_PublishDataCommon(buf, PROPERTY_CODE_SMART_REPEATER);
        MQTT_PublishWifiRepeaterState(1, REPEATER_OFF);
        ESP_resetChip();
    }
}

void Wifi_enableSmartRepeater()
{
    char buf[10] = "";
    if (!stateSmartRepeater)
    {
        log_warning("Enable Smart Repeater");
        stateSmartRepeater = true;
        Flash_saveSmartRepeater();
    }
    sprintf(buf, "%d", SMART_REPEATER_ON);
    MQTT_PublishDataCommon(buf, PROPERTY_CODE_SMART_REPEATER);
}

void Wifi_disableSmartRepeater()
{
    char buf[10] = "";
    if (stateSmartRepeater)
    {
        log_warning("Disable Smart Repeater");
        stateSmartRepeater = false;
        Flash_saveSmartRepeater();
    }
    sprintf(buf, "%d", SMART_REPEATER_OFF);
    MQTT_PublishDataCommon(buf, PROPERTY_CODE_SMART_REPEATER);
}

void Wifi_updateStateWifiRepeater()
{
    char buf[10] = "";
    if(infoWifiRepeater.check_wifiRepeater) 
    {
        MQTT_PublishWifiRepeaterState(1, REPEATER_ON);
        log_warning("Wifi Mode: Repeater");
    }
    else 
    {
        MQTT_PublishWifiRepeaterState(1, REPEATER_OFF);
        log_warning("Wifi Mode: Normal");
    }
    if(stateSmartRepeater) 
    {
        sprintf(buf, "%d", SMART_REPEATER_ON);
        MQTT_PublishDataCommon(buf, PROPERTY_CODE_SMART_REPEATER);
        log_warning("Smart Repeater: Yes");
    }
    else 
    {
        sprintf(buf, "%d", SMART_REPEATER_OFF);
        MQTT_PublishDataCommon(buf, PROPERTY_CODE_SMART_REPEATER);
        log_warning("Smart Repeater: No");
    }

}

void Wifi_repeaterSetup()
{
    char ap_ssid_temp[50] = "Smarthiz-";
    ssid = param_set_default(g_WifiRepeater_Name);
    passwd = param_set_default(g_WifiRepeater_Password);
    strcat(ap_ssid_temp, g_WifiRepeater_Name);
    ap_ssid = param_set_default(ap_ssid_temp);
    ap_passwd = param_set_default(g_WifiRepeater_Password);
}

void Wifi_repeaterInit(const char* ssid, const char* passwd, const char* ap_ssid, const char* ap_passwd)
{
    ip_addr_t dnsserver;
    wifi_repeater_event_group = xEventGroupCreate();
    tcpip_adapter_init();
    ESP_ERROR_CHECK(esp_event_loop_init(wifi_repeater_event_handler, NULL));
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    /* ESP WIFI CONFIG */
    wifi_config_t wifi_config = { 0 };
    wifi_config_t ap_config = {
        .ap = {
            .channel = 0,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .ssid_hidden = 0,
            .max_connection = 8,
            .beacon_interval = 100,
        }
    };

    strlcpy((char*)ap_config.sta.ssid, ap_ssid, sizeof(ap_config.sta.ssid));
    if (strlen(ap_passwd) < 8) {
        ap_config.ap.authmode = WIFI_AUTH_OPEN;
    } else {
	    strlcpy((char*)ap_config.sta.password, ap_passwd, sizeof(ap_config.sta.password));
    }

    if (strlen(ssid) > 0) {
        strlcpy((char*)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid));
        strlcpy((char*)wifi_config.sta.password, passwd, sizeof(wifi_config.sta.password));
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA) );
        ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config) );
        ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_AP, &ap_config) );
    } else {
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP) );
        ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_AP, &ap_config) );        
    }

    // Enable DNS (offer) for dhcp server
    dhcps_offer_t dhcps_dns_value = OFFER_DNS;
    dhcps_set_option_info(6, &dhcps_dns_value, sizeof(dhcps_dns_value));

    // Set custom dns server address for dhcp server
    dnsserver.u_addr.ip4.addr = htonl(MY_DNS_IP_ADDR);
    dnsserver.type = IPADDR_TYPE_V4;
    dhcps_dns_setserver(&dnsserver);

    xEventGroupWaitBits(wifi_repeater_event_group, REPEATER_CONNECTED_BIT, pdFALSE, pdTRUE, JOIN_TIMEOUT_MS / portTICK_PERIOD_MS);
    ESP_ERROR_CHECK(esp_wifi_start());

    if (strlen(ssid) > 0) {
        log_info("wifi_init_apsta finished.");
        log_info("connect to ap SSID: %s ", ssid);
    } else {
        log_warning("wifi_init_ap with default finished.");      
    }
}

void Wifi_repeaterEnableNAT()
{
#if IP_NAPT
    u32_t napt_netif_ip = MY_SERVER_IP_ADDR;
    ip_napt_enable(htonl(napt_netif_ip), 1);
    log_info("NAT is enabled");
#endif
}

void Wifi_startWifiRepeaterMode()
{
    Wifi_loadConfigWifiRepeater();
    Wifi_repeaterSetup();
    Wifi_repeaterInit(ssid, passwd, ap_ssid, ap_passwd);
    Wifi_getMacStr();
    // setProductId_defaultMac(); // set ProductId theo SN mạch ở nhà máy
    Wifi_repeaterEnableNAT();
}

/***********************************************/