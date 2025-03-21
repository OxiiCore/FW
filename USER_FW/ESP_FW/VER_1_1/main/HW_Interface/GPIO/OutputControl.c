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

// #define USE_LED_CHANGE

#ifdef USE_LED_CHANGE
#define LEDC_DUTY_RESOLUTION    	LEDC_TIMER_13_BIT
#define LEDC_MAX_DUTY    			8192
#define NUMBER_LED    			6
#else /*USE_LED_CHANGE*/
#define GPIO_OUTPUT_PIN_SEL_LED  	((1ULL<<LED_RED_1) | (1ULL<<LED_BLUE_1) | (1ULL<<LED_RED_2) | (1ULL<<LED_BLUE_2) |(1ULL<<LED_RED_3) | (1ULL<<LED_BLUE_3))
#endif /*USE_LED_CHANGE*/

/*******************************************************************************
 * Variables
 ******************************************************************************/
#ifdef USE_LED_CHANGE
gpio_num_t table_led[NUMBER_LED] = {LED_RED_1, LED_BLUE_1, LED_RED_2, LED_BLUE_2, LED_RED_3, LED_BLUE_3};
ledc_channel_config_t ledc_channel[NUMBER_LED];
#else /*USE_LED_CHANGE*/
#endif /*USE_LED_CHANGE*/

/*******************************************************************************
 * Initialize Led
 ******************************************************************************/
#ifdef USE_LED_CHANGE
void Out_ledcTimerInit()
{
	ledc_timer_config_t ledc_timer;
	// resolution of PWM duty
    ledc_timer.duty_resolution = LEDC_DUTY_RESOLUTION;
	// frequency of PWM signal
	ledc_timer.freq_hz = 5000;
	// timer mode
    ledc_timer.speed_mode = LEDC_HIGH_SPEED_MODE;
	// timer index      	
    ledc_timer.timer_num = LEDC_TIMER_0;
	// Auto select the source clock            	
    ledc_timer.clk_cfg = LEDC_AUTO_CLK;
    // Set configuration of timer0 for high speed channels
    ledc_timer_config(&ledc_timer);
}

void Out_ledChangeInit()
{
	Out_ledcTimerInit();
	for (uint8_t i = 0; i < NUMBER_LED; ++i)
	{
		ledc_channel[i].channel = (ledc_channel_t)(LEDC_CHANNEL_0 + i);
		ledc_channel[i].duty = 0;
		ledc_channel[i].gpio_num = table_led[i];
		ledc_channel[i].speed_mode = LEDC_HIGH_SPEED_MODE;
		ledc_channel[i].hpoint = 0;
		ledc_channel[i].timer_sel = LEDC_TIMER_0;
		ledc_channel_config(&ledc_channel[i]);
	}
	ledc_fade_func_install(0);
}

#else /*USE_LED_CHANGE*/
void Out_ledInit()
{
	gpio_config_t io_conf;
    //disable interrupt
    io_conf.intr_type = GPIO_PIN_INTR_DISABLE;
    //set as output mode
    io_conf.mode = GPIO_MODE_OUTPUT;
    //bit mask of the pins that you want to set
    io_conf.pin_bit_mask = GPIO_OUTPUT_PIN_SEL_LED;
    //disable pull-down mode
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    //disable pull-up mode
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    //configure GPIO with the given settings
    gpio_config(&io_conf);
}
#endif /*USE_LED_CHANGE*/

void GPIO_Initialize()
{
#ifdef USE_LED_CHANGE
	Out_ledChangeInit();
#else /*USE_LED_CHANGE*/
	Out_ledInit();
#endif /*USE_LED_CHANGE*/
	Out_ledStart();
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
#ifdef USE_LED_CHANGE
void Out_setLedChange(uint8_t led_status, uint8_t percent)
{
	uint32_t set_duty = LEDC_MAX_DUTY - LEDC_MAX_DUTY*((float)percent/100);
	ledc_set_duty(ledc_channel[led_status].speed_mode, ledc_channel[led_status].channel, set_duty);
    ledc_update_duty(ledc_channel[led_status].speed_mode, ledc_channel[led_status].channel);
}

void Out_setLedChangeFade(uint8_t led_status, uint8_t percent, uint16_t time_ms)
{
	uint32_t set_duty = LEDC_MAX_DUTY - LEDC_MAX_DUTY*((float)percent/100);
	ledc_set_fade_with_time(ledc_channel[led_status].speed_mode, ledc_channel[led_status].channel, set_duty, time_ms);
    ledc_fade_start(ledc_channel[led_status].speed_mode, ledc_channel[led_status].channel, LEDC_FADE_NO_WAIT);
}

#else /*USE_LED_CHANGE*/
void Out_setLed(gpio_num_t gpio_num, uint8_t state)
{
	gpio_set_level(gpio_num, !state);
}
#endif /*USE_LED_CHANGE*/

void Out_setLedColor(uint8_t color)
{
#ifdef USE_LED_CHANGE
	switch (color)
	{
		case COLOR_NONE:
			Out_setLedChange(LED_STATUS_RED_1, 0);
			Out_setLedChange(LED_STATUS_BLUE_1, 0);
			Out_setLedChange(LED_STATUS_RED_2, 0);
			Out_setLedChange(LED_STATUS_BLUE_2, 0);
			Out_setLedChange(LED_STATUS_RED_3, 0);
			Out_setLedChange(LED_STATUS_BLUE_3, 0);
			break;
		case COLOR_RED:
			Out_setLedChange(LED_STATUS_RED_1, 100);
			Out_setLedChange(LED_STATUS_BLUE_1, 0);
			Out_setLedChange(LED_STATUS_RED_2, 100);
			Out_setLedChange(LED_STATUS_BLUE_2, 0);
			Out_setLedChange(LED_STATUS_RED_3, 100);
			Out_setLedChange(LED_STATUS_BLUE_3, 0);
			break;
		case COLOR_BLUE:
			Out_setLedChange(LED_STATUS_RED_1, 0);
			Out_setLedChange(LED_STATUS_BLUE_1, 100);
			Out_setLedChange(LED_STATUS_RED_2, 0);
			Out_setLedChange(LED_STATUS_BLUE_2, 100);
			Out_setLedChange(LED_STATUS_RED_3, 0);
			Out_setLedChange(LED_STATUS_BLUE_3, 100);
			break;
	}
#else /*USE_LED_CHANGE*/
	switch (color)
	{
		case COLOR_NONE:
			Out_setLed(LED_RED_1, 0);
			Out_setLed(LED_BLUE_1, 0);
			Out_setLed(LED_RED_2, 0);
			Out_setLed(LED_BLUE_2, 0);
			Out_setLed(LED_RED_3, 0);
			Out_setLed(LED_BLUE_3, 0);
			break;
		case COLOR_RED:
			Out_setLed(LED_RED_1, 1);
			Out_setLed(LED_BLUE_1, 0);
			Out_setLed(LED_RED_2, 1);
			Out_setLed(LED_BLUE_2, 0);
			Out_setLed(LED_RED_3, 1);
			Out_setLed(LED_BLUE_3, 0);
			break;
		case COLOR_BLUE:
			Out_setLed(LED_RED_1, 0);
			Out_setLed(LED_BLUE_1, 1);
			Out_setLed(LED_RED_2, 0);
			Out_setLed(LED_BLUE_2, 1);
			Out_setLed(LED_RED_3, 0);
			Out_setLed(LED_BLUE_3, 1);
			break;
	}
#endif /*USE_LED_CHANGE*/
}

void Out_ledStart()
{
	Out_setLedColor(COLOR_RED);
}

void Out_ledWaitConnect()
{

}

void Out_ledFailConnect()
{

}

void Out_ledHardReset()
{

}

/***********************************************/