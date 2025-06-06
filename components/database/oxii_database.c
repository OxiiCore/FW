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
        .btn_group = {0, 0, 0, 0},       // Nhóm nút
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

    oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_BTN_LABEL_GROUP, &btn_label_g);

    if (!btn_label_g.btn_label[0] && !btn_label_g.btn_label[1] &&
        !btn_label_g.btn_label[2] && !btn_label_g.btn_label[3] ) {
        // Nếu chưa có nhãn nào được đặt, thì đặt nhãn mặc định là đèn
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