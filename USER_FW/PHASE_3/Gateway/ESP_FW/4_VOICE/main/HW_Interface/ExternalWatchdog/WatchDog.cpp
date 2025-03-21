/**
 ******************************************************************************
 * @file    WatchDog.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "WatchDog.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "timeCheck.h"
#include "UartVoice.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "WatchDog"

#ifndef DISABLE_LOG_ALL
#define WATCHDOG_LOG_INFO_ON
#endif

#ifdef WATCHDOG_LOG_INFO_ON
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
extern bool begin_active_device;

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void ESP_resetChip()
{
    if (!begin_active_device) Flash_saveWaitTimeActive();
    log_warning("\n\r/**********Reset Chip Via Esp**********/\n\r");
    esp_restart();
}

void ESP_resetChipWithMcu()
{
    if (!begin_active_device) Flash_saveWaitTimeActive();
    log_warning("\n\r/**********Reset Chip Via Mcu**********/\n\r");
    uartVoice_sendMeassage("[RQS_RESET,1]");
}

/***********************************************/
