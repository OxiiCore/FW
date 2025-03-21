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
#include "ProtocolHandler.h"
#include "MqttHandler.h"
#include "WatchDog.h"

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

#define GPIO_OUTPUT_PIN_SEL  	((1ULL<<AUDIO_EN) | (1ULL<<DK_RES) | (1ULL<<DK_MD) | (1ULL<<HMI_RES) | (1ULL<<HMI_MD))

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
	ledc_channel.gpio_num = LED_INDICATE;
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
}

void GPIO_Initialize()
{
	GPIO_ledChangeInit();
	GPIO_init();
	Out_setLedPercent(0);
	vTaskDelay(100/portTICK_PERIOD_MS);
}

/*******************************************************************************
 * Led Functions
 ******************************************************************************/
void Out_setLedChange(uint8_t percent)
{
	uint32_t set_duty = LEDC_MAX_DUTY*((float)percent/100);
	ledc_set_duty(ledc_channel.speed_mode, ledc_channel.channel, set_duty);
    ledc_update_duty(ledc_channel.speed_mode, ledc_channel.channel);
}

void Out_setLedChangeFade(uint8_t percent, uint16_t time_ms)
{
	uint32_t set_duty = LEDC_MAX_DUTY*((float)percent/100);
	ledc_set_fade_with_time(ledc_channel.speed_mode, ledc_channel.channel, set_duty, time_ms);
    ledc_fade_start(ledc_channel.speed_mode, ledc_channel.channel, LEDC_FADE_WAIT_DONE);
}

void Out_setLed(gpio_num_t gpio, uint8_t state)
{
	gpio_set_level(gpio, state);
}

void Out_setLedPercent(uint8_t percent)
{
	if (percent > 100) percent = 100;
	Out_setLedChange(percent);
}

void Out_setLedColor(uint8_t color)
{
	switch (color)
	{
		case COLOR_NONE:
			break;
		case COLOR_BLUE:
			break;
		case COLOR_GREEN:
			break;
		case COLOR_RED:
			break;
		case COLOR_YELLOW:
			break;
		case COLOR_PINK:
			break;
		case COLOR_CYAN:
			break;
		case COLOR_WHITE:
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

/*******************************************************************************
 * Process MCU
 ******************************************************************************/
void Out_initResetMcuRa()
{
	gpio_reset_pin(HMI_RES);
    gpio_set_direction(HMI_RES, GPIO_MODE_OUTPUT);
    printf("Output_Control: Init Pin Reset MCU RA\n");
}

void Out_deinitResetMcuRa()
{
    gpio_set_direction(HMI_RES, GPIO_MODE_DISABLE);
    printf("Output_Control: Deinit Pin Reset MCU RA\n");
}

void Out_initResetMcuRx()
{
	gpio_reset_pin(DK_RES);
    gpio_set_direction(DK_RES, GPIO_MODE_OUTPUT);
    printf("Output_Control: Init Pin Reset MCU RX\n");
}

void Out_deinitResetMcuRx()
{
    gpio_set_direction(DK_RES, GPIO_MODE_DISABLE);
    printf("Output_Control: Deinit Pin Reset MCU RX\n");
}

void Reset_MCU_RA()
{
	Out_initResetMcuRa();
    gpio_set_level(HMI_RES, 1);
    vTaskDelay(10/portTICK_PERIOD_MS);
    gpio_set_level(HMI_RES, 0);
	vTaskDelay(10/portTICK_PERIOD_MS);
    gpio_set_level(HMI_RES, 1);
	Out_deinitResetMcuRa();
}

void Reset_MCU_RX()
{
	Out_initResetMcuRa();
    gpio_set_level(DK_RES, 1);
    vTaskDelay(10/portTICK_PERIOD_MS);
    gpio_set_level(DK_RES, 0);
	vTaskDelay(10/portTICK_PERIOD_MS);
    gpio_set_level(DK_RES, 1);
	Out_deinitResetMcuRa();
}

void Restart_Device(bool state)
{
	if (state == true)
	{
		MQTT_PublishData("1", PROPERTY_CODE_DEVICE_RESET);
		Reset_MCU_RX();
		vTaskDelay(100/portTICK_PERIOD_MS);
		Reset_MCU_RA();
		vTaskDelay(100/portTICK_PERIOD_MS);
        ESP_resetChip();
	}
}

/***********************************************/