#pragma once

#include "esp_bit_defs.h"
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OXII_MQTT_QoS   0

#define OXII_MQTT_VERSION_OXII       "oxii"          // Dành cho phiên bản mạng mesh mới
#define OXII_MQTT_VERSION_SMARTHIZ   "smarthiz"      // Dành cho phiên bản điều khiển cũ dưới 4000



#define OXII_MQTT_TOPIC_SWITCH              "W_SWITCH"       // Write switch: off/on
#define OXII_MQTT_TOPIC_SWITCH_LOCK_TOUCH   "lock_touch"     // Lock touch
#define OXII_MQTT_TOPIC_SWITCH_RESTORE_MODE "STATE_MODE"     // 0: always off, 1: always on, 2: restore previous state
#define OXII_MQTT_TOPIC_WIFI_INFO           "wifi_info"     
#define OXII_MQTT_TOPIC_RSSI                "rssi"
#define OXII_MQTT_TOPIC_ACTIVE_WARRANTY  	"activeUse"
#define OXII_MQTT_TOPIC_DEVICE_INFO         "f_version"
#define OXII_MQTT_TOPIC_IR_CONFIG           "saveNonAcIR"    // Topic đẩy các lệnh IR
#define OXII_MQTT_TOPIC_CHECK_ALIVE         "Check_Alive"

// #define OXII_MQTT_TOPIC_CRONJOB_SET 	    "f_cronjob_setting"             // Topic này cho node không có ble mesh
// #define OXII_MQTT_TOPIC_MESH_CRONJOB_SET 	"ble_mesh_f_cronjob_setting"    // Topic này cho node đã có ble mesh
// #define OXII_MQTT_TOPIC_MESH_VOICE_SETTING  "f_voice_setting"               // Topic cài đặt các lệnh điều khiển theo voice

// Topic đẩy thông tin của Mesh Gateway lên
#define OXII_MQTT_TOPIC_MESH_CONFIRM_ROLE   "bleMeshGateway"
#define OXII_MQTT_TOPIC_MESH_GET_LIST_NODE  "bleMeshGetListNode"
#define OXII_MQTT_TOPIC_MESH_LIST_NODE_INFO "bleMeshListNode"

#define OXII_MQTT_TOPIC_MESH_CONTROL        "bleMeshControl"     // Gửi lệnh TID lên server
#define OXII_MQTT_TOPIC_MESH_CONFIRM_PROV   "provisioning_mesh"

#define OXII_MQTT_TOPIC_OTA_UPDATE          "UF" // Update Firmware
#define OXII_MQTT_TOPIC_PROGRESS_UPDATE_FW  "processUpdateFirmware"
#define OXII_MQTT_TOPIC_VERSION_FW          "f_version"
#define OXII_MQTT_TOPIC_UPDATE_MODEL        "model"

#define OXII_MQTT_TOPIC_MESH_WIFI_WAKEUP    "bleMeshWifiWakeUp"
#define OXII_MQTT_TOPIC_MESH_INFO           "bleMeshInfo"


// AWS MQTT Configuration
// Đây là END-POINT của STG, bản PRODUCT sẽ khác
#define AWS_IOT_ENDPOINT "mqtts://a900bu7wan57n-ats.iot.ap-southeast-1.amazonaws.com:8883"

typedef struct {
    char device_id[20];     // Serial number
    char cp_id[5];          // index
    char func_name[32];     // Function Name
} oxii_mqtt_topic_info_t;

typedef struct {
    char protocol[16];      // Protocol: "SONY", "NEC", etc.
    uint8_t bits;           // Number of bits: 12, 32, etc.
    char data[512];         // IR data string: "0x070/KHOME,0x070/KMENU,..."
    uint8_t repeat;         // Repeat count: 1, 2, etc.
    uint8_t status;         // Status: 0 = disable, 1 = enable
    char model_name[32];    // Model name: "SONY_RM_839"
} oxii_ir_data_t;

// Struct đơn giản cho IR command từ MQTT
typedef struct {
    char protocol[16];      // Protocol name: "SAMSUNG", "NEC", etc.
    uint32_t data;          // IR code: 0xE0E06798
    uint8_t bits;           // Number of bits: 32
    uint8_t repeat;         // Repeat count: 0, 1, 2...
} oxii_ir_cmd_t;

typedef struct {
    size_t len;
    uint8_t data[700];
} oxii_mqtt_event_data_t;

ESP_EVENT_DECLARE_BASE(OXII_MQTT_EVENTS);
typedef enum {
    OXII_MQTT_EVT_UNKNOWN = 0,
    OXII_MQTT_EVT_CONNECTED,
    OXII_MQTT_EVT_DISCONNECTED,
    OXII_MQTT_EVT_SWITCH_CONTROL,
    OXII_MQTT_EVT_SWITCH_CONTROL_ELEMENT,
    OXII_MQTT_EVT_LOCK_TOUCH,   
    OXII_MQTT_EVT_SWITCH_WAKEUP,        // Khởi động lại Switch luôn ON,OFF,restore trạng thái
    OXII_MQTT_EVT_WIFI_REPEATER,        // Tính năng Wifi repeater
    OXII_MQTT_EVT_IR_CONFIG,            // Server gửi cấu hình IR (dữ liệu phức tạp)
    OXII_MQTT_EVT_IR_SEND,              // Server gửi lệnh IR đơn giản (IRsend)
    OXII_MQTT_EVT_OTA_UPDATE,           // Server gửi lệnh OTA update
    OXII_MQTT_EVT_MESH_WIFI_WAKEUP,     // Server gửi lệnh Wifi Wakeup
    OXII_MQTT_EVT_MESH_INFO,            // Server gửi thông tin mạng mesh
    OXII_MQTT_EVT_MESH_GET_LIST_NODE,   // BE yêu cầu gửi danh sách các node trong mạng mesh
    OXII_MQTT_EVT_MESH_SET_CRONJOB,     // BE yêu cầu gửi danh sách các cronjob trong mạng mesh
    OXII_MQTT_EVT_MESH_TID_ONOFF,       // Server gửi lệnh điều khiển
    OXII_MQTT_EVT_MESH_TID_SETTING,     // Server gửi lệnh cài đặt
    OXII_MQTT_EVT_MESH_COMMAND_TID,     // Server gửi lệnh có TID
} oxii_mqtt_events_t;

/**
 * @brief Khởi tạo oxii mqtt manager
 */
void oxii_mqtt_manager_init(char *client_id, esp_event_loop_handle_t evt_loop);

// Đẩy trạng thái nút nhấn của mạng Mesh
void oxii_mqtt_publish_mesh_switch_status(uint16_t addr, uint8_t onoff);


// Đẩy trạng thái của Switch
void oxii_mqtt_publish_switch_status(uint8_t id, uint8_t status);

// Đẩy trạng thái khóa/mở cảm ứng
void oxii_mqtt_publish_switch_lock(uint8_t status);

// Kích hoạt bảo hành
void oxii_mqtt_publish_active_warranty(uint32_t mins);


// Đẩy thông tin về Access Point
void oxii_mqtt_publish_ap_info(char *ssid, char *mac, char *ip);

// Đẩy thông tin về RSSI
void oxii_mqtt_publish_rssi(int8_t value);

// Đẩy thông tin về Device Information
void oxii_mqtt_publish_device_info(char *sn, char *hw_version, 
                                    char *common_version, char *fw_version, 
                                    char *mcu_version, char *mcu2_version);

// Gateway gửi xác nhận rằng Node đã nhận được nội dung TID lên MQTT
void oxii_mqtt_publish_mesh_confirm_tid(uint16_t addr, uint8_t tid, uint8_t confirm);

// Gateway gửi xác nhận rằng Node đã nhận được nội dung group lên MQTT
void oxii_mqtt_publish_mesh_confirm_group(uint16_t addr, uint16_t group, uint8_t confirm);

void oxii_mqtt_publish_mesh_confirm_connect_multi(uint16_t addr, uint16_t group, uint8_t confirm);

// Xác nhận thiết bị đang hoạt động
void oxii_mqtt_publish_confirm_alive(void);

// Xác nhận vai trò của Node trong mạng Mesh
void oxii_mqtt_publish_mesh_confirm_role(char *net_key, char *app_key, uint16_t addr, uint8_t role);

// Xác nhận mạng mesh đã được cấp phát thành công
void oxii_mqtt_publish_mesh_confirm_provision_state(char *net_key, char *app_key, bool state);

// Đẩy danh sách node mà gateway quản lý (gồm cả gateway)
//[{"addr":[100,101],"ttl":[5,4],"rssi":[-50,-60],"state":[0,1]}] 
void oxii_mqtt_publish_mesh_list_node_info(char *net_key, char *app_key, time_t time_stamp, 
                                         uint8_t num_of_node, char *list_node);

void oxii_mqtt_publish_mesh_tid_msg(char *net_key, char *app_key, uint8_t tid,
                                    int32_t value, uint16_t addr);

// Đẩy trạng thái OTA
void oxii_mqtt_publish_state_update_firmware(char *data_send);

// Đẩy thông tin version firmware
void oxii_mqtt_publish_version_firmware(uint16_t hardver, uint16_t commonVer, uint16_t firmver, uint16_t mcuFirmver, uint16_t mcu2Firmver);

// Đẩy thông tin model
void oxii_mqtt_publish_model(uint8_t localId, uint8_t model);

/**
 * @brief Parse JSON string chứa dữ liệu IR config
 * @param json_str Chuỗi JSON đầu vào
 * @param ir_data Struct đầu ra chứa dữ liệu đã parse
 * @return true nếu parse thành công, false nếu thất bại
 */
bool oxii_ir_data_parse(const char *json_str, oxii_ir_data_t *ir_data);

/**
 * @brief Parse JSON string từ MQTT thành ir_cmd struct đơn giản
 * @param json_str Chuỗi JSON đầu vào (format: {"d":{"Protocol":"SAMSUNG","Data":"0xE0E06798","Bits":32,"Repeat":0}})
 * @param ir_cmd Struct đầu ra chứa IR command đã parse
 * @return true nếu parse thành công, false nếu thất bại
 */
bool oxii_ir_cmd_parse(const char *json_str, oxii_ir_cmd_t *ir_cmd);

#ifdef __cplusplus
}
#endif
