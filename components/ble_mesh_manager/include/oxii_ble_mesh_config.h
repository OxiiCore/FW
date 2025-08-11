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
#define OXII_MESH_MODEL_ID_SERVER       0x0100
#define OXII_MESH_MODEL_ID_CLIENT       0x0101

#define OXII_MESH_SEND_TTL              3
#define OXII_MESH_MAX_MSG_SIZE          200

#define OXII_MESH_GATEWAY_G_ADDR        0xC000
#define OXII_MESH_GROUP_ADDR_ALL        0xFEFF

#define OXII_MESH_LABEL_GROUP_ADDR(g)   ((0xC000) + (g))

#define OXII_MESH_GROUP_ADDR_LINKED_DEVICE 0xC15C // 49500
#define OXII_MESH_GROUP_ADDR_DEVICE_CONTROL 0xC012 // 49501

// OXII MESH Model Opcodes
// Op code chia thành 2 mã chính:
// Op code Raw data -> những data không được nén, sử dụng ngay
// Op code Pack data -> data đã được nén, cần giải mã

// Định nghĩa Opcode Vendor model, CID = 0x2310
// Nhưng có sự khác nhau giữa Android và iOS nên sẽ hardcode như sau
#define OXII_MESH_MODEL_OP_DATA_RAW          ESP_BLE_MESH_MODEL_OP_3(0x00, CID_SMARTHIZ)
#define OXII_MESH_MODEL_OP_DATA_MPACK        ESP_BLE_MESH_MODEL_OP_3(0x01, CID_SMARTHIZ)

#define OXII_MESH_MODEL_OP_STATUS            ESP_BLE_MESH_MODEL_OP_3(0x02, CID_SMARTHIZ)  // Chưa sử dụng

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
#define OXII_MESH_FLAG_UNACK        0x00
#define OXII_MESH_FLAG_ACK          0x01
#define OXII_MESH_FLAG_CONFRM_ACK   0x02        // Xác nhận đã nhận gói tin ACK

// 🟢 Device Control TIDs (0x01 - 0x3F), tất cả 62 giá trị  
typedef enum {
    TID_CTRL_ONOFF_SET             = 0,     // Cài đặt đèn - switch - ổ cắm
    TID_CTRL_ONOFF_SYNC            = 1,     // Đồng bộ trạng thái
    TID_CTRL_ONOFF_ON_ALL          = 2,     // Bật tất cả
    TID_CTRL_ONOFF_OFF_ALL         = 3,     // Tắt tất cả
    TID_CTRL_LOCK_SET              = 4,     // Khóa cảm ứng
    TID_CTRL_LOCK_SYNC             = 5,     // Đồng bộ trạng thái cảm ứng
    TID_CTRL_RESTORE_MODE_SET      = 6,     // Cài đặt chế độ khôi phục: giữ trạng thái cũ, luôn bật, luôn tắt
    TID_CTRL_RESTORE_MODE_SYNC     = 7,     // Đồng bộ trạng thái khôi phục
    TID_CTRL_ONOFF_LABEL_SET       = 8,     // Cài đặt on/off theo label
    TID_CTRL_ONOFF_LABEL_SYNC      = 9,     // Đồng bộ trạng thái theo label
    TID_CTRL_WIFI_WAKEUP           = 10,    // Gửi lệnh Wifi Wakeup tới node
    TID_CTRL_ONOFF_GROUP_SYNC      = 11,    // Đồng bộ trạng thái theo group
    TID_CTRL_ONOFF_GROUP_SET       = 12,    // Cài đặt bật tắt theo group
    TID_CTRL_ONOFF_GROUP_SET_LINKED_DEVICE = 13,    // Cài đặt bật tắt theo liên kết đa thiết bị
    TID_CTRL_ONOFF_GROUP_SYNC_ELEMENT = 22,    // Đồng bộ trạng thái theo các element được chỉ định trong group
    TID_CTRL_IR_SEND                 = 23,    // Gửi lệnh IR SEND tới node
    TID_CTRL_IR_HVAC                 = 24,    // Gửi lệnh IR HVAC tới node
    TID_CONTROL_MAX                 = 0x3F,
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

// 🔵 Configuration mesh TIDs (0x60 - 0x7F)
typedef enum {
    TID_MESH_REMOVE_ADDR = 0x60, // Yêu cầu gỡ địa chỉ ra khỏi mạng
    TID_MESH_END = 0x7F,
} oxii_tid_mesh_cmd_t;

// 🔴 System Command TIDs (0x80 - 0x9F) 31 giá trị
typedef enum {
    TID_SYSTEM_ALIVE            = 0x80, // Gửi mã 'alive' với UNACK là báo tôi đang alive, ACK là xác nhận alive
    TID_SYSTEM_TIMESTAMP_GET    = 0x81, // Gửi mã yêu cầu timestamp
    TID_SYSTEM_TIMESTAMP_SET    = 0x82, // Yêu cầu cập nhập timestamp
    TID_SYSTEM_DEVICE_INFO      = 0x83, // Gửi thông tin device info tới gateway, thông tin này được nén
    TID_SYSTEM_CRONJOB_SET      = 0x84, // Gửi cronjob tới tới node -> Node phải phản hồi
    // TID_FW_UPGRADE_DATA     = 0x82, // Gửi mảnh firmware
    // TID_FW_UPGRADE_FINISH   = 0x83, // Kết thúc nâng cấp FW
    // TID_SYSTEM_REBOOT       = 0x84, // Yêu cầu thiết bị khởi động lại
    // ...
    TID_SYSTEM_MAX          = 0x9F,
} oxii_tid_system_cmd_t;

// Còn lại là chưa sử dụng


#ifdef __cplusplus
}
#endif /* __cplusplus */
