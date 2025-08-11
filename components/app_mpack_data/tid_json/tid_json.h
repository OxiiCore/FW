#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

// On/Off sẽ có danh sách
// Còn khác TID khác chỉ có 1 Address
typedef struct {
    uint8_t tid;
    uint16_t addr[100];  // Danh sách địa chỉ, tối đa 100 nodes
    uint8_t cmd[100];    // Danh sách lệnh, tối đa 100 lệnh (mỗi lệnh 1 byte)
    uint8_t count;       // Số lượng phần tử thực tế
} oxii_mqtt_mesh_tid_onoff_t;

typedef struct {
    uint8_t tid;
    uint16_t addr;      // Địa chỉ nhận
    char cmd[200]; 
    uint8_t cmd_length; 
} oxii_mqtt_mesh_tid_setting_t;

//Nội dung data: {"d":{"adr":"4649","wifi_wakeUp":1}}
typedef struct {
    uint16_t addr;      // Địa chỉ nhận
    uint8_t wifi_wakeup; 
} oxii_mqtt_mesh_wifi_wakeup_t;

// Nội dung data: {"d":{"adr":5133,"property":"bleMesh_configGroup","info":{"act":1,"lid":[1],"group":49152}}}
typedef struct {
    uint16_t addr;      // Địa chỉ nhận
    char property[32];  // Tên property
    uint8_t act;        // Trạng thái (cho bleMesh_configGroup)
    uint8_t lid[4];    // Danh sách ID (cho bleMesh_configGroup)
    uint16_t group;     // Group (cho bleMesh_configGroup)
    // Thêm cho group_bleMesh
    uint8_t t;
    uint16_t u;
    uint8_t v;
    // Thêm cho IRhvac
    char vendor[16];
    char power[16];
    char mode[16];
    char temp[16];
    char fan_speed[16];
    char swing_h[16];
    char swing_v[16];
    // Thêm cho IRsend
    char protocol[16];
    char data[16];
    uint8_t bits;
    uint8_t repeat;
} oxii_mqtt_mesh_info_t;

// Cầu trúc đơn giản cho IRhvac
typedef struct {
    uint16_t addr;
    uint8_t vendor;
    uint8_t power;
    uint8_t mode;
    uint8_t temp;
    uint8_t fan_speed;
    uint8_t swing_h;
    uint8_t swing_v;
} oxii_mqtt_mesh_ir_hvac_t;

// Cấu trúc đơn giản cho IRsend
typedef struct {
    uint16_t addr;
    uint8_t protocol;
    uint32_t data;
    uint8_t bits;
    uint8_t repeat;
} oxii_mqtt_mesh_ir_send_t;

// Tạo mapping từ chuỗi sang số cho vendor
typedef enum {
    VENDOR_UNKNOWN = 0,
    VENDOR_DAIKIN = 1,
    VENDOR_PANASONIC = 2,
    VENDOR_LG = 3,
    VENDOR_SAMSUNG = 4,
    VENDOR_TCL = 5,
    VENDOR_TOSHIBA = 6,
    VENDOR_WHIRLPOOL = 7,
    VENDOR_GREE = 8,
    VENDOR_MIDEA = 9,
    VENDOR_FUJITSU = 10,
    VENDOR_HITACHI = 11,
    VENDOR_SANYO = 12,
    VENDOR_FUNIKI = 13,
    VENDOR_ELECTRA = 14,
    VENDOR_MAX = 15,
} oxii_mqtt_mesh_ir_vendor_t;

// Định nghĩa mode
typedef enum {
    MODE_UNKNOWN = 0,
    MODE_COOL = 1,
    MODE_HEAT = 2,
    MODE_DRY = 3,
    MODE_FAN = 4,
    MODE_AUTO = 5,
} oxii_mqtt_mesh_ir_mode_t;

// Định nghĩa fan_speed
typedef enum {
    FAN_SPEED_UNKNOWN = 0,
    FAN_SPEED_LOW = 1,
    FAN_SPEED_MEDIUM = 2,
    FAN_SPEED_HIGH = 3,
} oxii_mqtt_mesh_ir_fan_speed_t;

// Định nghĩa swing_h
typedef enum {
    SWING_H_UNKNOWN = 0,
    SWING_H_OFF = 1,
    SWING_H_ON = 2,
} oxii_mqtt_mesh_ir_swing_h_t;

// Định nghĩa swing_v
typedef enum {
    SWING_V_UNKNOWN = 0,
    SWING_V_OFF = 1,
    SWING_V_ON = 2,
} oxii_mqtt_mesh_ir_swing_v_t;

// Định nghĩa power
typedef enum {
    POWER_UNKNOWN = 0,
    POWER_ON = 1,
    POWER_OFF = 2,
} oxii_mqtt_mesh_ir_power_t;


// Định nghĩa protocol
typedef enum {
    PROTOCOL_UNKNOWN = 0,
    PROTOCOL_SAMSUNG = 1,
    PROTOCOL_PANASONIC = 2,
    PROTOCOL_LG = 3,
    PROTOCOL_TCL = 4,
    PROTOCOL_TOSHIBA = 5,
    PROTOCOL_WHIRLPOOL = 6,
    PROTOCOL_GREE = 7,
    PROTOCOL_MIDEA = 8,
    PROTOCOL_FUJITSU = 9,
    PROTOCOL_HITACHI = 10,
    PROTOCOL_SANYO = 11,
    PROTOCOL_FUNIKI = 12,
    PROTOCOL_ELECTRA = 13,
    PROTOCOL_MAX = 14,
} oxii_mqtt_mesh_ir_protocol_t;

// Nội dung data: {"tid":0,"cmd":[16,17],"addr":[184,436]}
int tid_json_get_tid_code(const char* json_str, size_t length);

// Lấy nội dung on/off ra struct oxii_mqtt_mesh_tid_onoff_t
bool tid_json_parse_onoff_data(const char *data, size_t len, oxii_mqtt_mesh_tid_onoff_t *tid_data);

// Lấy nội dung theo định dạng: 
// {
//   "d": {
//     "adr": 65535,
//     "tid": 9,
//     "cmd": [5,1]  // hoặc {"i":1,"a":1,"s":{"e":1,"j":[13,6,13,50],"w":[]},"b":16}
//   }
// }
bool oxii_parse_json_mesh_tid_setting_data(const char *data, size_t len, 
                                            oxii_mqtt_mesh_tid_setting_t *tid_data);

// Lấy nội dung theo định dạng: 
// {
//   "d": {
//     "adr": 65535,
//     "wifi_wakeUp": 1
//   }
// }
bool oxii_parse_json_mesh_wifi_wakeup_data(const char *data, size_t len, 
                                            oxii_mqtt_mesh_wifi_wakeup_t *wifi_wakeup_data);

// Lấy nội dung theo định dạng: 
// {
//   "d": {
//     "adr": 5133,
//     "property": "bleMesh_configGroup",
//     "info": {"act":1,"lid":[1],"group":49152}
//   }
// }
bool oxii_parse_json_mesh_info_data(const char *data, size_t len, 
                                    oxii_mqtt_mesh_info_t *mesh_info_data);

bool oxii_parse_json_mesh_ir_hvac_data(const char *data, size_t len, oxii_mqtt_mesh_ir_hvac_t *ir_hvac_data);


bool oxii_parse_json_mesh_ir_send_data(const char *data, size_t len, oxii_mqtt_mesh_ir_send_t *ir_send_data);

#ifdef __cplusplus
}
#endif