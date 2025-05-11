#include <string.h>

#include "oxii_database.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"

static esp_err_t oxii_database_read_blob(const char* name_space, const char* key, void* data);
static void oxii_database_write_blob(const char* name_space, const char* key, void* data_store, size_t data_size);
static esp_err_t oxii_database_read_u16(const char* name_space, const char* key, uint16_t* data);
static void oxii_database_write_u16(const char* name_space, const char* key, uint16_t data);

void oxii_database_init(void)
{
    // Initialize NVS
    ESP_ERROR_CHECK(nvs_flash_init());
}

/* Device info ------------------------------------------------------------- */
oxii_device_info_t oxii_database_read_device_info(void)
{
    oxii_device_info_t device_info = {0};

    oxii_database_read_blob(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_DEVICE_INFO, &device_info);
    return device_info;
}
void oxii_database_write_device_info(oxii_device_info_t device_info)
{
    oxii_database_write_blob(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_DEVICE_INFO, &device_info, sizeof(device_info));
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
uint16_t oxii_database_read_is_hard_rst(void)
{
    uint16_t is_hard_rst = 0;   

    oxii_database_read_u16(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_HARD_RST, &is_hard_rst);
    return is_hard_rst;
}
void oxii_database_write_is_hard_rst(uint16_t is_hard_rst)
{
    oxii_database_write_u16(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_HARD_RST, is_hard_rst);
}

/* Onboarding process ------------------------------------------------------------- */
uint16_t oxii_database_read_onboard_process(void)
{
    uint16_t onboard_process = 0;

    oxii_database_read_u16(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_ONBOARD_PROCESS, &onboard_process);
    return onboard_process;
}
void oxii_database_write_onboard_process(uint16_t onboard_process)   
{
    oxii_database_write_u16(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_ONBOARD_PROCESS, onboard_process);
}

/* Mesh config ------------------------------------------------------------- */
// uint16_t oxii_database_read_ble_cfg_mesh(void)
// {
//     uint16_t is_cfg_mesh = 0;

//     oxii_database_read_u16(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_ONBOARD_CFG_MESH, &is_cfg_mesh);
//     return is_cfg_mesh;
// }
// void oxii_database_write_ble_cfg_mesh(uint16_t is_cfg_mesh)
// {
//     oxii_database_write_u16(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_ONBOARD_CFG_MESH, is_cfg_mesh);
// }

/* Mesh role --------------------------------------------------------------- */
uint16_t oxii_database_read_mesh_role(void)
{
    uint16_t mesh_role = 0;

    oxii_database_read_u16(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_ONBOARD_MESH_ROLE, &mesh_role);
    return mesh_role;
}
void oxii_database_write_mesh_role(uint16_t mesh_role)
{
    oxii_database_write_u16(OXII_DATABASE_NAME_SPACE_ONBOARD, OXII_DATABASE_KEY_ONBOARD_MESH_ROLE, mesh_role);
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
static esp_err_t oxii_database_read_blob(const char* name_space, const char* key, void* data)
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