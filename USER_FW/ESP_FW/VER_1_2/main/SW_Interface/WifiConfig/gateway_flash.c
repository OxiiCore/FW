/**
 ******************************************************************************
 * @file    gateway_flash.c
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "gateway_flash.h"
#include "FlashHandler.h"
#include "HTG_Utility.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Gateway_Flash"

#ifndef DISABLE_LOG_ALL
#define GATEWAY_FLASH_LOG_INFO_ON
#endif

#ifdef GATEWAY_FLASH_LOG_INFO_ON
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
extern bool returnConfigWifi;

/*******************************************************************************
 * Variables
 ******************************************************************************/
infoFactoryDefault_t infoFactoryDefault = {
    .checkStateWifiDefault = true,
    .checkFactoryDefault = true,
};

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
bool GatewayFlash_saveInfoFactoryDefault()
{
    if (FlashHandler_setData(NAMESPACE_GATEWAY_FLASH, KEY_GATEWAY_DEFAULT, &infoFactoryDefault, sizeof(infoFactoryDefault)))
    {
        log_info("Set info repeater success");
        return true;
    }
    else 
    {
        log_error("Set info repeater fail");
        return false;
    }
}

void GatewayFlash_loadInfoFactoryDefault()
{
    FlashHandler_getData(NAMESPACE_GATEWAY_FLASH, KEY_GATEWAY_DEFAULT, &infoFactoryDefault);
    printf("State_Default: %d, Factory_Default: %d\n", infoFactoryDefault.checkStateWifiDefault, infoFactoryDefault.checkFactoryDefault);
}

bool GatewayFlash_saveReturnConfigWifi()
{
    if (FlashHandler_setData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi, sizeof(returnConfigWifi)))
	{
        log_info("Set return config wifi success");
		return true;
    }
    else 
	{
        log_error("Set return config wifi fail");
		return false;
    }
}

void GatewayFlash_loadReturnConfigWifi()
{
    FlashHandler_getData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI, &returnConfigWifi);
	printf("Wifi_Return: %d\n", returnConfigWifi);
}

void GatewayFlash_deleteAllConfig()
{
    FlashHandler_eraseData(NAMESPACE_GATEWAY_FLASH, KEY_GATEWAY_DEFAULT);
    FlashHandler_eraseData(NAMESPACE_RETURN_WIFI, KEY_RETURN_WIFI);
}

void GatewayFlash_setModeDefault()
{
    infoFactoryDefault.checkFactoryDefault = false;
	GatewayFlash_saveInfoFactoryDefault();
    // BLE_Mesh_comMode(false);
    ESP_resetChip();
}

/***********************************************/