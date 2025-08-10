#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Name space and key name to set/get data from NVS --------------------------- */
#define OXII_DATABASE_NAME_SPACE_GENERAL    "DEVICE_GENARAL"

#define OXII_DATABASE_KEY_OLD_DEVICE_INFO   "InfoIdPassword"    // lấy theo kiểu cũ, để đẩy vào kiểu mới
#define OXII_DATABASE_KEY_NEW_DEVICE_INFO   "DEVICE_INFO"       // lấy theo kiểu mới

#define OXII_DATABASE_KEY_USER_ID           "USER_ID"           // 16-bit
#define OXII_DATABASE_KEY_HARD_RST          "HARD_RST"          // hard reset
#define OXII_DATABASE_KEY_PREPARE_HARD_RST  "PREPARE_HARD_RST"  // prepare hard reset
#define OXII_DATABASE_KEY_TIME_ACTIVE       "TIME_ACT"          // Chứa thời gian đã hoạt động của thiết bị
#define OXII_DATABASE_KEY_WARRANTY_ACTIVE   "WARRANTY"          // Chứa trạng thái bảo hành

#define OXII_DATABASE_NAME_SPACE_ONBOARD    "ONBOARD"
#define OXII_DATABASE_KEY_ONBOARD_PROCESS   "ONBOARD_PROCESS"   // 16-bit
#define OXII_DATABASE_KEY_ONBOARD_MESH_ROLE "MESH_ROLE"         // 16-bit (None, Gateway, Sub-gateway, Node)

#define OXII_DATABASE_KEY_MESH_NODE_PROV    "NODE_PROV"         // Thông tin provisioning của Node    
#define OXII_DATABASE_KEY_LIST_MESH_NODE    "MESH_NODE"         // Thông tin danh sách node con của Gateway

#define OXII_DATABASE_NAME_SPACE_CRONJOB    "CRONJOB"           // Space này chứa danh sách cronjob của thiết bị
                                                                // Hiện tại tối đa 10 cronjob
                                                                // Key là index của cronjob (CRONJOB_0, CRONJOB_1, ...)
#define OXII_DATABASE_KEY_BTN_LABEL_GROUP   "LABEL_GROUP"       // Chứa label và group của nút nhấn

// IR config namespace & keys
#define OXII_DATABASE_NAME_SPACE_IR          "IR_CONFIG"
#define OXII_DATABASE_KEY_IR_AC_CFG          "IR_AC_CFG"        // Cấu hình vendor/model AC
#define OXII_DATABASE_KEY_IR_NON_AC_CFG      "IR_NON_AC_CFG"    // Cấu hình IR Non-AC (protocol, bits, data, repeat)
// Danh sách nhiều cấu hình IR (tối đa 10)
#define OXII_DATABASE_KEY_IR_AC_LIST          "IR_AC_LIST"
#define OXII_DATABASE_KEY_IR_NON_AC_LIST      "IR_NON_AC_LIST"

#define OXII_DATABASE_NAME_VERSION_FW_OLD   "VERSION_FW_OLD"
#define OXII_DATABASE_NAME_VERSION_FW_ESP   "VERSION_FW_ESP"
#define OXII_DATABASE_NAME_CONFIRM_END_OTA  "CONFIRM_END_OTA"
#define OXII_DATABASE_KEY_UPDATE_FW_OLD     "UPDATE_FW"



// Chứa danh sách các node
// Chỉ có Gateway mới truy xuất
typedef struct {
    uint8_t num_of_node;         // Số lượng node
    uint8_t role[100];           // Mở rộng từ 20 lên 100 nodes
    uint16_t addr[100];          // Địa chỉ Unicast - mở rộng từ 20 lên 100
} oxii_database_node_of_gateway_t;
      

/* Type define ---------------------------------------------------------------- */
typedef struct {
    char serial_number[30];
    char password[30];
    uint16_t hw_version;
    uint16_t common_version;
} oxii_device_info_t;

typedef struct {
    char serial_number[30];
    char password[30];
} oxii_device_info_old;

/* Hard reset -------------------------------------------------------------- */
typedef enum {
    OXII_HARD_RST_NONE = 0,
    OXII_HARD_RST_ACTIVE,
    OXII_HARD_RST_PREPARE,
} oxii_hard_rst_t;

/* Onboarding process ------------------------------------------------------------- */
typedef enum {
    OXII_ONBOARD_PROCESS_NONE = 0,       // Chưa onboard thiết bị
    OXII_ONBOARD_PROCESS_PROVISIONING,   // Đang cấu hình mạng mesh
    OXII_ONBOARD_PROCESS_CFG_MESH_DONE,  // Đã cấu hình mạng mesh xong
} oxii_onboard_process_t;

/* BLE mesh role ------------------------------------------------------------- */
typedef enum {
    OXII_BLE_MESH_ROLE_NONE = 0,
    OXII_BLE_MESH_ROLE_GATEWAY,
    OXII_BLE_MESH_ROLE_SUB_GATEWAY,
    OXII_BLE_MESH_ROLE_NODE,
    OXII_BLE_MESH_ROLE_MOBILE_APP,      // Gói tin từ bên mobile app truyền tới
} oxii_ble_mesh_role_t;

// Lưu các thông tin đã được provision để khi khởi động lại
// tự động Add app key và bind model
typedef struct  {
    uint16_t net_idx;           /* NetKey Index */
    uint8_t  net_key[16];       /* NetKey */
    uint16_t app_idx;           /* AppKey Index */
    uint8_t  app_key[16];       /* AppKey */
    uint16_t addr;              /* Địa chỉ thiết bị */
    uint16_t g_addr;            /* Địa chỉ của gateway */
    uint8_t  g_mac[6];          /* MAC address của gateway - cho Secondary Key generation */
    oxii_ble_mesh_role_t role;  /* Vai trò của thiết bị */
} oxii_mesh_node_prov_t;      

// Thời gian đã hoạt động của thiết bị
// Hoạt động liên tục 48h -> kích hoạt bảo hành
// Oboard xong mới bắt đầu tính, đơn vị là phút
typedef struct {
    uint16_t time_to_active;        // Thời gian liên tục kích hoạt bảo hành
    uint32_t time_operation;        // Thời gian hoạt động
} oxii_time_op_t;

// CTRL_LIGHT_LABEL        = 1,     // Đèn
// CTRL_TELEVISION_LABEL   = 2,     // Tivi
// CTRL_CONDITIONER_LABEL  = 3,     // Điều hòa
// CTRL_FAN_LABEL          = 4,     // Quạt
// HOT_COLD_SHOWER_LABEL   = 5,     // Nước nóng lạnh
typedef struct {
    uint8_t btn_label[4];      // Chứa label của nút
    uint16_t btn_group[4][4];  // Chứa group của nút tối đa 16 group
} oxii_button_label_group_t;

// Lưu cấu hình hãng điều hòa được chọn
typedef struct {
    char vendor[16];       // "DAIKIN", "SAMSUNG", ... (có thể chứa alias)
    char model_name[32];   // Tên model nếu có
    uint8_t status;        // 0: disable, 1: enable/selected
} oxii_ir_ac_vendor_cfg_t;

#define OXII_MAX_IR_AC_CFG      10
typedef struct {
    uint8_t count;                                 // Số phần tử hợp lệ trong danh sách
    oxii_ir_ac_vendor_cfg_t items[OXII_MAX_IR_AC_CFG];
} oxii_ir_ac_vendor_list_t;

// Lưu cấu hình IR Non-AC (TV, Quạt,...)
typedef struct {
    char protocol[16];    // Protocol: "SAMSUNG", "NEC", ...
    uint8_t bits;         // Số bit
    char data[512];       // Chuỗi dữ liệu các phím
    uint8_t repeat;       // Số lần lặp
    uint8_t status;       // 0/1
    char model_name[32];  // Model nếu có
} oxii_ir_non_ac_cfg_t;

#define OXII_MAX_IR_NON_AC_CFG  10
typedef struct {
    uint8_t count;                                   // Số phần tử hợp lệ trong danh sách
    oxii_ir_non_ac_cfg_t items[OXII_MAX_IR_NON_AC_CFG];
} oxii_ir_non_ac_list_t;

void oxii_database_init(void);
void oxii_database_reset_default(void);

oxii_device_info_old oxii_database_read_device_info_old(void);

oxii_device_info_t oxii_database_read_device_info(void);
void               oxii_database_write_device_info(oxii_device_info_t device_info);

oxii_mesh_node_prov_t oxii_database_read_mesh_node_prov(void);
void                  oxii_database_write_mesh_node_prov(oxii_mesh_node_prov_t node_prov);

oxii_time_op_t oxii_database_read_time_operation(void);
void           oxii_database_write_time_operation(oxii_time_op_t time_op);

uint16_t oxii_database_read_user_id(void);
void     oxii_database_write_user_id(uint16_t user_id);

oxii_hard_rst_t oxii_database_read_is_hard_rst(void);
void            oxii_database_write_is_hard_rst(oxii_hard_rst_t is_hard_rst);

oxii_onboard_process_t oxii_database_read_onboard_process(void);
void                   oxii_database_write_onboard_process(oxii_onboard_process_t process);

oxii_button_label_group_t oxii_database_read_btn_label_group(void);
void                   oxii_database_write_btn_label_group(oxii_button_label_group_t btn_label_g);

void oxii_database_write_mesh_node_list(oxii_database_node_of_gateway_t list);
oxii_database_node_of_gateway_t oxii_database_read_mesh_node_list(void);

bool oxii_database_read_warranty_active(void);
void oxii_database_write_warranty_active(bool warranty_active);

void oxii_database_erase_mesh_core(void);

// 🗑️ MESH CLEANUP: Xóa TOÀN BỘ thông tin mesh (AppKey, NetKey, Secondary keys, Unicast...)
void oxii_database_erase_all_mesh_data(void);

esp_err_t oxii_database_read_blob(const char* name_space, const char* key, void* data);
void oxii_database_write_blob(const char* name_space, const char* key, void* data_store, size_t data_size);

// IR AC vendor config read/write
oxii_ir_ac_vendor_cfg_t oxii_database_read_ir_ac_cfg(void);
void                    oxii_database_write_ir_ac_cfg(oxii_ir_ac_vendor_cfg_t cfg);
// IR AC vendor list read/write (tối đa 10)
void                     oxii_database_read_ir_ac_list(oxii_ir_ac_vendor_list_t *list);
void                     oxii_database_write_ir_ac_list(const oxii_ir_ac_vendor_list_t *list);

// IR Non-AC config read/write
oxii_ir_non_ac_cfg_t   oxii_database_read_ir_non_ac_cfg(void);
void                    oxii_database_write_ir_non_ac_cfg(oxii_ir_non_ac_cfg_t cfg);
// IR Non-AC list read/write (tối đa 10)
void                   oxii_database_read_ir_non_ac_list(oxii_ir_non_ac_list_t *list);
void                   oxii_database_write_ir_non_ac_list(const oxii_ir_non_ac_list_t *list);

#ifdef __cplusplus
}
#endif 