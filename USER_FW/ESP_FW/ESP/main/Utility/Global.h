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
#include "freertos/queue.h"
#include "nvs_flash.h"
#include "driver/gpio.h"
#include "esp_wifi.h"
#include "driver/rmt.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    MODE_UNUSED = 0,
    MODE_WIFI_BLE_NORMAL = 1,
    MODE_WIFI_BLE_SENSOR = 2,
    MODE_WIFI_BLE_MESH_GATEWAY = 3,
    MODE_WIFI_BLE_MESH_NODE = 4,
    MODE_WIFI_ACTIVE_VOICE = 5,
    MODE_WIFI_REPEATER = 6,
    MAX_MODE
} modeSwitch_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define MODEL_SQUARE      "SQUARE"
// #define MODEL_RECTANGLE      "RECTANGLE"

#define DEVICE_NAME     "SMART_SWITCH_OXII"

#ifdef MODEL_SQUARE
#define MODEL_NAME      "VOICE_1_TOUCH_SQUARE_VER_4"
#else
#define MODEL_NAME      "VOICE_1_TOUCH_RECTANGLE_VER_4"
#endif

/*Hardware design by SMT*/
#define HARD_VER        (4) 
#define COMMON_VER      (3097)
#define VER_STRING      "3.0.9.7"
#define FIRM_VER        (3002)

#define MODEL_VER_4_VOICE_4_TOUCH_SQUARE            13
#define MODEL_VER_4_VOICE_1_TOUCH_SQUARE            14
#define MODEL_VER_4_NO_VOICE_4_TOUCH_SQUARE         15
#define MODEL_VER_4_NO_VOICE_1_TOUCH_SQUARE         16

#define MODEL_VER_NUMBER    MODEL_VER_4_VOICE_1_TOUCH_SQUARE     

#define CPU_CORE_0          0
#define CPU_CORE_1          1

#define PASSWORD_LEN        20
#define PRODUCT_ID_LEN      30
#define PASSWORD_PRODUCT    "OXII"

#define BLINK_ON            1
#define BLINK_OFF           0

#define LEN_MAC             6

/* Exported functions ------------------------------------------------------- */

}

#endif /*__GLOBAL_H*/
