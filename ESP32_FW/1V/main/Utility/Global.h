/**
 ******************************************************************************
 * @file    Global.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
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
typedef enum
{
    COM_MODE_WIFI,
    COM_MODE_BLE,
}ComMode_t;

/* Extern variables ----------------------------------------------------------*/
extern ComMode_t g_comMode;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define DEVICE_NAME "SMARTHIZ_SMART_SWITCH"
#define MODEL_NAME "SMT_FW_VOICE_1_TOUCH"

#define COMMON_VER (3046)
#define VER_STRING "3.0.4.6"
#define FIRM_VER (2046)

/*Hardware design by MKP*/
#define HARD_VER 2  

#define PARTITION_IRDATA "irdata"

#define MODEL_VER_MCU_RA_VOICE_4_NUT    1
#define MODEL_VER_MCU_RA_VOICE_1_NUT    2
#define MODEL_VER_MCU_MSP_4_NUT         3
#define MODEL_VER_MCU_MSP_1_NUT         4

#define MODEL_VER_NUMBER    MODEL_VER_MCU_RA_VOICE_1_NUT     

#define NO_DEFINE_SERVER

#define HTTP_PWD "Smarthiz"
#define PASSWORD_LEN 20
#define PRODUCT_ID_LEN 30

#define LED_SWITCH_BLINK_ON "[WIFI_STATE,2]"
#define LED_SWITCH_BLINK_OFF "[WIFI_STATE,0]"

#define NOT_REGISTER 0
#define HAD_REGISTER 1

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

}

#endif /* __GLOBAL_H */
