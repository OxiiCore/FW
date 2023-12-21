/**
 ******************************************************************************
 * @file    OutputControl.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "OutputControl.h"
#include "MqttHandler.h"
#include "Gateway_config.h"
#include "UART_Handler.h"
#include "FlashHandler.h"
#include <stdlib.h>
#include "WatchDog.h"
#include "MKP_W_Protocol.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Output_Control"

#ifndef DISABLE_LOG_ALL
#define OUTPUT_CONTROL_LOG_INFO_ON
#endif

#ifdef OUTPUT_CONTROL_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

/*******************************************************************************
 * Variables
 ******************************************************************************/
const gpio_num_t initOutputs[NUM_OF_OUTPUT] = {
	LED1,
	LED2,
	LED3,
};

const gpio_num_t ledTable[NUM_OF_LED] = {
	LED1,
	LED2,
	LED3,
};

icon_enale_t iconEnable = {1,{0,23}};

/*******************************************************************************
 * Initialize Led
 ******************************************************************************/
void Out_initAllOutput()
{
	gpio_config_t io_conf;
	//disable interrupt
	io_conf.intr_type = GPIO_INTR_DISABLE;
	//set as output mode
	io_conf.mode = GPIO_MODE_OUTPUT;
	uint64_t outputPinSel = 0;
	for (int i = 0; i < NUM_OF_OUTPUT; ++i)
	{
		outputPinSel |= ((uint64_t)1 << initOutputs[i]);
	}
	io_conf.pin_bit_mask = outputPinSel;
	//disable pull-down mode
	io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
	//disable pull-up mode
	io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
	//configure GPIO with the given settings
	gpio_config(&io_conf);
	// Out_setAllOutput(0);
	Out_ledStart();
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void Out_setGpioState(gpio_num_t gpio_num, uint8_t state)
{
	gpio_set_level(gpio_num,state);
}

void Out_toggleAllLed()
{
	for (int i = 0; i < NUM_OF_LED; i++)
	{
		gpio_set_level(ledTable[i], !gpio_get_level(ledTable[i]));
	}
}

void Out_setAllLed(uint8_t state)
{
	for (int i = 0; i < NUM_OF_LED; i++)
	{
		gpio_set_level(ledTable[i], state);
	}
}

void Out_setAllOutput(uint8_t state)
{
	for (int i = 0; i < NUM_OF_OUTPUT; ++i)
	{
		gpio_set_level(initOutputs[i], state);
	}
}

void Out_setLedIdx(uint8_t led, uint8_t state)
{
	gpio_set_level(ledTable[led], state);
}

void Out_setLedWifi(uint8_t color)
{
	if(color == COLOR_WIFI_NONE)
	{
		gpio_set_level(ledTable[LED_STATUS_WIFI_BLUE], 0);
		gpio_set_level(ledTable[LED_STATUS_WIFI_YELLOW], 0);
	}
	else if(color == COLOR_WIFI_BLUE)
	{
		gpio_set_level(ledTable[LED_STATUS_WIFI_BLUE], 1);
		gpio_set_level(ledTable[LED_STATUS_WIFI_YELLOW], 0);
	}
	else if(color == COLOR_WIFI_YELLOW)
	{
		gpio_set_level(ledTable[LED_STATUS_WIFI_BLUE], 0);
		gpio_set_level(ledTable[LED_STATUS_WIFI_YELLOW], 1);
	}
}

void Out_setEnableIcon(bool isEnable, uint8_t rangeStart, uint8_t rangeStop)
{
	iconEnable.enable = isEnable;
	iconEnable.range[0] = rangeStart;
	iconEnable.range[1] = rangeStop;
	FlashHandler_saveIconEnableInStore();
}

void Out_ledStart()
{
	Out_setAllLed(1);
	vTaskDelay(1500/ portTICK_RATE_MS);
	Out_setAllLed(0);
}

void Out_ledWaitConnect()
{
	static uint32_t timeCountLedToggle = 0;
	if (timeCountLedToggle == 0)
	{
		timeCountLedToggle = xTaskGetTickCount();
		Out_setLedWifi(COLOR_WIFI_BLUE);
	}
	if ((xTaskGetTickCount() - timeCountLedToggle) > 800)
	{
		Out_setLedWifi(COLOR_WIFI_YELLOW);
		if ((xTaskGetTickCount() - timeCountLedToggle) > 1600) timeCountLedToggle = 0;
	}
}

void Out_ledFailConnect()
{
	for (uint8_t i = 0; i < 5; i++)
    {
        Out_setLedWifi(COLOR_WIFI_YELLOW);
        vTaskDelay(200/ portTICK_PERIOD_MS);
        Out_setLedWifi(COLOR_WIFI_NONE);
        vTaskDelay(200/ portTICK_PERIOD_MS);
    }
}

void Out_ledAddUser()
{
	static uint32_t timeCountLedBlink = 0;
	if (timeCountLedBlink == 0)
	{
		timeCountLedBlink = xTaskGetTickCount();
		gpio_set_level(ledTable[LED_STATUS_WIFI_BLUE], 1);
		gpio_set_level(ledTable[LED_STATUS_WIFI_YELLOW], 1);
	}
	if ((xTaskGetTickCount() - timeCountLedBlink) > 600)
	{
		gpio_set_level(ledTable[LED_STATUS_WIFI_BLUE], 0);
		gpio_set_level(ledTable[LED_STATUS_WIFI_YELLOW], 0);
		if ((xTaskGetTickCount() - timeCountLedBlink) > 1200) timeCountLedBlink = 0;
	}
}

void Out_ledHardReset()
{
	static uint32_t timeCountHardReset = 0;
	if (timeCountHardReset == 0)
	{
		timeCountHardReset = xTaskGetTickCount();
		Out_setLedWifi(COLOR_WIFI_YELLOW);
	}
	if ((xTaskGetTickCount() - timeCountHardReset) > 400)
	{
		Out_setLedWifi(COLOR_WIFI_NONE);
		if ((xTaskGetTickCount() - timeCountHardReset) > 800) timeCountHardReset = 0;
	}
}

/*******************************************************************************
 * Process MCU
 ******************************************************************************/
void Out_initResetMcu()
{
	gpio_pad_select_gpio(RESET_MCU);
    gpio_set_direction(RESET_MCU, GPIO_MODE_OUTPUT);
	printf("Output_Control: Init Pin Reset MCU\n");
}

void Out_deinitResetMcu()
{
	gpio_set_direction(RESET_MCU, GPIO_MODE_DISABLE);
	printf("Output_Control: Deinit Pin Reset MCU\n");
}

void Reset_MCU()
{
	Out_initResetMcu();
	gpio_set_level(RESET_MCU, 1);
	vTaskDelay(10/ portTICK_RATE_MS);
	gpio_set_level(RESET_MCU, 0);
	Out_deinitResetMcu();
}

void Restart_Switch(bool state)
{
	if (state == true)
	{
		MQTT_PublishDataCommon( "1", PROPERTY_CODE_DEVICE_RESET);
		Reset_MCU();
		vTaskDelay(2000/ portTICK_RATE_MS);
		ESP_resetChip();
	}
	else MQTT_PublishDataCommon( "0", PROPERTY_CODE_DEVICE_RESET);
}

/***********************************************/