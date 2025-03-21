/**
 ******************************************************************************
 * @file    OutputControl.cpp
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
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
#include "UartTouch.h"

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

#ifdef USE_LED_CHANGE
// #define LEDC_DUTY_RESOLUTION    LEDC_TIMER_13_BIT
// #define LEDC_MAX_DUTY    		8192	// 2^LEDC_TIMER_13_BIT=8192
#endif

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern uint8_t g_socketState[NUM_SOCKET];
// extern ble_mesh_info_provision info_provision;

/*******************************************************************************
 * Variables
 ******************************************************************************/
// const gpio_num_t ledTable[NUMBER_LED] = {
// 	LED_BLUE,
// 	LED_GREEN,
// 	LED_RED,
// };

// icon_enale_t iconEnable = {1,{0,23}};

// #ifdef USE_LED_CHANGE
// ledc_channel_config_t ledc_channel[NUMBER_LED];
// #endif

/*******************************************************************************
 * Initialize Led
 ******************************************************************************/
#ifdef USE_LED_CHANGE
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
// 	for (uint8_t i = 0; i < NUMBER_LED; ++i)
// 	{
// 		ledc_channel[i].channel = (ledc_channel_t)(LEDC_CHANNEL_0 + i);
// 		ledc_channel[i].duty = 0;
// 		ledc_channel[i].gpio_num = ledTable[i];
// 		ledc_channel[i].speed_mode = LEDC_HIGH_SPEED_MODE;
// 		ledc_channel[i].hpoint = 0;
// 		ledc_channel[i].timer_sel = LEDC_TIMER_0;
// 		ledc_channel_config(&ledc_channel[i]);
// 	}
// 	ledc_fade_func_install(0);
// }

#else
// void Out_gpioInit()
// {
// 	gpio_config_t io_conf;
// 	//disable interrupt
// 	io_conf.intr_type = GPIO_INTR_DISABLE;
// 	//set as output mode
// 	io_conf.mode = GPIO_MODE_OUTPUT;
// 	uint64_t outputPinSel = 0;
// 	for (uint8_t i = 0; i < NUMBER_LED; ++i)
// 	{
// 		outputPinSel |= ((uint64_t)1 << ledTable[i]);
// 	}
// 	io_conf.pin_bit_mask = outputPinSel;
// 	//disable pull-down mode
// 	io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
// 	//disable pull-up mode
// 	io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
// 	//configure GPIO with the given settings
// 	gpio_config(&io_conf);
// }
#endif

void Out_initializeLed()
{
	Out_initLedRelay();
#ifdef USE_LED_CHANGE
	// Out_ledChangeInit();
#else
	// Out_gpioInit();
#endif
	Out_ledStart();
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
#ifdef USE_LED_CHANGE
// void Out_setLedChange(uint8_t led_status, uint8_t percent)
// {
// 	uint32_t set_duty = LEDC_MAX_DUTY - LEDC_MAX_DUTY*((float)percent/100);
// 	ledc_set_duty(ledc_channel[led_status].speed_mode, ledc_channel[led_status].channel, set_duty);
//     ledc_update_duty(ledc_channel[led_status].speed_mode, ledc_channel[led_status].channel);
// }

// void Out_setLedChangeFade(uint8_t led_status, uint8_t percent, uint16_t time_ms)
// {
// 	uint32_t set_duty = LEDC_MAX_DUTY - LEDC_MAX_DUTY*((float)percent/100);
// 	ledc_set_fade_with_time(ledc_channel[led_status].speed_mode, ledc_channel[led_status].channel, set_duty, time_ms);
//     ledc_fade_start(ledc_channel[led_status].speed_mode, ledc_channel[led_status].channel, LEDC_FADE_NO_WAIT);
// }

#else
// void Out_setLed(gpio_num_t gpio_num, uint8_t state)
// {
// 	gpio_set_level(gpio_num, !state);
// }
#endif

void Out_setAllLed(uint8_t state)
{
#ifdef USE_LED_CHANGE
	// for (uint8_t i = 0; i < NUMBER_LED; i++)
	// {
	// 	if (state) Out_setLedChange(i, 100);
	// 	else  Out_setLedChange(i, 0);
	// }
#else
	// for (uint8_t i = 0; i < NUMBER_LED; i++)
	// {
	// 	Out_setLed(ledTable[i], state);
	// }
#endif
}

void Out_setLedColor(uint8_t color)
{
	switch (color)
	{
#ifdef USE_LED_CHANGE
		// case COLOR_NONE:
		// 	Out_setAllLed(0);
		// 	break;
		// case COLOR_BLUE:
		// 	Out_setLedChange(LED_STATUS_BLUE, 100);
		// 	Out_setLedChange(LED_STATUS_GREEN, 0);
		// 	Out_setLedChange(LED_STATUS_RED, 0);
		// 	break;
		// case COLOR_GREEN:
		// 	Out_setLedChange(LED_STATUS_BLUE, 0);
		// 	Out_setLedChange(LED_STATUS_GREEN, 100);
		// 	Out_setLedChange(LED_STATUS_RED, 0);
		// 	break;
		// case COLOR_RED:
		// 	Out_setLedChange(LED_STATUS_BLUE, 0);
		// 	Out_setLedChange(LED_STATUS_GREEN, 0);
		// 	Out_setLedChange(LED_STATUS_RED, 100);
		// 	break;
		// case COLOR_YELLOW:
		// 	Out_setLedChange(LED_STATUS_BLUE, 0);
		// 	Out_setLedChange(LED_STATUS_GREEN, 100);
		// 	Out_setLedChange(LED_STATUS_RED, 100);
		// 	break;
		// case COLOR_PINK:
		// 	Out_setLedChange(LED_STATUS_BLUE, 100);
		// 	Out_setLedChange(LED_STATUS_GREEN, 0);
		// 	Out_setLedChange(LED_STATUS_RED, 100);
		// 	break;
		// case COLOR_CYAN:
		// 	Out_setLedChange(LED_STATUS_BLUE, 100);
		// 	Out_setLedChange(LED_STATUS_GREEN, 100);
		// 	Out_setLedChange(LED_STATUS_RED, 0);
		// 	break;
		// case COLOR_WHITE:
		// 	Out_setAllLed(1);
		// 	break;
		// default:
		// 	break;
#else
		// case COLOR_NONE:
		// 	Out_setAllLed(0);
		// 	break;
		// case COLOR_BLUE:
		// 	Out_setLed(ledTable[LED_STATUS_BLUE], 1);
		// 	Out_setLed(ledTable[LED_STATUS_GREEN], 0);
		// 	Out_setLed(ledTable[LED_STATUS_RED], 0);
		// 	break;
		// case COLOR_GREEN:
		// 	Out_setLed(ledTable[LED_STATUS_BLUE], 0);
		// 	Out_setLed(ledTable[LED_STATUS_GREEN], 1);
		// 	Out_setLed(ledTable[LED_STATUS_RED], 0);
		// 	break;
		// case COLOR_RED:
		// 	Out_setLed(ledTable[LED_STATUS_BLUE], 0);
		// 	Out_setLed(ledTable[LED_STATUS_GREEN], 0);
		// 	Out_setLed(ledTable[LED_STATUS_RED], 1);
		// 	break;
		// case COLOR_YELLOW:
		// 	Out_setLed(ledTable[LED_STATUS_BLUE], 0);
		// 	Out_setLed(ledTable[LED_STATUS_GREEN], 1);
		// 	Out_setLed(ledTable[LED_STATUS_RED], 1);
		// 	break;
		// case COLOR_PINK:
		// 	Out_setLed(ledTable[LED_STATUS_BLUE], 1);
		// 	Out_setLed(ledTable[LED_STATUS_GREEN], 0);
		// 	Out_setLed(ledTable[LED_STATUS_RED], 1);
		// 	break;
		// case COLOR_CYAN:
		// 	Out_setLed(ledTable[LED_STATUS_BLUE], 1);
		// 	Out_setLed(ledTable[LED_STATUS_GREEN], 1);
		// 	Out_setLed(ledTable[LED_STATUS_RED], 0);
		// 	break;
		// case COLOR_WHITE:
		// 	Out_setAllLed(1);
		// 	break;
		// default:
		// 	break;
#endif
	}
}

// void Out_setEnableIcon(bool isEnable, uint8_t rangeStart, uint8_t rangeStop)
// {
// 	iconEnable.enable = isEnable;
// 	iconEnable.range[0] = rangeStart;
// 	iconEnable.range[1] = rangeStop;
// 	FlashHandler_saveIconEnableInStore();
	
// 	char buf[MAX_LEN_MSG_USER_SMARTHIZ] = "";
// 	sprintf(buf, "{\"d\":[%d,%d,%d,%d]}", TID_UP_F_ICON_ENABLE, iconEnable.enable, iconEnable.range[0], iconEnable.range[1]);
//     BLE_Mesh_nodeSendStringToGateway(buf, PRO_CODE_F_ICON_ENABLE);
// }

void Out_ledStart()
{
	Out_setRelay(RELAY_1_ON);
	Out_setRelay(RELAY_2_ON);
#ifdef USE_LED_CHANGE
	// for (uint8_t i = 0; i < NUMBER_LED; i++) 
    // {
    //     Out_setLedChangeFade(i, 0, 1500);
    // }
	// vTaskDelay(1500/ portTICK_RATE_MS);
	// Out_setAllLed(0);
#else
	// Out_setAllLed(1);
	// vTaskDelay(1500/ portTICK_RATE_MS);
	// Out_setAllLed(0);
#endif
}

void Out_ledWaitConnect()
{
	// static uint32_t timeCountLedToggle = 0;
	// if (timeCountLedToggle == 0)
	// {
	// 	timeCountLedToggle = xTaskGetTickCount();
	// 	Out_setLedColor(COLOR_GREEN);
	// }
	// if ((xTaskGetTickCount() - timeCountLedToggle) > 800)
	// {
	// 	Out_setLedColor(COLOR_YELLOW);
	// 	if ((xTaskGetTickCount() - timeCountLedToggle) > 1600) timeCountLedToggle = 0;
	// }
}

void Out_ledFailConnect()
{
	// for (uint8_t i = 0; i < 5; i++)
    // {
    //     Out_setLedColor(COLOR_RED);
    //     vTaskDelay(200/ portTICK_PERIOD_MS);
    //     Out_setLedColor(COLOR_NONE);
    //     vTaskDelay(200/ portTICK_PERIOD_MS);
    // }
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
	// static uint32_t timeBeginHardReset = 0, timeChangeHardReset = 0;
	// if (timeBeginHardReset == 0)
	// {
	// 	timeBeginHardReset = xTaskGetTickCount();
	// 	Out_setLedColor(COLOR_CYAN);
	// }
	// if ((xTaskGetTickCount() - timeBeginHardReset) > 5000)
	// {
	// 	if (timeChangeHardReset == 0) 
	// 	{
	// 		timeChangeHardReset = xTaskGetTickCount();
	// 		Out_setLedColor(COLOR_RED);
	// 	}
	// 	if ((xTaskGetTickCount() - timeChangeHardReset) > 400) 
	// 	{
	// 		Out_setLedColor(COLOR_NONE);
	// 		if ((xTaskGetTickCount() - timeChangeHardReset) > 800) timeChangeHardReset = 0;
	// 	}
	// }
}

void Out_ledBleMesh()
{
	// Out_setLedColor(COLOR_CYAN);
}

/*******************************************************************************
 * Process MCU
 ******************************************************************************/
// void Out_initResetMcuRa()
// {
// 	gpio_pad_select_gpio(RESET_MCU_RA);
//     gpio_set_direction(RESET_MCU_RA, GPIO_MODE_OUTPUT);
//     printf("Output_Control: Init Pin Reset MCU RA\n");
// }

// void Out_deinitResetMcuRa()
// {
//     gpio_set_direction(RESET_MCU_RA, GPIO_MODE_DISABLE);
//     printf("Output_Control: Deinit Pin Reset MCU RA\n");	
// }

// void Out_initResetMcuMsp()
// {
// 	gpio_pad_select_gpio(RESET_MCU_MSP);
//     gpio_set_direction(RESET_MCU_MSP, GPIO_MODE_OUTPUT);
//     printf("Output_Control: Init Pin Reset MCU MSP\n");
// }

// void Out_deinitResetMcuMsp()
// {
//     gpio_set_direction(RESET_MCU_MSP, GPIO_MODE_DISABLE);
//     printf("Output_Control: Deinit Pin Reset MCU MSP\n");	
// }

// void Reset_MCU_RA()
// {
// 	Out_initResetMcuRa();
//     gpio_set_level(RESET_MCU_RA, 1);
//     vTaskDelay(10/ portTICK_RATE_MS);
//     gpio_set_level(RESET_MCU_RA, 0);
// 	Out_deinitResetMcuRa();		
// }

// void Reset_MCU_MSP()
// {
// 	Out_initResetMcuMsp();
//     gpio_set_level(RESET_MCU_MSP, 1);
//     vTaskDelay(10/ portTICK_RATE_MS);
//     gpio_set_level(RESET_MCU_MSP, 0);
// 	Out_deinitResetMcuMsp();		
// }

void Restart_Socket(bool state)
{
	// if (state == true)
	// {
    //     MQTT_PublishDataCommon( "1", PROPERTY_CODE_DEVICE_RESET);
	// 	Reset_MCU_MSP();
	// 	vTaskDelay(100/ portTICK_RATE_MS);
	// 	Reset_MCU_RA();
	// 	vTaskDelay(100/ portTICK_RATE_MS);
    //     ESP_resetChip();		
	// }
}

/*******************************************************************************
 * Process Led & Relay
 ******************************************************************************/
void Out_initLedRelay()
{
	// Init Led
	gpio_pad_select_gpio(LED_BLUE_R1);
    gpio_set_direction(LED_BLUE_R1, GPIO_MODE_OUTPUT);

	gpio_pad_select_gpio(LED_RED_R1);
    gpio_set_direction(LED_RED_R1, GPIO_MODE_OUTPUT);

	gpio_pad_select_gpio(LED_BLUE_R2);
    gpio_set_direction(LED_BLUE_R2, GPIO_MODE_OUTPUT);

	gpio_pad_select_gpio(LED_RED_R2);
    gpio_set_direction(LED_RED_R2, GPIO_MODE_OUTPUT);

	// Init Relay
	gpio_pad_select_gpio(GPIO_RELAY_1);
    gpio_set_direction(GPIO_RELAY_1, GPIO_MODE_OUTPUT);

	gpio_pad_select_gpio(GPIO_RELAY_2);
    gpio_set_direction(GPIO_RELAY_2, GPIO_MODE_OUTPUT);
}

void Out_setRelay(relay_status relay_status_t)
{
	switch (relay_status_t)
	{
		case RELAY_1_ON:
			gpio_set_level(GPIO_RELAY_1, 1);
			gpio_set_level(LED_BLUE_R1, 1);
			gpio_set_level(LED_RED_R1, 0);
			g_socketState[SOCKET_1] = 1;
			break;
		case RELAY_1_OFF:
			gpio_set_level(GPIO_RELAY_1, 0);
			gpio_set_level(LED_BLUE_R1, 0);
			gpio_set_level(LED_RED_R1, 1);
			g_socketState[SOCKET_1] = 0;
			break;
		case RELAY_2_ON:
			gpio_set_level(GPIO_RELAY_2, 1);
			gpio_set_level(LED_BLUE_R2, 1);
			gpio_set_level(LED_RED_R2, 0);
			g_socketState[SOCKET_2] = 1;
			break;
		case RELAY_2_OFF:
			gpio_set_level(GPIO_RELAY_2, 0);
			gpio_set_level(LED_BLUE_R2, 0);
			gpio_set_level(LED_RED_R2, 1);
			g_socketState[SOCKET_2] = 0;
			break;
	}
}

void Out_setToggleSocket(uint8_t socket_number)
{
	if (socket_number == SOCKET_1)
	{
		if (g_socketState[SOCKET_1]) 
		{
			Out_setRelay(RELAY_1_OFF);
			uartVoice_sendGetEnergy();
		}
		else Out_setRelay(RELAY_1_ON);
	}
	else if (socket_number == SOCKET_2)
	{
		if (g_socketState[SOCKET_2]) 
		{
			Out_setRelay(RELAY_2_OFF);
			uartVoice_sendGetEnergy();
		}
		else Out_setRelay(RELAY_2_ON);
	}
}

/***********************************************/