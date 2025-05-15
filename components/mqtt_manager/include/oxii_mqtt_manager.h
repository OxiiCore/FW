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


// AWS MQTT Configuration
#define AWS_IOT_ENDPOINT "a900bu7wan57n-ats.iot.ap-southeast-1.amazonaws.com"
#define AWS_IOT_PORT 8883

/**
 * @brief Khởi tạo oxii mqtt manager
 */
void oxii_mqtt_manager_init(char *client_id);

// Đẩy trạng thái của Switch
void oxii_mqtt_publish_switch_status(uint8_t status);

// Kích hoạt bảo hành
void oxii_mqtt_publish_active_warranty(uint32_t mins);

// Xác nhận lập lịch thành công
void oxii_mqtt_publish_confirm_cronjob(uint8_t act, uint8_t idx, uint8_t status);

// Lấy giá trị của các bit được chỉ định trong event group
EventBits_t oxii_mqtt_event_get_bits(EventBits_t bits_to_get);

// Đặt bit trong event group
void oxii_mqtt_event_set_bits(EventBits_t bits_to_set);

// Xóa bit trong event group
void oxii_mqtt_event_clear_bits(EventBits_t bits_to_clear);

// Lấy handle của event group
EventGroupHandle_t oxii_mqtt_event_get_handle(void);

#ifdef __cplusplus
}
#endif