#include "IRrecord.h"
#include "Global.h"
#include "rmtDriver.h"
#include "driver/gpio.h"
#include "freertos/semphr.h"
#ifndef DISABLE_LOG_ALL
#define IRRECORD_LOG_INFO_ON
#endif

#ifdef IRRECORD_LOG_INFO_ON
#define log_info(format, ... ) ESP_LOGI("IRRECORD",  format , ##__VA_ARGS__)
#else
#define log_info(format, ... )
#endif


int RECV_PIN = GPIO_NUM_4;

extern SemaphoreHandle_t smpRmt;
bool irRecording = false;
bool isRmtInRx= false;
void IRrecord_start()
{
    log_info("start record IR");
    if(isRmtInRx == false)
    {
        isRmtInRx= true;
        rmtDriver_rx_init();
        // xSemaphoreGive(smpRmt);
        vTaskDelay(200/portTICK_PERIOD_MS);
    }
}

void IRrecord_stop()
{
    log_info("stop record IR");
    isRmtInRx= false;
    rmt_stopTxOrRx(false);
    vTaskDelay(200/portTICK_PERIOD_MS);
}