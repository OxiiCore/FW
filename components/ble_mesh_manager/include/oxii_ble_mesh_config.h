#pragma once

#include "esp_ble_mesh_defs.h"

#ifdef __cplusplus
extern "C" {
#endif


/* Company ID */
#define CID_SMARTHIZ                0x2310

/* NetKey and AppKey index */
#define OXII_BLE_MESH_KEY_INDEX_PRIMARY     0
#define OXII_BLE_MESH_KEY_INDEX_SECONDARY   1

/* OXII MESH Model IDs */
#define OXII_MESH_MODEL_ID_SERVER   0x0100
#define OXII_MESH_MODEL_ID_CLIENT   0x0101

#define OXII_MESH_SEND_TTL          3
#define OXII_MESH_MAX_MSG_SIZE      50

#define OXII_MESH_GATEWAY_G_ADDR   0xC000

// OXII MESH Model Opcodes
// Op code chia thành 2 mã chính:
// Op code Raw data -> những data không được nén, sử dụng ngay
// Op code Pack data -> data đã được nén, cần giải mã
#define OXII_MESH_MODEL_OP_DATA_RAW          ESP_BLE_MESH_MODEL_OP_3(0x00, CID_SMARTHIZ)
#define OXII_MESH_MODEL_OP_DATA_MPACK        ESP_BLE_MESH_MODEL_OP_3(0x01, CID_SMARTHIZ)

#define OXII_MESH_MODEL_OP_STATUS            ESP_BLE_MESH_MODEL_OP_3(0x02, CID_SMARTHIZ)

// [TID (1B) | FLAG (1B) | data....]
// Lưu ý quan trọng: TID và FLAG không được nén, vẫn giữ nguyên, chỉ có data mới được nén và giải nén.
// 
/* Không sử dụng mã 0x00 và 0xFF cho TID, chia namespace để định nghĩa
*   Bắt đầu     Phân nhóm          Dải               Ý nghĩa
*     0x01     Device Control   0x01-0x3F      Bật, tắt, lock, unlock......
*     0x40     Sensor Data      0x40-0x5F      Gửi trạng thái từ cảm biến...
*     0x60     Configuration    0x60-0x7F      Lập lịch, ánh xạ nút, cấu hình thời gian..
*     0x80     System Command   0x80-0xFE      Reboot, đồng bộ thời gian, check alive, version...
*------------------------------------------------------------------------------------------------
* FLAG: 0bAAAABBBB
* Cờ định nghĩa những giá trị đặc biệt, 4 byte MSB chỉ định version của định dạng data này, 
* 4 byte LSB sẽ sử dụng làm cờ gói tín. Hiện tại chỉ có giá trị:
    0x00 UNACK : gói tin không yêu địa chỉ đích cầu trả về cho địa chỉ nguồn
    0x01 ACK : yêu cầu địa chỉ đích trả về cho địa chỉ nguồn
*/
#define OXII_MESH_FLAG_UNACK    0x00
#define OXII_MESH_FLAG_ACK      0x01

// 🟢 Device Control TIDs (0x01 - 0x3F)
typedef enum {
    TID_ONOFF_SET        = 0x00, // Cài đặt đèn - switch - ổ cắm
    TID_ONOFF_GET        = 0x01, // Lấy trạng thái
    TID_ONOFF_ON_ALL     = 0x02,    // Bật tất cả
    TID_ONOFF_OFF_ALL    = 0x03,    // Tắt tất cả
    TID_LOCK_SET         = 0x04, // Khóa cảm ứng
    TID_LOCK_GET         = 0x05, // Lấy trạng thái cảm ứng
    
    TID_CONTROL_MAX      = 0x3F,
} oxii_tid_control_t;


// 🟡 Sensor Report TIDs (0x40 - 0x5F)
typedef enum {
    // TID_TEMP_REPORT         = 0x40, // Báo cáo nhiệt độ
    // TID_HUMIDITY_REPORT     = 0x41, // Báo cáo độ ẩm
    // TID_MOTION_DETECTED     = 0x42, // Phát hiện chuyển động
    // TID_LIGHT_LEVEL         = 0x43, // Mức ánh sáng
    // TID_SENSOR_ERROR        = 0x44, // Báo lỗi sensor
    // ...
    TID_SENSOR_MAX          = 0x5F,
} oxii_tid_sensor_t;

// 🔵 Configuration TIDs (0x60 - 0x7F)
typedef enum {
    // TID_SET_DELAY           = 0x60, // Cài đặt độ trễ phản hồi
    // TID_SET_TIMER           = 0x61, // Cài đặt hẹn giờ
    // TID_SET_MAPPING         = 0x62, // Gán nút → thiết bị
    // TID_SET_THRESHOLD       = 0x63, // Cài ngưỡng sensor
    // ...
    TID_CONFIG_MAX          = 0x7F,
} oxii_tid_config_t;

// 🔴 System Command TIDs (0x80 - 0xFE)
typedef enum {
    TID_SYSTEM_ALIVE            = 0x80, // Gửi mã 'alive' với UNACK là báo tôi đang alive, ACK là xác nhận alive
    TID_SYSTEM_GET_TIMESTAMP    = 0x81, // Gửi mã yêu cầu timestamp
    TID_SYSTEM_SET_TIMESTAMP    = 0x82, // Yêu cầu cập nhập timestamp




    TID_SYSTEM_MESH_REMOVE_ADDR = 0x90, // Yêu cầu gỡ địa chỉ ra khỏi mạng
    // TID_FW_UPGRADE_DATA     = 0x82, // Gửi mảnh firmware
    // TID_FW_UPGRADE_FINISH   = 0x83, // Kết thúc nâng cấp FW
    // TID_SYSTEM_REBOOT       = 0x84, // Yêu cầu thiết bị khởi động lại
    // ...
    TID_SYSTEM_MAX          = 0xFE,
} oxii_tid_system_cmd_t;

#ifdef __cplusplus
}
#endif /* __cplusplus */
