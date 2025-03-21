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
 * Extern Variables
 ******************************************************************************/
extern bool begin_active_device;

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void ESP_resetChip()
{
    if (!begin_active_device) Flash_saveWaitTimeActive();
    printf("Reset Chip After 10ms...\n");
    vTaskDelay(10/ portTICK_RATE_MS);
    esp_restart();
}

void ESP_resetChipWithMcu()
{
    if (!begin_active_device) Flash_saveWaitTimeActive();
    printf("Reset Chip After 1000ms...\n");
    vTaskDelay(1000/ portTICK_RATE_MS);
    uartVoice_sendMeassage("[RQS_RESET,1]");
}

/***********************************************/
