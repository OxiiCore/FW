#include <string.h>

#include "oxii_database.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"

static const char* TAG = "OXII_DATABASE";


void oxii_database_init(void)
{
    // Initialize NVS
    ESP_ERROR_CHECK(nvs_flash_init());
}

oxii_device_info_t oxii_database_read_device_info(void)
{
    oxii_device_info_t device_info = {"", ""};

    oxii_database_read(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_DEVICE_INFO, &device_info);

    ESP_LOGW(TAG, "Serial number: %s - password: %s", device_info.serial_number, device_info.password);
    
    return device_info;
}

uint16_t oxii_database_read_user_id(void)
{
    uint16_t user_id = 0;

    oxii_database_read(OXII_DATABASE_NAME_SPACE_GENERAL, OXII_DATABASE_KEY_USER_ID, &user_id);

    ESP_LOGW(TAG, "User ID: %d", user_id);
    
    return user_id;
}

void oxii_database_read(const char* name_space, const char* key, void* data)
{
    nvs_handle_t nvs_handle;
    size_t required_size = 0;

    // Open NVS handle
    ESP_ERROR_CHECK(nvs_open(name_space, NVS_READONLY, &nvs_handle));

    // Get the size of the blob
    ESP_ERROR_CHECK(nvs_get_blob(nvs_handle, key, NULL, &required_size));

    // Get the blob data
    ESP_ERROR_CHECK(nvs_get_blob(nvs_handle, key, data, &required_size));

    // Close NVS handle
    nvs_close(nvs_handle);
}
