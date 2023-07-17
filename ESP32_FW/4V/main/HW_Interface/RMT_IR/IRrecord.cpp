/**
 ******************************************************************************
 * @file    IRrecord.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "IRrecord.h"
#include "Global.h"
#include "rmtDriver.h"
#include "driver/gpio.h"
#include "freertos/semphr.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "IRRECORD"

#ifndef DISABLE_LOG_ALL
#define IRRECORD_LOG_INFO_ON
#endif

#ifdef IRRECORD_LOG_INFO_ON
#define log_info(format, ... ) ESP_LOGI(TAG,  format , ##__VA_ARGS__)
#else
#define log_info(format, ... )
#endif

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
// extern SemaphoreHandle_t smpRmt;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool irRecording = false;
bool isRmtInRx= false;

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void IRrecord_start()
{
    log_info("start record IR");
    rmtDriver_rx_init();
    // xSemaphoreGive(smpRmt);
}

void IRrecord_stop()
{
    log_info("stop record IR");
    rmt_stopTxOrRx(false);
}

/***********************************************/