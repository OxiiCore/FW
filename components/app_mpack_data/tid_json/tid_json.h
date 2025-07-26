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
} oxii_mqtt_mesh_info_t;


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
#ifdef __cplusplus
}
#endif