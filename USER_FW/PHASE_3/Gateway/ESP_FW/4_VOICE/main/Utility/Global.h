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
    COM_MODE_WIFI_BLE = 1,
    COM_MODE_WIFI_REPEATER = 2,
    COM_MODE_BLE_MESH_NODE = 3,
    COM_MODE_BLE_MESH_GATEWAY = 4,
} ComMode_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define DEVICE_NAME "SMART_SWITCH_EURO_WINDOW"
#define MODEL_NAME "VOICE_4_TOUCH_SQUARE_EURO_WINDOW"

#define COMMON_VER (3073)
#define VER_STRING "3.0.7.3"
#define FIRM_VER (2073)

/*Hardware design by SMT*/
#define HARD_VER 4 

#define MODEL_VER3_VOICE_4_TOUCH_SQUARE_EW           13
#define MODEL_VER3_VOICE_1_TOUCH_SQUARE_EW           14
#define MODEL_VER3_NO_VOICE_4_TOUCH_SQUARE_EW        15
#define MODEL_VER3_NO_VOICE_1_TOUCH_SQAURE_EW        16

#define MODEL_VER_NUMBER    MODEL_VER3_VOICE_4_TOUCH_SQUARE_EW     

#define CPU_CORE_0 0
#define CPU_CORE_1 1

#define HTTP_PWD "Smarthiz"

#define PASSWORD_LEN 20
#define PRODUCT_ID_LEN 30

#define LED_SWITCH_BLINK_ON "[WIFI_STATE,2]"
#define LED_SWITCH_BLINK_OFF "[WIFI_STATE,0]"

#define NOT_REGISTER 0
#define HAD_REGISTER 1

/* Exported functions ------------------------------------------------------- */

}

#endif /*__GLOBAL_H*/
