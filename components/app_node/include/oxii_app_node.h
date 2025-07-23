#pragma once

#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"

#include "oxii_common.h"
#include "oxii_radio_event.h"
#include "oxii_wifi_manager.h"
#include "oxii_mqtt_manager.h"
#include "oxii_ota_manager.h"
#include "oxii_database.h"
#include "oxii_rtc_time.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_version.h"
#include "oxii_button_led.h"
#include "oxii_app_mpack_data.h"
#include "oxii_network_config.h"

#if defined(OXII_SUPPORT_VOICE)
#include "oxii_voice.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Exported macro ------------------------------------------------------------*/

/* Extern Variables ----------------------------------------------------------*/
// Biến quản lý BLE Mesh
extern oxii_mesh_node_prov_t node_prov;

// Biến quản lý Cronjob
extern oxii_cron_job_t cronjob_list[OXII_CRONJOB_MAX_LENGTH];
extern SemaphoreHandle_t cronjob_semaphore;

// Biến quản lý Button và Label
extern oxii_button_command_t button_cmd;

/* Exported Functions --------------------------------------------------------*/
// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Giao tiếp MQTT (Chỉ có gateway node)
void oxii_app_node_task(void *args);

void node_cronjob_task(void *args);

#ifdef __cplusplus
}
#endif
