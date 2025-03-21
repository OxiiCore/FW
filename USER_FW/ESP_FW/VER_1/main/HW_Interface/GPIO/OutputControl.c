/**
 ******************************************************************************
 * @file    OutputControl.c
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "OutputControl.h"
#include "MqttHandler.h"
#include "Gateway_config.h"
#include "FlashHandler.h"
#include "SMT_Protocol.h"
#include "BLE_Mesh_handler.h"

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
 * Initialize Led
 ******************************************************************************/
void GPIO_Initialize()
{
	gpio_pad_select_gpio(BUTTON_1);
    gpio_set_direction(BUTTON_1, GPIO_MODE_OUTPUT);
	gpio_pad_select_gpio(BUTTON_2);
    gpio_set_direction(BUTTON_2, GPIO_MODE_OUTPUT);
	gpio_pad_select_gpio(BUTTON_3);
    gpio_set_direction(BUTTON_3, GPIO_MODE_OUTPUT);
	gpio_pad_select_gpio(BUTTON_4);
    gpio_set_direction(BUTTON_4, GPIO_MODE_OUTPUT);
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void Out_ledWaitConnect()
{

}

void Out_ledFailConnect()
{

}

void Out_ledHardReset()
{

}

void Out_setButton(gpio_num_t gpio_num)
{
	gpio_set_level(gpio_num, 1);
	vTaskDelay(200/portTICK_PERIOD_MS);
	gpio_set_level(gpio_num, 0);
}

void Out_processDoor(char *cmd)
{
	if (strcmp(cmd, "OPEN") == 0) 
	{
		// 5f4f54443a554e4c4f434b04
		log_warning("Command Unlock");
		Out_setButton(BUTTON_4);

		vTaskDelay(2000/portTICK_PERIOD_MS);

		// 5f4f54443a4f50454e04
		log_warning("Command Open");
		Out_setButton(BUTTON_1);
	}
	else if (strcmp(cmd, "CLOSE") == 0) 
	{
		// 5f4f54443a554e4c4f434b04
		log_warning("Command Unlock");
		Out_setButton(BUTTON_4);

		vTaskDelay(2000/portTICK_PERIOD_MS);

		// 5f4f54443a434c4f534504
		log_warning("Command Close");
		Out_setButton(BUTTON_2);
	}
	else if (strcmp(cmd, "UNLOCK") == 0) 
	{
		// 5f4f54443a554e4c4f434b04
		log_warning("Command Unlock");
		Out_setButton(BUTTON_4);
	}
	else if (strcmp(cmd, "PAUSE") == 0) 
	{
		// 5f4f54443a504155534504
		log_warning("Command Pause");
		Out_setButton(BUTTON_3);
	}
	else 
	{
		log_error("Command Invalid");
	}
}

/***********************************************/