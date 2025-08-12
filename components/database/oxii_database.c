#include <string.h>

#include "oxii_database.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"

static esp_err_t oxii_database_read_u16(const char* name_space, const char* key, uint16_t* data);
static void oxii_database_write_u16(const char* name_space, const char* key, uint16_t data);

void oxii_database_init(void)
{
    //nvs_flash_erase();

    // Initialize NVS
    ESP_ERROR_CHECK(nvs_flash_init());
}
void oxii_database_reset_default(void)
{
    oxii_mesh_node_prov_t node_prov = {0};
    oxii_database_node_of_gateway_t list = {0};
    
    oxii_database_write_user_id(0);
    oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_NONE);
    oxii_database_write_mesh_node_prov(node_prov);
    oxii_database_write_mesh_node_list(list);
    oxii_button_label_group_t btn_label_group = {
        .btn_label = {1, 1, 1, 1},       // Nhãn nút mặc định là đèn
        .btn_group = {{0,0,0,0}, {0,0,0,0}, {0,0,0,0}, {0,0,0,0}},       // Nhóm nút
    };
    oxii_database_write_btn_label_group(btn_label_group);
}

/* Device info ------------------------------------------------------------- */
oxii_device_info_t oxii_database_read_device_info(void)
{
    oxii_device_info_t info = {0};

    oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_NEW_DEVICE_INFO, &info);
    return info;
}
void oxii_database_write_device_info(oxii_device_info_t device_info)
{
    oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_NEW_DEVICE_INFO, &device_info, sizeof(device_info));
}
oxii_device_info_old oxii_database_read_device_info_old(void)
{
    oxii_device_info_old info = {0};

    oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_OLD_DEVICE_INFO, &info);
    return info;
}

/* Mesh node prov info ----------------------------------------------------- */
oxii_mesh_node_prov_t oxii_database_read_mesh_node_prov(void)
{
    oxii_mesh_node_prov_t info = {0};

    oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_MESH_NODE_PROV, &info);
    return info;
}
void oxii_database_write_mesh_node_prov(oxii_mesh_node_prov_t node_prov)
{
    oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_MESH_NODE_PROV, &node_prov, sizeof(node_prov));
}

oxii_time_op_t oxii_database_read_time_operation(void)
{
    oxii_time_op_t info = {0};

    oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_TIME_ACTIVE, &info);
    return info;
}
void oxii_database_write_time_operation(oxii_time_op_t time_op)
{
    oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_TIME_ACTIVE, &time_op, sizeof(time_op));
}

/* Warranty active ------------------------------------------------------------- */
bool oxii_database_read_warranty_active(void)
{
    uint16_t warranty_active = 0;

    oxii_database_read_u16(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_WARRANTY_ACTIVE, &warranty_active);
    return (bool)warranty_active;
}
void oxii_database_write_warranty_active(bool warranty_active)
{
    oxii_database_write_u16(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_WARRANTY_ACTIVE, (uint16_t)warranty_active);
}

void oxii_database_write_mesh_node_list(oxii_database_node_of_gateway_t list)
{
    oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_LIST_MESH_NODE, &list, sizeof(list));
}
oxii_database_node_of_gateway_t oxii_database_read_mesh_node_list(void)
{
    oxii_database_node_of_gateway_t list = {0};

    oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_LIST_MESH_NODE, &list);
    return list;
}
/* User ID ----------------------------------------------------------------- */
uint16_t oxii_database_read_user_id(void)
{
    uint16_t user_id = 0;

    oxii_database_read_u16(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_USER_ID, &user_id);
    return user_id;
}
void oxii_database_write_user_id(uint16_t user_id)
{
    oxii_database_write_u16(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_USER_ID, user_id);
}

/* Hard reset -------------------------------------------------------------- */
oxii_hard_rst_t oxii_database_read_is_hard_rst(void)
{
    uint16_t is_hard_rst = 0;

    oxii_database_read_u16(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_HARD_RST, &is_hard_rst);

    return (oxii_hard_rst_t)is_hard_rst;
}
void oxii_database_write_is_hard_rst(oxii_hard_rst_t is_hard_rst)
{
    oxii_database_write_u16(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_HARD_RST, (uint16_t)is_hard_rst);
}

/* Onboarding process ------------------------------------------------------------- */
oxii_onboard_process_t oxii_database_read_onboard_process(void)
{
    uint16_t process = 0;

    oxii_database_read_u16(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_ONBOARD_PROCESS, &process);

    return (oxii_onboard_process_t)process;
}
void oxii_database_write_onboard_process(oxii_onboard_process_t process)   
{
    oxii_database_write_u16(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_ONBOARD_PROCESS, (uint16_t)process);
}

/* Button label group ------------------------------------------------------------- */
oxii_button_label_group_t oxii_database_read_btn_label_group(void)
{
    oxii_button_label_group_t btn_label_g = {0};

    esp_err_t err = oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_BTN_LABEL_GROUP, &btn_label_g);

    if (err != ESP_OK) {
        // Nếu chưa có dữ liệu, trả về mặc định (đã zeroed)
        btn_label_g.btn_label[0] = 1;
        btn_label_g.btn_label[1] = 1;
        btn_label_g.btn_label[2] = 1;
        btn_label_g.btn_label[3] = 1;
        oxii_database_write_btn_label_group(btn_label_g);
        return btn_label_g;
    }

    // Nếu dữ liệu hợp lệ nhưng chưa có nhãn nào, cũng set mặc định
    if (!btn_label_g.btn_label[0] && !btn_label_g.btn_label[1] &&
        !btn_label_g.btn_label[2] && !btn_label_g.btn_label[3]) {
        btn_label_g.btn_label[0] = 1;
        btn_label_g.btn_label[1] = 1;
        btn_label_g.btn_label[2] = 1;
        btn_label_g.btn_label[3] = 1;
        oxii_database_write_btn_label_group(btn_label_g);
    }
    return btn_label_g;
}

void oxii_database_write_btn_label_group(oxii_button_label_group_t btn_label_g)
{
    oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_BTN_LABEL_GROUP, &btn_label_g, sizeof(btn_label_g));
}

static esp_err_t oxii_database_read_u16(const char* name_space, const char* key, uint16_t* data)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = ESP_OK;

    ESP_ERROR_CHECK(nvs_open(name_space, NVS_READWRITE, &nvs_handle));
    err = nvs_get_u16(nvs_handle, key, data);
    nvs_close(nvs_handle);

    return err;
}
static void oxii_database_write_u16(const char* name_space, const char* key, uint16_t data)
{
    nvs_handle_t nvs_handle;

    ESP_ERROR_CHECK(nvs_open(name_space, NVS_READWRITE, &nvs_handle));
    nvs_set_u16(nvs_handle, key, data);
    nvs_commit(nvs_handle);

    nvs_close(nvs_handle);
}
esp_err_t oxii_database_read_blob(const char* name_space, const char* key, void* data)
{
    nvs_handle_t nvs_handle;
    size_t required_size = 0;
    esp_err_t err = ESP_OK;

    ESP_ERROR_CHECK(nvs_open(name_space, NVS_READWRITE, &nvs_handle));
    nvs_get_blob(nvs_handle, key, NULL, &required_size);
    if (required_size > 0) {
        err = nvs_get_blob(nvs_handle, key, data, &required_size);
    } else {
        err = ESP_FAIL;
    }

    nvs_close(nvs_handle);
    return err;
}

void oxii_database_write_blob(const char* name_space, const char* key, void* data_store, size_t data_size)
{
    nvs_handle nvs_handle;

    ESP_ERROR_CHECK(nvs_open(name_space, NVS_READWRITE, &nvs_handle));
    nvs_set_blob(nvs_handle, key, data_store, data_size);
    nvs_commit(nvs_handle);

    // Close
    nvs_close(nvs_handle);
}


void oxii_database_erase_mesh_core(void)
{
    nvs_handle nvs_handle;

    ESP_ERROR_CHECK(nvs_open("mesh_core", NVS_READWRITE, &nvs_handle));
    
    nvs_erase_all(nvs_handle);
    nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
}

// 🗑️ MESH CLEANUP: Xóa TOÀN BỘ thông tin mesh bao gồm:
// - AppKey, NetKey, Secondary NetKey, Secondary AppKey  
// - Unicast address, Gateway address
// - Provisioning data và network state
// - ESP-IDF BLE Mesh core data
void oxii_database_erase_all_mesh_data(void)
{
    ESP_LOGW("DATABASE", "🗑️ Bắt đầu xóa TOÀN BỘ mesh data...");
    
    // 1. Xóa ESP-IDF BLE Mesh core data (internal keys, addresses, RPL...)
    oxii_database_erase_mesh_core();
    ESP_LOGI("DATABASE", "✅ Đã xóa mesh_core namespace");
    
    // 2. Xóa mesh provisioning data (NetKey, AppKey, addresses...)
    nvs_handle nvs_handle;
    
    // Xóa từ DEVICE_GENERAL namespace
    ESP_ERROR_CHECK(nvs_open(OXII_DATABASE_NAME_SPACE_GENERAL, NVS_READWRITE, &nvs_handle));
    nvs_erase_key(nvs_handle, OXII_DATABASE_KEY_MESH_NODE_PROV);  // Xóa thông tin provisioning
    nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
    ESP_LOGI("DATABASE", "✅ Đã xóa mesh node provisioning data");
    
    // 3. Xóa mesh network data từ ONBOARD namespace  
    ESP_ERROR_CHECK(nvs_open(OXII_DATABASE_NAME_SPACE_ONBOARD, NVS_READWRITE, &nvs_handle));
    nvs_erase_key(nvs_handle, OXII_DATABASE_KEY_LIST_MESH_NODE);      // Xóa danh sách nodes
    nvs_erase_key(nvs_handle, OXII_DATABASE_KEY_ONBOARD_PROCESS);     // Reset onboard process
    nvs_erase_key(nvs_handle, OXII_DATABASE_KEY_ONBOARD_MESH_ROLE);   // Xóa mesh role
    nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
    ESP_LOGI("DATABASE", "✅ Đã xóa mesh network và onboard data");
    
    // 4. Reset onboard process về NONE
    oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_NONE);
    
    // 5. Reset mesh node provisioning struct
    oxii_mesh_node_prov_t empty_prov = {0};
    oxii_database_write_mesh_node_prov(empty_prov);
    
    // 6. Reset mesh node list
    oxii_database_node_of_gateway_t empty_list = {0};
    oxii_database_write_mesh_node_list(empty_list);

    // 7. Xóa IR AC/Non-AC list trực tiếp để tránh cấp phát struct lớn trên stack
    ESP_ERROR_CHECK(nvs_open(OXII_DATABASE_NAME_SPACE_IR, NVS_READWRITE, &nvs_handle));
    nvs_erase_key(nvs_handle, OXII_DATABASE_KEY_IR_AC_LIST);
    nvs_erase_key(nvs_handle, OXII_DATABASE_KEY_IR_NON_AC_LIST);
    nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
    
    ESP_LOGW("DATABASE", "🎉 Đã xóa TOÀN BỘ mesh data! Device sẵn sàng cho onboard mới.");
}

// ===== IR AC vendor cfg =====
oxii_ir_ac_vendor_cfg_t oxii_database_read_ir_ac_cfg(void)
{
    oxii_ir_ac_vendor_cfg_t cfg = {0};
    esp_err_t err = oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_IR, OXII_DATABASE_KEY_IR_AC_CFG, &cfg);
    if (err != ESP_OK) {
        // Chưa có, trả mặc định
        memset(&cfg, 0, sizeof(cfg));
    }
    return cfg;
}

void oxii_database_write_ir_ac_cfg(oxii_ir_ac_vendor_cfg_t cfg)
{
    oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_IR, OXII_DATABASE_KEY_IR_AC_CFG, &cfg, sizeof(cfg));
}

// ===== IR Non-AC cfg =====
oxii_ir_non_ac_cfg_t oxii_database_read_ir_non_ac_cfg(void)
{
    oxii_ir_non_ac_cfg_t cfg = {0};
    esp_err_t err = oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_IR, OXII_DATABASE_KEY_IR_NON_AC_CFG, &cfg);
    if (err != ESP_OK) {
        memset(&cfg, 0, sizeof(cfg));
    }
    return cfg;
}

void oxii_database_write_ir_non_ac_cfg(oxii_ir_non_ac_cfg_t cfg)
{
    oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_IR, OXII_DATABASE_KEY_IR_NON_AC_CFG, &cfg, sizeof(cfg));
}

// ===== IR AC vendor list (tối đa 10) =====
void oxii_database_read_ir_ac_list(oxii_ir_ac_vendor_list_t *out_list)
{
    if (!out_list) return;
    memset(out_list, 0, sizeof(*out_list));
    esp_err_t err = oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_IR, OXII_DATABASE_KEY_IR_AC_LIST, out_list);
    if (err != ESP_OK || out_list->count > OXII_MAX_IR_AC_CFG) {
        memset(out_list, 0, sizeof(*out_list));
    }
}

void oxii_database_write_ir_ac_list(const oxii_ir_ac_vendor_list_t *list)
{
    if (!list) return;
    oxii_ir_ac_vendor_list_t *tmp = (oxii_ir_ac_vendor_list_t*)malloc(sizeof(oxii_ir_ac_vendor_list_t));
    if (!tmp) {
        ESP_LOGE("DATABASE", "❌ Không đủ bộ nhớ khi ghi IR AC list");
        return;
    }
    memcpy(tmp, list, sizeof(*tmp));
    if (tmp->count > OXII_MAX_IR_AC_CFG) tmp->count = OXII_MAX_IR_AC_CFG;
    oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_IR, OXII_DATABASE_KEY_IR_AC_LIST, tmp, sizeof(*tmp));
    free(tmp);
}

// ===== IR Non-AC list (tối đa 10) =====
void oxii_database_read_ir_non_ac_list(oxii_ir_non_ac_list_t *out_list)
{
    if (!out_list) return;
    memset(out_list, 0, sizeof(*out_list));
    esp_err_t err = oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_IR, OXII_DATABASE_KEY_IR_NON_AC_LIST, out_list);
    if (err != ESP_OK || out_list->count > OXII_MAX_IR_NON_AC_CFG) {
        memset(out_list, 0, sizeof(*out_list));
    }
}

void oxii_database_write_ir_non_ac_list(const oxii_ir_non_ac_list_t *list)
{
    if (!list) return;
    oxii_ir_non_ac_list_t *tmp = (oxii_ir_non_ac_list_t*)malloc(sizeof(oxii_ir_non_ac_list_t));
    if (!tmp) {
        ESP_LOGE("DATABASE", "❌ Không đủ bộ nhớ khi ghi IR Non-AC list");
        return;
    }
    memcpy(tmp, list, sizeof(*tmp));
    if (tmp->count > OXII_MAX_IR_NON_AC_CFG) tmp->count = OXII_MAX_IR_NON_AC_CFG;
    oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_IR, OXII_DATABASE_KEY_IR_NON_AC_LIST, tmp, sizeof(*tmp));
    free(tmp);
}

