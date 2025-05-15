#pragma once

#include "esp_bit_defs.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OXII_MQTT_TOPIC_SWITCH              "W_SWITCH"       // Write switch: off/on
#define OXII_MQTT_TOPIC_SWITCH_LOCK_TOUCH   "lock_touch"     // Lock touch
#define OXII_MQTT_TOPIC_SWITCH_RESTORE_MODE "STATE_MODE"     // 0: always off, 1: always on, 2: restore previous state

#define OXII_MQTT_TOPIC_ACTIVE_WARRANTY  	"activeUse"

#define OXII_MQTT_TOPIC_CRONJOB_SET 	    "f_cronjob_setting"             // Topic này cho node không có ble mesh
#define OXII_MQTT_TOPIC_MESH_CRONJOB_SET 	"ble_mesh_f_cronjob_setting"    // Topic này cho node đã có ble mesh

// Event bits cho MQTT broker status (8 bits 0 - 7)
#define OXII_MQTT_EVT_CONNECTED_BIT        BIT0

// Event bits cho MQTT broker command (8 bits 8 - 16)
#define OXII_MQTT_EVT_W_SWITCH_ON_BIT      BIT8
#define OXII_MQTT_EVT_W_SWITCH_OFF_BIT     BIT9

#define OXII_MQTT_EVT_W_SWITCH_LOCK_BIT    BIT10
#define OXII_MQTT_EVT_W_SWITCH_UNLOCK_BIT  BIT11

// AWS MQTT Configuration
#define AWS_IOT_ENDPOINT "a900bu7wan57n-ats.iot.ap-southeast-1.amazonaws.com"
#define AWS_IOT_PORT 8883


ESP_EVENT_DECLARE_BASE(OXII_MQTT_EVENTS);
typedef enum {
    OXII_MQTT_EVT_UNKNOWN = 0,
    OXII_MQTT_EVT_CONNECTED,
    OXII_MQTT_EVT_DISCONNECTED,
    OXII_MQTT_EVT_SWITCH_CONTROL,
    OXII_MQTT_EVT_SWITCH_TOUCH,   
    OXII_MQTT_EVT_SWITCH_WAKEUP,        // Khởi động lại Switch luôn ON,OFF,restore trạng thái
    OXII_MQTT_EVT_WIFI_REPEATER,        // Tính năng Wifi repeater
} oxii_mqtt_events_t;

/**
 * @brief Khởi tạo oxii mqtt manager
 */
void oxii_mqtt_manager_init(char *client_id, esp_event_loop_handle_t evt_loop);

// Đẩy trạng thái của Switch
void oxii_mqtt_publish_switch_status(uint8_t status);

// Đẩy trạng thái khóa/mở cảm ứng
void oxii_mqtt_publish_switch_lock(uint8_t status);

// Kích hoạt bảo hành
void oxii_mqtt_publish_active_warranty(uint32_t mins);

// Xác nhận lập lịch thành công
void oxii_mqtt_publish_confirm_cronjob(uint8_t act, uint8_t idx, uint8_t status);

#ifdef __cplusplus
}
#endif
