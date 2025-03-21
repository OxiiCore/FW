/**
 ******************************************************************************
 * @file    Global.h
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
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
#define DEVICE_NAME "SMART_SOCKET"
#define MODEL_NAME "SOCKET_2_TOUCH_RECTANGLE"

#define COMMON_VER (3001)
#define VER_STRING "3.0.0.1"
#define FIRM_VER (2001)

/*Hardware design by SMT*/
#define HARD_VER 1 

#define MODEL_VER1_2_TOUCH_RECTANGLE        1

#define MODEL_VER_NUMBER    MODEL_VER1_2_TOUCH_RECTANGLE     

#define CPU_CORE_0 0
#define CPU_CORE_1 1

#define HTTP_PWD "Smarthiz"

#define PASSWORD_LEN 20
#define PRODUCT_ID_LEN 30

/* Exported functions ------------------------------------------------------- */

#endif /*__GLOBAL_H*/
