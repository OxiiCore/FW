#pragma once

#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "oxii_database.h"
#include "oxii_radio_event.h"
#include "oxii_wifi_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_common.h"
#include "oxii_mqtt_manager.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_version.h"
#include "oxii_button_led.h"
#include "oxii_app_mpack_data.h"
#include "oxii_network_config.h"
#include "oxii_network_quality.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported macro ------------------------------------------------------------*/
#define MAX_DEVICE_ON_BLE_MESH        OXII_MAX_NETWORK_SIZE     // Sử dụng config mới để hỗ trợ 100 nodes     

/* Exported Functions --------------------------------------------------------*/
// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Giao tiếp MQTT (Chỉ có gateway node)
void oxii_app_gateway_task(void *args);

// Helper function để lưu danh sách node vào flash database
void save_node_list_to_database(void);

#ifdef __cplusplus
}
#endif
