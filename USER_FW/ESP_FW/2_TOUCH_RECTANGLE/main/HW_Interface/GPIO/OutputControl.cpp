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
#include "FlashHandler.h"
#include "WatchDog.h"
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

// #define LEDC_DUTY_RESOLUTION    LEDC_TIMER_13_BIT
// #define LEDC_MAX_DUTY    		(8192)

#define LED_OUTPUT_PIN_SEL  	((1ULL<<LED_B1) | (1ULL<<LED_R1) | (1ULL<<LED_B2) | (1ULL<<LED_R2) | (1ULL<<RELAY_1) | (1ULL<<RELAY_2))

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool g_socketState[MAX_STT_RELAY];
extern ble_mesh_info_provision info_provision;

/*******************************************************************************
 * Variables
 ******************************************************************************/
// ledc_channel_config_t ledc_channel;

/*******************************************************************************
 * Initialize Led
 ******************************************************************************/
// void Out_ledcTimerInit()
// {
// 	ledc_timer_config_t ledc_timer;
// 	// resolution of PWM duty
//     ledc_timer.duty_resolution = LEDC_DUTY_RESOLUTION;
// 	// frequency of PWM signal
// 	ledc_timer.freq_hz = 5000;
// 	// timer mode
//     ledc_timer.speed_mode = LEDC_HIGH_SPEED_MODE;
// 	// timer index      	
//     ledc_timer.timer_num = LEDC_TIMER_0;
// 	// Auto select the source clock            	
//     ledc_timer.clk_cfg = LEDC_AUTO_CLK;
//     // Set configuration of timer0 for high speed channels
//     ledc_timer_config(&ledc_timer);
// }

// void Out_ledChangeInit()
// {
// 	Out_ledcTimerInit();
// 	ledc_channel.channel = (ledc_channel_t)(LEDC_CHANNEL_0);
// 	ledc_channel.duty = 0;
// 	ledc_channel.gpio_num = LED_SWITCH;
// 	ledc_channel.speed_mode = LEDC_HIGH_SPEED_MODE;
// 	ledc_channel.hpoint = 0;
// 	ledc_channel.timer_sel = LEDC_TIMER_0;
// 	ledc_channel_config(&ledc_channel);
// 	ledc_fade_func_install(0);
// }

void Out_gpioInit()
{
	gpio_config_t io_conf;
	//disable interrupt
	io_conf.intr_type = GPIO_INTR_DISABLE;
	//set as output mode
	io_conf.mode = GPIO_MODE_OUTPUT;
	//bit mask of the pins that you want to set
	io_conf.pin_bit_mask = LED_OUTPUT_PIN_SEL;
	//disable pull-down mode
	io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
	//disable pull-up mode
	io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
	//configure GPIO with the given settings
	gpio_config(&io_conf);
}

void GPIO_Initialize()
{
	// Out_ledChangeInit();
	Out_gpioInit();
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
// void Out_setLedChange(uint8_t percent)
// {
// 	uint32_t set_duty = LEDC_MAX_DUTY - LEDC_MAX_DUTY*((float)percent/100);
// 	ledc_set_duty(ledc_channel.speed_mode, ledc_channel.channel, set_duty);
//     ledc_update_duty(ledc_channel.speed_mode, ledc_channel.channel);
// }

// void Out_setLedChangeFade(uint8_t percent, uint16_t time_ms)
// {
// 	uint32_t set_duty = LEDC_MAX_DUTY - LEDC_MAX_DUTY*((float)percent/100);
// 	ledc_set_fade_with_time(ledc_channel.speed_mode, ledc_channel.channel, set_duty, time_ms);
//     ledc_fade_start(ledc_channel.speed_mode, ledc_channel.channel, LEDC_FADE_NO_WAIT);
// }

void Out_setLed(gpio_num_t gpio_num, uint8_t state)
{
	gpio_set_level(gpio_num, !state);
}

void Out_setRelay(gpio_num_t gpio_num, uint8_t state)
{
	gpio_set_level(gpio_num, state);
}

/*******************************************************************************
 * Led Indication
 ******************************************************************************/
void Out_setLedNone()
{
	Out_setLed(LED_B1, 0);
	Out_setLed(LED_R1, 0);
	Out_setLed(LED_B2, 0);
	Out_setLed(LED_R2, 0);
}

void Out_ledWaitConnect()
{
	// static uint32_t timeCountLedWaitConnect = 0;
	// if (timeCountLedWaitConnect == 0)
	// {
	// 	timeCountLedWaitConnect = xTaskGetTickCount();
	// 	Out_setLedColor(COLOR_GREEN);
	// }
	// if ((xTaskGetTickCount() - timeCountLedWaitConnect) > 800)
	// {
	// 	Out_setLedColor(COLOR_YELLOW);
	// 	if ((xTaskGetTickCount() - timeCountLedWaitConnect) > 1600) timeCountLedWaitConnect = 0;
	// }
}

void Out_ledFailConnect()
{
	Out_setLedNone();
	for (uint8_t i = 0; i < 5; i++)
    {
        Out_setLedNone();
        vTaskDelay(200/portTICK_PERIOD_MS);
        Out_setLedRelay(RELAY_1, false);
		Out_setLedRelay(RELAY_2, false);
		vTaskDelay(200/portTICK_PERIOD_MS);
    }
}

void Out_ledAddUser()
{
	// static uint32_t timeCountLedToggle = 0;
	// static uint8_t change_led = 1;
	// if (timeCountLedToggle == 0)
	// {
	// 	timeCountLedToggle = xTaskGetTickCount();
	// 	Out_setLedColor(change_led);
	// 	change_led++;
	// }
	// if ((xTaskGetTickCount() - timeCountLedToggle) > 500)
	// {
	// 	timeCountLedToggle = 0;
	// 	if (change_led == COLOR_WHITE) change_led = 1;
	// }
}

void Out_ledHardReset()
{
	static uint32_t timeBeginHardReset = 0;
	if (timeBeginHardReset == 0)
	{
		timeBeginHardReset = xTaskGetTickCount();
		Out_setLedRelay(RELAY_1, g_socketState[STT_RELAY_1]);
		Out_setLedRelay(RELAY_2, g_socketState[STT_RELAY_2]);
	}
	if ((xTaskGetTickCount() - timeBeginHardReset) > 500)
	{
		Out_setLedNone();
		if ((xTaskGetTickCount() - timeBeginHardReset) > 1000) timeBeginHardReset = 0;
	}
}

void Out_ledBleMeshProvisionFail()
{
	// static uint32_t timeBleMeshProvisionFail = 0;
	// if (timeBleMeshProvisionFail == 0)
	// {
	// 	timeBleMeshProvisionFail = xTaskGetTickCount();
	// 	Out_setLedColor(COLOR_NONE);
	// }
	// if ((xTaskGetTickCount() - timeBleMeshProvisionFail) > 800)
	// {
	// 	Out_setLedColor(COLOR_YELLOW);
	// 	if ((xTaskGetTickCount() - timeBleMeshProvisionFail) > 1600) timeBleMeshProvisionFail = 0;
	// }
}

void Out_setLedRelay(uint8_t relay, uint8_t state)
{
	switch (relay)
	{
		case RELAY_1:
			switch (state)
			{
				case RELAY_OFF:
					Out_setLed(LED_R1, 1);
					Out_setLed(LED_B1, 0);
					break;
				case RELAY_ON:
					Out_setLed(LED_R1, 0);
					Out_setLed(LED_B1, 1);
					break;
			}
			break;
		case RELAY_2:
			switch (state)
			{
				case RELAY_OFF:
					Out_setLed(LED_R2, 1);
					Out_setLed(LED_B2, 0);
					break;
				case RELAY_ON:
					Out_setLed(LED_R2, 0);
					Out_setLed(LED_B2, 1);
					break;
			}
			break;
	}
}

/*******************************************************************************
 * Process MCU
 ******************************************************************************/
void Restart_Socket(bool state)
{
	if (state == true)
	{
		vTaskDelay(100/ portTICK_RATE_MS);
        ESP_resetChip();		
	}
}

/***********************************************/