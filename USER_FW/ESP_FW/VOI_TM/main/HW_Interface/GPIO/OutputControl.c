/**
 ******************************************************************************
 * @file    OutputControl.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "OutputControl.h"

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

#define LEDC_DUTY_RESOLUTION    LEDC_TIMER_10_BIT
#define LEDC_MAX_DUTY    		(1024)

#define GPIO_OUTPUT_PIN_SEL  	((1ULL<<LED_RED) | (1ULL<<LED_GREEN) | (1ULL<<LED_BLUE) | (1ULL<<RELAY_CTL) | (1ULL<<LOCK_MANUAL))
#define GPIO_INPUT_PIN_SEL  	((1ULL<<RELAY_STATUS))

/*******************************************************************************
 * Variables
 ******************************************************************************/
ledc_channel_config_t ledc_channel;

/*******************************************************************************
 * Initialize GPIO
 ******************************************************************************/
void GPIO_ledcTimerInit()
{
	ledc_timer_config_t ledc_timer = {
		.speed_mode = LEDC_LOW_SPEED_MODE,
		.timer_num = LEDC_TIMER_0,
		.duty_resolution = LEDC_DUTY_RESOLUTION,
		.freq_hz = 5000,
		.clk_cfg = LEDC_AUTO_CLK
	};
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));
}

void GPIO_ledChangeInit()
{
	GPIO_ledcTimerInit();
	ledc_channel.channel = (ledc_channel_t)(LEDC_CHANNEL_0);
	ledc_channel.duty = 0;
	ledc_channel.gpio_num = LED_SWITCH;
	ledc_channel.speed_mode = LEDC_LOW_SPEED_MODE;
	ledc_channel.hpoint = 0;
	ledc_channel.timer_sel = LEDC_TIMER_0;
	ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));
	ESP_ERROR_CHECK(ledc_fade_func_install(0));
}

void GPIO_init()
{
	gpio_config_t io_conf_out;
	io_conf_out.intr_type = GPIO_INTR_DISABLE;
	io_conf_out.mode = GPIO_MODE_OUTPUT;
	io_conf_out.pin_bit_mask = GPIO_OUTPUT_PIN_SEL;
	io_conf_out.pull_down_en = GPIO_PULLDOWN_DISABLE;
	io_conf_out.pull_up_en = GPIO_PULLUP_DISABLE;
	gpio_config(&io_conf_out);

	gpio_reset_pin(RELAY_STATUS);
	gpio_set_direction(RELAY_STATUS, GPIO_MODE_INPUT);
}

void GPIO_Initialize()
{
	// GPIO_ledChangeInit();
	// GPIO_init();
	// Out_setLockManual(1);
	// Out_setAllLed_RGB(0);
	// Out_setLedSwitch(100);
	// Out_setLedSwitchFade(100, 1000);
	vTaskDelay(100/portTICK_PERIOD_MS);
}

/*******************************************************************************
 * Led Functions
 ******************************************************************************/
void Out_setLedChange(uint8_t percent)
{
	uint32_t set_duty = LEDC_MAX_DUTY - LEDC_MAX_DUTY*((float)percent/100);
	ledc_set_duty(ledc_channel.speed_mode, ledc_channel.channel, set_duty);
    ledc_update_duty(ledc_channel.speed_mode, ledc_channel.channel);
}

void Out_setLedChangeFade(uint8_t percent, uint16_t time_ms)
{
	uint32_t set_duty = LEDC_MAX_DUTY - LEDC_MAX_DUTY*((float)percent/100);
	ledc_set_fade_with_time(ledc_channel.speed_mode, ledc_channel.channel, set_duty, time_ms);
    ledc_fade_start(ledc_channel.speed_mode, ledc_channel.channel, LEDC_FADE_WAIT_DONE);
}

void Out_setLed(gpio_num_t gpio, uint8_t state)
{
	gpio_set_level(gpio, !state);
}

void Out_setLockManual(uint8_t state)
{
	gpio_set_level(LOCK_MANUAL, state);
	log_warning("Set Lock Manual Touch: %d", state);
}

void Out_setRelay(gpio_num_t gpio, uint8_t state)
{
	uint8_t state_current = gpio_get_level(RELAY_STATUS);
	// log_warning("RELAY_STATUS: %d", state_current);
	if (state_current == state) return;

	gpio_set_level(gpio, 1);
	vTaskDelay(10/portTICK_PERIOD_MS);
	gpio_set_level(gpio, 0);
}

void Out_setAllLed_RGB(uint8_t state)
{
	Out_setLed(LED_BLUE, state);
	Out_setLed(LED_GREEN, state);
	Out_setLed(LED_RED, state);
}

void Out_setLedSwitch(int8_t percent)
{
	if (percent >= 100) percent = 100;
	else if (percent <= 0) percent = 0;
	
	Out_setLedChange(percent);
	log_warning("Set Led Back Light %d Percent", percent);
}

void Out_setLedSwitchFade(int8_t percent, uint32_t time)
{
	if (percent >= 100) percent = 100;
	else if (percent <= 0) percent = 0;
	
	Out_setLedChangeFade(percent, time);
	log_warning("Set Led Back Light Fade -> %d Percent, Time %lums", percent, time);
}

void Out_setLedColor(uint8_t color)
{
	switch (color)
	{
		case COLOR_NONE:
			Out_setAllLed_RGB(0);
			break;
		case COLOR_BLUE:
			Out_setLed(LED_BLUE, 1);
			Out_setLed(LED_GREEN, 0);
			Out_setLed(LED_RED, 0);
			break;
		case COLOR_GREEN:
			Out_setLed(LED_BLUE, 0);
			Out_setLed(LED_GREEN, 1);
			Out_setLed(LED_RED, 0);
			break;
		case COLOR_RED:
			Out_setLed(LED_BLUE, 0);
			Out_setLed(LED_GREEN, 0);
			Out_setLed(LED_RED, 1);
			break;
		case COLOR_YELLOW:
			Out_setLed(LED_BLUE, 0);
			Out_setLed(LED_GREEN, 1);
			Out_setLed(LED_RED, 1);
			break;
		case COLOR_PINK:
			Out_setLed(LED_BLUE, 1);
			Out_setLed(LED_GREEN, 0);
			Out_setLed(LED_RED, 1);
			break;
		case COLOR_CYAN:
			Out_setLed(LED_BLUE, 1);
			Out_setLed(LED_GREEN, 1);
			Out_setLed(LED_RED, 0);
			break;
		case COLOR_WHITE:
			Out_setAllLed_RGB(1);
			break;
	}
}

void Out_ledWaitConnect()
{
	static uint32_t timeCountLedWaitConnect = 0;
	if (timeCountLedWaitConnect == 0)
	{
		timeCountLedWaitConnect = xTaskGetTickCount();
		Out_setLedColor(COLOR_GREEN);
	}
	if ((xTaskGetTickCount() - timeCountLedWaitConnect) > 800)
	{
		Out_setLedColor(COLOR_YELLOW);
		if ((xTaskGetTickCount() - timeCountLedWaitConnect) > 1600) timeCountLedWaitConnect = 0;
	}
}

void Out_ledFailConnect()
{
	for (uint8_t i = 0; i < 5; i++)
    {
        Out_setLedColor(COLOR_RED);
        vTaskDelay(200/portTICK_PERIOD_MS);
        Out_setLedColor(COLOR_NONE);
        vTaskDelay(200/portTICK_PERIOD_MS);
    }
}

void Out_ledAddUser()
{
	static uint32_t timeCountLedToggle = 0;
	static uint8_t change_led = 1;
	if (timeCountLedToggle == 0)
	{
		timeCountLedToggle = xTaskGetTickCount();
		Out_setLedColor(change_led);
		change_led++;
	}
	if ((xTaskGetTickCount() - timeCountLedToggle) > 500)
	{
		timeCountLedToggle = 0;
		if (change_led == COLOR_WHITE) change_led = 1;
	}
}

void Out_ledHardReset()
{
	static uint32_t timeBeginHardReset = 0, timeChangeHardReset = 0;
	if (timeBeginHardReset == 0)
	{
		timeBeginHardReset = xTaskGetTickCount();
		Out_setLedColor(COLOR_PINK);
	}
	if ((xTaskGetTickCount() - timeBeginHardReset) > 5000)
	{
		if (timeChangeHardReset == 0) 
		{
			timeChangeHardReset = xTaskGetTickCount();
			Out_setLedColor(COLOR_RED);
		}
		if ((xTaskGetTickCount() - timeChangeHardReset) > 400) 
		{
			Out_setLedColor(COLOR_NONE);
			if ((xTaskGetTickCount() - timeChangeHardReset) > 800) timeChangeHardReset = 0;
		}
	}
}

/***********************************************/