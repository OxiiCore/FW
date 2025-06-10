#pragma once

#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "oxii_common.h"
#include "oxii_database.h"
#include "oxii_rtc_time.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_version.h"
#include "oxii_button_led.h"
#include "oxii_app_mpack_data.h"

#if defined(OXII_SUPPORT_VOICE)
#include "oxii_voice.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Exported macro ------------------------------------------------------------*/

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Giao tiếp MQTT (Chỉ có gateway node)
void oxii_app_node_task(void *args);

#ifdef __cplusplus
}
#endif
