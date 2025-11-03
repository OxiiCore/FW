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
#include <stdint.h>
#include "esp_system.h"
#include "esp_log.h"
#include "esp_vfs_dev.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_event_loop.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "lwip/opt.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include "gateway_config.h"
#include "WatchDog.h"
#include "SMT_Protocol.h"
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "voiceAuto.h"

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
extern char IP_Device[20];
extern Wifi_State wifiState;
extern ble_mesh_info_active info_active;
extern activeVoice_t active_voice;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool stateSmartRepeater = true;
char sta_repeater_ssid[32], sta_repeater_pw[32];
char ap_repeater_ssid[32], ap_repeater_pw[32];
uint8_t connect_count = 0;

/* FreeRTOS event group to signal when we are connected*/
EventGroupHandle_t wifi_repeater_event_group;
info_repeater_t info_repeater = {"none", "none", false, true, true, false};

/*******************************************************************************
 * Wifi Repeater Event
 ******************************************************************************/
static void wifi_repeater_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data)
{
  if (event_base == WIFI_EVENT) {
    switch(event_id) {
      case WIFI_EVENT_STA_START:
          esp_wifi_connect();
          break;
      case WIFI_EVENT_STA_CONNECTED:
          log_warning("WIFI_EVENT_STA_CONNECTED");
          time_waitConnect = true;
          break;
      case WIFI_EVENT_STA_DISCONNECTED:
          log_warning("WIFI_EVENT_STA_DISCONNECTED");
          wifiState = Wifi_State_Started;
          time_waitConnect = false;
          xEventGroupClearBits(wifi_repeater_event_group, WIFI_REPEATER_CONNECTED_BIT);
          break;
      case WIFI_EVENT_AP_STACONNECTED:
          connect_count++;
          log_warning("%d. connected", connect_count);
          break;
      case WIFI_EVENT_AP_STADISCONNECTED:
          connect_count--;
          log_warning("disconnected - %d remain", connect_count);
          break;
      default:
          break;
    }
  } else if (event_base == IP_EVENT) {
    switch(event_id) {
      case IP_EVENT_STA_GOT_IP:
          {
              ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
              log_info("IP_EVENT_STA_GOT_IP:" IPSTR, IP2STR(&event->ip_info.ip));
              sprintf(IP_Device, "%d.%d.%d.%d", IP2STR(&event->ip_info.ip));
              wifiState = Wifi_State_Got_IP;
              time_waitConnect = false;
              xEventGroupSetBits(wifi_repeater_event_group, WIFI_REPEATER_CONNECTED_BIT);
              MQTT_Start();
          }
          break;
      default:
          break;
    }
  }
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void Wifi_enableWifiBuffer()
{
    info_repeater.check_wifiRepeater = false;
    info_repeater.changeWifi_Buffer = true;
    Flash_saveInfoRepeater();
}

void Wifi_disableWifiBuffer()
{
    info_repeater.changeWifi_Buffer = false;
    info_repeater.check_wifiRepeater = true;
    Flash_saveInfoRepeater();
    // khi hủy bộ đệm để cấu hình wifi thì hủy tất cả những bộ đệm liên quan
    info_active.bleMesh_bufConfigWifi = false;
	BLE_Mesh_saveInfoActive();
    // Voice feature removed
    // active_voice.bufConfigWifi = false;
    // FlashHandler_saveActiveVoice();
}

void Wifi_saveConfigWifiRepeater()
{
    strcpy(info_repeater.WifiRepeater_Name, g_new_ssid);
    strcpy(info_repeater.WifiRepeater_Password, g_new_pwd);
    Flash_saveInfoRepeater();
}

void Wifi_setModeSwitchDefault()
{
    info_repeater.checkFactoryDefault = false;
    info_repeater.check_wifiRepeater = false;
	Flash_saveInfoRepeater();
    BLE_Mesh_comMode(true);
    ESP_resetChip();
}

void Wifi_changeModeWifi(bool state)
{
    if (isHardReset)
    {
        log_error("Hard Reset is running");
		return;
    }
    else if (isWifiCofg || info_repeater.checkFactoryDefault) 
	{
		log_error("Config wifi is running,don't change wifi repeater");
		return;
    }
    else if(info_repeater.check_wifiRepeater && state)
    {
        log_error("Wifi Repeater Is Running");
        MQTT_PublishWifiRepeaterState(1, REPEATER_ON);
        return;
    }
    else if(!info_repeater.check_wifiRepeater && !state)
    {
        log_error("Wifi Normal Is Running");
        MQTT_PublishWifiRepeaterState(1, REPEATER_OFF);
        return;
    }
    else if(info_repeater.check_wifiRepeater && !state)
    {
        log_warning(" --> Disable Wifi Repeater");
        info_repeater.check_wifiRepeater = false;
        Flash_saveInfoRepeater();
        MQTT_PublishWifiRepeaterState(1, REPEATER_OFF);
        // tắt repeater thì khôi phục ble mesh
        BLE_Mesh_comMode(true);
    }
    else if(!info_repeater.check_wifiRepeater && state)
    {
        log_warning(" --> Enable Wifi Repeater");
        info_repeater.check_wifiRepeater = true;
        Flash_saveInfoRepeater();
        MQTT_PublishWifiRepeaterState(1, REPEATER_ON);
        // đã chạy repeater thì không chạy ble mesh
        BLE_Mesh_comMode(false);
    }
    ESP_resetChip();
}

void Wifi_activeSmartRepeater()
{
    if (isHardReset || isWifiCofg || info_repeater.checkFactoryDefault) return;
    log_warning("Active Smart Repeater");
    Wifi_changeModeWifi(false);
}

void Wifi_changeStateSmartRepeater(bool state)
{
    char buf[10] = "";
    if (stateSmartRepeater && state)
    {
        log_warning("Smart repeater is running");
        sprintf(buf, "%d", SMART_REPEATER_ON);
    }
    else if (stateSmartRepeater && !state)
    {
        log_warning("Disable smart repeater");
        stateSmartRepeater = false;
        Flash_saveSmartRepeater();
        sprintf(buf, "%d", SMART_REPEATER_OFF);
    }
    else if (!stateSmartRepeater && state)
    {
        log_warning("Enable smart repeater");
        stateSmartRepeater = true;
        Flash_saveSmartRepeater();
        sprintf(buf, "%d", SMART_REPEATER_ON);
    }
    else if (!stateSmartRepeater && !state)
    {
        log_warning("Smart repeater don't run");
        sprintf(buf, "%d", SMART_REPEATER_OFF);
    }
    MQTT_PublishDataCommon(buf, PROPERTY_CODE_SMART_REPEATER);
}

void Wifi_updateStateWifiRepeater()
{
    char buf[10] = "";
    if(info_repeater.check_wifiRepeater) 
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

/*******************************************************************************
 * Wifi Repeater Init
 ******************************************************************************/
void Wifi_Repeater_Initialize()
{
    char ap_ssid_temp[50] = "Smarthiz-";
    strcpy(sta_repeater_ssid, info_repeater.WifiRepeater_Name);
    strcpy(sta_repeater_pw, info_repeater.WifiRepeater_Password);
    strcat(ap_ssid_temp, sta_repeater_ssid);
    strcpy(ap_repeater_ssid, ap_ssid_temp);
    strcpy(ap_repeater_pw, sta_repeater_pw);
}

void Wifi_repeaterSetParam(const char* ssid, const char* passwd, const char* ap_ssid, const char* ap_passwd)
{
    wifi_repeater_event_group = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_repeater_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_repeater_event_handler, NULL));
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    /* ESP WIFI CONFIG */
    wifi_config_t sta_config = {0};
    wifi_config_t ap_config = {
        .ap = {
            .channel = 0,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .ssid_hidden = 0,
            .max_connection = 8,
            .beacon_interval = 100,
        }
    };
    
    strcpy((char*)ap_config.ap.ssid, (const char*)ap_ssid);

    if (strlen(ssid) > 0) 
    {
        strcpy((char*)sta_config.sta.ssid, (const char*)ssid);
        strcpy((char*)sta_config.sta.password, (const char*)passwd);

        if (strlen(ap_passwd) < 8) {
            ap_config.ap.authmode = WIFI_AUTH_OPEN;
        }
        else {
            strcpy((char*)ap_config.ap.password, (const char*)ap_passwd);
        }

        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_config));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    } 
    else
    {
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    }

    // Enable DNS (offer) for dhcp server
    // dhcps_offer_t dhcps_dns_value = OFFER_DNS;
    // dhcps_set_option_info(6, &dhcps_dns_value, sizeof(dhcps_dns_value));

    // Set custom dns server address for dhcp server
    // ip_addr_t dnsserver;
    // dnsserver.u_addr.ip4.addr = ipaddr_addr(MY_DNS_IP_ADDR);
    // dnsserver.type = IPADDR_TYPE_V4;
    // dhcps_dns_setserver(&dnsserver);

    xEventGroupWaitBits(wifi_repeater_event_group, REPEATER_CONNECTED_BIT, pdFALSE, pdTRUE, JOIN_TIMEOUT_MS / portTICK_PERIOD_MS);
    ESP_ERROR_CHECK(esp_wifi_start());

    if (strlen(ssid) > 0) {
        log_info("Wifi init mode STA-AP finished");
        log_info("Connect to SSID: %s", ssid);
        log_info("Soft AP name: %s", ap_ssid);
    }
    else {
        log_info("Wifi init soft-AP with default finished");
    }

    Wifi_getMacStr();
}

void Wifi_repeaterEnableNapt()
{
#if IP_NAPT
    u32_t napt_netif_ip = ipaddr_addr(MY_SERVER_IP_ADDR);
    ip_napt_enable(napt_netif_ip, 1);
    log_info("NAPT was activity");
#endif
}

void Wifi_repeaterStart()
{
    Wifi_repeaterSetParam(sta_repeater_ssid, sta_repeater_pw, ap_repeater_ssid, ap_repeater_pw);
    Wifi_repeaterEnableNapt();
    log_warning("Start Wifi Repeater Success");
}

/*******************************************************************************
 * Flash Functions
 ******************************************************************************/
bool Flash_saveInfoRepeater()
{
    if (FlashHandler_setData(NAMESPACE_WIFI_REPEATER, KEY_WIFI_REPEATER, &info_repeater, sizeof(info_repeater))) {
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
    if (FlashHandler_setData(NAMESPACE_WIFI_REPEATER, KEY_SMART_REPEATER, &stateSmartRepeater, sizeof(stateSmartRepeater))) {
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
    FlashHandler_getData(NAMESPACE_WIFI_REPEATER, KEY_WIFI_REPEATER, &info_repeater);
    log_warning("Repeater_Name: %s, Repeater_PW: %s, Wifi_Mode: %d, State_Default: %d, Factory_Default: %d, Wifi_Buffer: %d", info_repeater.WifiRepeater_Name, 
                                                                                                                            info_repeater.WifiRepeater_Password,
                                                                                                                            info_repeater.check_wifiRepeater,
                                                                                                                            info_repeater.checkStateWifiDefault,
                                                                                                                            info_repeater.checkFactoryDefault,
                                                                                                                            info_repeater.changeWifi_Buffer);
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

/***********************************************/