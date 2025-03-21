/**
 ******************************************************************************
 * @file    BLE_Mesh_flash.cpp
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "FlashHandler.h"
#include "WatchDog.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "BLE_Mesh_flash"

#ifndef DISABLE_LOG_ALL
#define BLE_MESH_FLASH_LOG_INFO_ON
#endif

#ifdef BLE_MESH_FLASH_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern ble_mesh_info_active info_active;
extern ble_mesh_info_provision info_provision;

/*******************************************************************************
 * Ble Mesh Application Functions
 ******************************************************************************/
bool BLE_Mesh_saveInfoProvision()
{
    if (FlashHandler_setData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_PROVISION, &info_provision, sizeof(info_provision)))
    {
        log_info("Set info provision ble mesh ok");
        return true;
    }
    else
    {
        log_error("Set info provision ble mesh fail");
        return false;
    }
}

bool BLE_Mesh_loadInfoProvision()
{
    if (FlashHandler_getData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_PROVISION, &info_provision))
    {
        printf("Get info provision ble mesh ok\n");
        printf("net_idx: 0x%04x, app_idx 0x%04x, element_server: 0x%04x, element_client: 0x%04x\n", info_provision.net_idx, info_provision.app_idx, 
                                                                                                    info_provision.element[0], info_provision.element[1]);
        printf("state_gateway: %s, adr_gateway: 0x%04x\n", info_provision.state_gateway == true ? "Yes" : "No", info_provision.adr_gateway);
        return true;
    }
    else
    {
        printf("Get info provision ble mesh: no data\n");
        return false;
    }
}

void BLE_Mesh_deleteInfoProvision()
{
    FlashHandler_eraseData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_PROVISION);
}

bool BLE_Mesh_saveInfoActive()
{
    if (FlashHandler_setData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_ACTIVE, &info_active, sizeof(info_active)))
    {
        log_info("Set info active ble mesh ok");
        return true;
    }
    else
    {
        log_error("Set info active ble mesh fail");
        return false;
    }
}

bool BLE_Mesh_loadInfoActive()
{
    if (FlashHandler_getData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_ACTIVE, &info_active))
    {
        log_info("Get info active ble mesh ok");
        printf("State Ble Mesh: %d, Buffer Hard Reset: %d, Buffer Config Wifi: %d\n", info_active.checkBleMesh, info_active.bleMesh_bufHardReset, info_active.bleMesh_bufConfigWifi);
        return true;
    }
    else
    {
        log_warning("Get info active ble mesh: no data");
        if (BLE_Mesh_saveInfoActive()) printf("Set Info Active Ble Mesh Default Success\n");
        else printf("Set Info Active Ble Mesh Default Failures\n");
        return false;
    }
}

void BLE_Mesh_deleteInfoActive()
{
    FlashHandler_eraseData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_ACTIVE);
}

void BLE_Mesh_enableBufferHardReset()
{
    info_active.checkBleMesh = false;
	info_active.bleMesh_bufHardReset = true;
	BLE_Mesh_saveInfoActive();
    info_provision.state_gateway = false;
    BLE_Mesh_saveInfoProvision();
}

void BLE_Mesh_disableBufferHardReset()
{
    info_active.checkBleMesh = true;
	info_active.bleMesh_bufHardReset = false;
	BLE_Mesh_saveInfoActive();
    info_provision.state_gateway = true;
    BLE_Mesh_saveInfoProvision();
}

void BLE_Mesh_enableBufferConfigWifi()
{
    info_active.checkBleMesh = false;
	info_active.bleMesh_bufConfigWifi = true;
	BLE_Mesh_saveInfoActive();
    info_provision.state_gateway = false;
    BLE_Mesh_saveInfoProvision();
}

void BLE_Mesh_disableBufferConfigWifi()
{
    info_active.checkBleMesh = true;
	info_active.bleMesh_bufConfigWifi = false;
	BLE_Mesh_saveInfoActive();
    info_provision.state_gateway = true;
    BLE_Mesh_saveInfoProvision();
}

bool BLE_Mesh_comMode(bool state)
{
    if (state && info_active.checkBleMesh) 
    {
        log_warning("Mode Ble Mesh is running");
        BLE_Mesh_reportComMode();
        return false;
    }
    else if (state && !info_active.checkBleMesh) 
    {
        info_active.checkBleMesh = true;
        BLE_Mesh_saveInfoActive();
        info_provision.state_gateway = true;
        BLE_Mesh_saveInfoProvision();
        log_warning("Enable Mode Ble Mesh -> Disable Mode Ble");
    }
    if (!state && !info_active.checkBleMesh) 
    {
        log_warning("Mode Ble is running");
        BLE_Mesh_reportComMode();
        return false;
    }
    else if (!state && info_active.checkBleMesh)
    {
        info_active.checkBleMesh = false;
        BLE_Mesh_saveInfoActive();
        info_provision.state_gateway = false;
        BLE_Mesh_saveInfoProvision();
        log_warning("Disable Mode Ble Mesh -> Enable Mode Ble");
    }
    BLE_Mesh_reportComMode();
    return true;
}

void BLE_Mesh_deleteAllSetting()
{
    FlashHandler_eraseAllData(NAMESPACE_BLE_MESH_CORE);
    FlashHandler_eraseAllData(NAMESPACE_BLE_MESH_INFO);
    BLE_Mesh_PublishStateProvisioning("", "", false);
}

void BLE_Mesh_resetProgressProvisioning()
{
    FlashHandler_eraseAllData(NAMESPACE_BLE_MESH_CORE);
    BLE_Mesh_deleteInfoProvision();
    BLE_Mesh_PublishStateProvisioning("", "", false);
    ESP_resetChip();
}

/***********************************************/