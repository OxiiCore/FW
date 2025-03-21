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
} mode_socket_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define DEVICE_NAME     "SMART_SOCKET_OXII"
#define MODEL_NAME      "2_TOUCH_RECTANGLE_VER_2"

/*Hardware design by SMT*/
#define HARD_VER        (2) 
#define COMMON_VER      (3001)
#define VER_STRING      "3.0.0.1"
#define FIRM_VER        (2001)

#define MODEL_VER2_2_TOUCH_RECTANGLE    2

#define MODEL_VER_NUMBER    MODEL_VER2_2_TOUCH_RECTANGLE     

#define CPU_CORE_0          0
#define CPU_CORE_1          1

#define PASSWORD_LEN        20
#define PRODUCT_ID_LEN      30
#define PASSWORD_PRODUCT    "OXII"

/* Exported functions ------------------------------------------------------- */

}

#endif /*__GLOBAL_H*/
