/**
 ******************************************************************************
 * @file    Smarthome_HT_Gateway_W\main\Global.h
 * @author  Makipos Co.,LTD.
 * @version 1.0
 * @date    Sep 25, 2017
 * @brief   
 * @history
 ******************************************************************************/


#ifndef __GLOBAL_H
#define __GLOBAL_H

/* Includes ------------------------------------------------------------------*/
#include "esp_system.h"
#include "esp_log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
extern "C" {
/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define DEVICE_NAME "SMARTHIZ_SMART_SWITCH"
#define MODEL_NAME "SMT_FW_VOICE_1_TOUCH"

#define COMMON_VER (3025)
#define VER_STRING "3.0.2.5"
#define FIRM_VER (2025)
/*Hardware design by MKP*/
#define HARD_VER 2

#define PARTITION_IRDATA "irdata"

#define   MODEL_VER_MCU_RA_VOICE_4_NUT  1
#define   MODEL_VER_MCU_RA_VOICE_1_NUT  2
#define   MODEL_VER_MCU_MSP_4_NUT  3
#define   MODEL_VER_MCU_MSP_1_NUT  4

#define MODEL_VER_NUMBER MODEL_VER_MCU_RA_VOICE_1_NUT     


/*****define server*****/
// #define SERVER_MAKIPOS   
// #define SERVER_TECOMEN
#define DISABLE_SERVER_MKP
#define NO_DEFINE_SERVER

#define HTTP_PWD "Smarthiz"
#define PASSWORD_LEN 20
#define PRODUCT_ID_LEN 30

#define LED_SWITCH_BLINK_ON "[WIFI_STATE,2]"
#define LED_SWITCH_BLINK_OFF "[WIFI_STATE,0]"

typedef enum
{
    COM_MODE_WIFI,
    COM_MODE_BLE,
}ComMode_t;
#define NOT_REGISTER 0
#define HAD_REGISTER 1
extern ComMode_t g_comMode;

#ifdef NO_DEFINE_SERVER
#define URL_GET_TOCKEN ""
#define URL_RELATIONS ""
#define URL_SCHEDULE ""
#define URL_CHECK_UPDATE ""
#define URL_PRE_OTA_DOWNLOAD_LINK ""
#define URL_DEVICE_INFO ""
#define MQTT_SERVER ""
#define DEVICE_TYPE_STR ""
#define DEVICE_TYPE_MCU_STR ""
#define DEVICE_TYPE_MCU_STR_VOICE ""
#define DEVICE_TYPE_ID ""
#define DEVICE_TYPE_ID_AWS MODEL_VER_NUMBER
#endif

// API URL
#ifdef SERVER_MAKIPOS
#define URL_GET_TOCKEN  "http://smarthome.test.makipos.net:3028/devices/authentication"
#define URL_RELATIONS   "http://smarthome.test.makipos.net:3028/relations"
#define URL_SCHEDULE    "http://smarthome.test.makipos.net:3028/devices-schedule"
#define URL_CHECK_UPDATE    "http://smarthome.test.makipos.net:3028/update-device"
#define URL_PRE_OTA_DOWNLOAD_LINK "http://smarthome.test.makipos.net:3028/update-device-static/"
#define URL_DEVICE_INFO "http://smarthome.test.makipos.net:3028/devices"

#define MQTT_SERVER "smarthome.test.makipos.net"

#if (MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_4_NUT)
#define DEVICE_TYPE_STR "SRT_SW_4_VOICE_AWS_esp"
#define DEVICE_TYPE_MCU_STR "SRT_SW_4_VOICE_AWS_mcu"
#define DEVICE_TYPE_ID "625e7fdc16e1380007f7196b"
#define DEVICE_TYPE_ID_AWS  44
#elif (MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_1_NUT)
#define DEVICE_TYPE_STR "SRT_SW_1_VOICE_AWS_esp"
#define DEVICE_TYPE_MCU_STR "SRT_SW_1_VOICE_AWS_mcu"
#define DEVICE_TYPE_ID "6267d075492231000746f9d5"
#define DEVICE_TYPE_ID_AWS  45
#elif (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_4_NUT)
#define DEVICE_TYPE_STR "SRT_SW_4_AWS_esp"
#define DEVICE_TYPE_MCU_STR "SRT_SW_4_AWS_mcu"
#define DEVICE_TYPE_ID "6274c35e4922310007486e01"
#define DEVICE_TYPE_ID_AWS  47
#elif (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_1_NUT)
#define DEVICE_TYPE_STR "SRT_SW_1_AWS_esp"
#define DEVICE_TYPE_MCU_STR "SRT_SW_1_AWS_mcu"
#define DEVICE_TYPE_ID "6274c8d94922310007486fd7"
#define DEVICE_TYPE_ID_AWS  46
#endif
#endif

#ifdef SERVER_TECOMEN
#define URL_GET_TOCKEN  "http://360server.karofi.com:3028/devices/authentication"
#define URL_RELATIONS   "http://360server.karofi.com:3028/relations"
#define URL_SCHEDULE    "http://360server.karofi.com:3028/devices-schedule"
#define URL_CHECK_UPDATE    "http://360server.karofi.com:3028/update-device"
#define URL_PRE_OTA_DOWNLOAD_LINK "http://360server.karofi.com:3028/update-device-static/"
#define URL_DEVICE_INFO "http://360server.karofi.com:3028/devices"

#define MQTT_SERVER "360server.karofi.com"

#define DEVICE_TYPE_STR "SRT_SW_AWS_esp"
#define DEVICE_TYPE_MCU_STR "SRT_SW_AWS_mcu"
#define DEVICE_TYPE_MCU_STR_VOICE "SRT_SW_AWS-mcu-voice"
#define DEVICE_TYPE_ID ""
#define DEVICE_TYPE_ID_AWS  

#endif

}

#endif /* __GLOBAL_H */
