/**
 ******************************************************************************
 * @file    Global.h
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/

#ifndef __GLOBAL_H
#define __GLOBAL_H

/* Includes ------------------------------------------------------------------*/
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_log.h"
#include <sys/time.h>
#include <esp_err.h>
#include <esp_wifi.h>
#include <nvs.h>
#include <time.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>  
#include <cJSON.h>

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    MODE_UNUSED = 0,
    MODE_WIFI_BLE_NORMAL = 1,
    MODE_WIFI_BLE_MESH_NODE = 4,
    MAX_MODE
} modeSwitch_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define DEVICE_NAME     "SENSOR_RADAR"
#define MODEL_NAME      "OXII_SENSOR_RADAR_V1_1"

#define COMMON_VER      (3071)
#define VER_STRING      "3.0.7.1"
#define FIRM_VER        (2071)

/*Hardware design by SMT*/
#define HARD_VER                        1 

#define MODEL_VER_1_1_SENSOR_RADAR      1

#define MODEL_VER_NUMBER                MODEL_VER_1_1_SENSOR_RADAR     

#define CPU_CORE_0          0
#define CPU_CORE_1          1

#define PASSWORD_DEVICE     "OXII"

#define PASSWORD_LEN        20
#define PRODUCT_ID_LEN      30

/* Exported functions ------------------------------------------------------- */

#endif /*__GLOBAL_H*/
