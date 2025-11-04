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
#include "BLD_mcuTouch.h"
#include "BLD_mcuVoice.h"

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

#define LEDC_DUTY_RESOLUTION    LEDC_TIMER_13_BIT
#define LEDC_MAX_DUTY    		(8192)

#define LED_OUTPUT_PIN_SEL  	((1ULL<<LED_RED) | (1ULL<<LED_GREEN) | (1ULL<<LED_BLUE) | (1ULL<<RELAY_CTL) | (1ULL<<LOCK_MANUAL))
#define GPIO_INPUT_PIN_SEL  	((1ULL<<RELAY_STATUS))

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool startLedVoice;
extern bool s_group1IsActive;
extern ble_mesh_info_provision info_provision;

/*******************************************************************************
 * Variables
 ******************************************************************************/
ledc_channel_config_t ledc_channel;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void Out_setLed(gpio_num_t gpio_num, uint8_t state);

/*******************************************************************************
 * Initialize Led
 ******************************************************************************/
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
	ledc_channel.channel = (ledc_channel_t)(LEDC_CHANNEL_0);
	ledc_channel.duty = 0;
	ledc_channel.gpio_num = LED_SWITCH;
	ledc_channel.speed_mode = LEDC_HIGH_SPEED_MODE;
	ledc_channel.hpoint = 0;
	ledc_channel.timer_sel = LEDC_TIMER_0;
	ledc_channel_config(&ledc_channel);
	ledc_fade_func_install(0);
}

void Out_gpioInit()
{
	gpio_config_t io_conf;
	
	// Configure output pins
	io_conf.intr_type = GPIO_INTR_DISABLE;
	io_conf.mode = GPIO_MODE_OUTPUT;
	io_conf.pin_bit_mask = LED_OUTPUT_PIN_SEL;
	io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
	io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
	gpio_config(&io_conf);
	
	// Configure input pins (RELAY_STATUS)
	// Theo sơ đồ: RLY_STATUS có R34 (100K) và R35 (2K) để pull-down
	gpio_config_t io_conf_in;
	io_conf_in.intr_type = GPIO_INTR_DISABLE;
	io_conf_in.mode = GPIO_MODE_INPUT;
	io_conf_in.pin_bit_mask = GPIO_INPUT_PIN_SEL;
	io_conf_in.pull_down_en = GPIO_PULLDOWN_ENABLE;  // Cần pull-down theo sơ đồ
	io_conf_in.pull_up_en = GPIO_PULLUP_DISABLE;
	gpio_config(&io_conf_in);
	
	log_info("RELAY_STATUS GPIO %d configured as input with pull-down", RELAY_STATUS);
}

// Đảm bảo RELAY_CTL bắt đầu ở LOW khi khởi động
static void Out_initRelayControl()
{
	gpio_reset_pin(RELAY_CTL);
	gpio_set_direction(RELAY_CTL, GPIO_MODE_OUTPUT);
	gpio_set_level(RELAY_CTL, 0);  // Bắt đầu ở LOW
	log_info("RELAY_CTL GPIO %d initialized to LOW", RELAY_CTL);
}

void GPIO_Initialize()
{
	Out_ledChangeInit();
	Out_gpioInit();
	Out_initRelayControl();  // Khởi tạo RELAY_CTL ở LOW
	Out_setLockManual(1);  // Set lock manual (unlock)
	Out_setAllLed_RGB(0);
	Out_setLedSwitch(100);
	
	// Đọc và log trạng thái relay ban đầu
	uint8_t initial_relay_state = gpio_get_level(RELAY_STATUS);
	log_info("Initial relay state from GPIO %d: %d", RELAY_STATUS, initial_relay_state);
}

/*******************************************************************************
 * Application Functions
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
    ledc_fade_start(ledc_channel.speed_mode, ledc_channel.channel, LEDC_FADE_NO_WAIT);
}

void Out_setLed(gpio_num_t gpio_num, uint8_t state)
{
	gpio_set_level(gpio_num, !state);
}

void Out_setAllLed_RGB(uint8_t state)
{
	Out_setLed(LED_BLUE, state);
	Out_setLed(LED_GREEN, state);
	Out_setLed(LED_RED, state);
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

/*******************************************************************************
 * Led Indication
 ******************************************************************************/
void Out_setLedSwitch(uint8_t percent)
{
	if (percent > 100) 
	{
		log_error("Set Percent Invalid");
		return;
	}
	
	Out_setLedChange(percent);
	log_warning("Set Led Back Light %d Percent", percent);
}

void Out_ledVoiceFade()
{	
	Out_setLedColor(COLOR_BLUE);
	if (s_group1IsActive == false) startLedVoice = false;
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
        vTaskDelay(200/ portTICK_PERIOD_MS);
        Out_setLedColor(COLOR_NONE);
        vTaskDelay(200/ portTICK_PERIOD_MS);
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

void Out_ledBleMeshProvisionFail()
{
	static uint32_t timeBleMeshProvisionFail = 0;
	if (timeBleMeshProvisionFail == 0)
	{
		timeBleMeshProvisionFail = xTaskGetTickCount();
		Out_setLedColor(COLOR_NONE);
	}
	if ((xTaskGetTickCount() - timeBleMeshProvisionFail) > 800)
	{
		Out_setLedColor(COLOR_YELLOW);
		if ((xTaskGetTickCount() - timeBleMeshProvisionFail) > 1600) timeBleMeshProvisionFail = 0;
	}
}

void Out_ledBleMeshGatewayDisconnect()
{
	static uint32_t timeBleMeshGatewayDisconnect = 0;
	if (timeBleMeshGatewayDisconnect == 0)
	{
		timeBleMeshGatewayDisconnect = xTaskGetTickCount();
		Out_setLedColor(COLOR_GREEN);
	}
	if ((xTaskGetTickCount() - timeBleMeshGatewayDisconnect) > 800)
	{
		Out_setLedColor(COLOR_RED);
		if ((xTaskGetTickCount() - timeBleMeshGatewayDisconnect) > 1600) timeBleMeshGatewayDisconnect = 0;
	}
}

void Out_ledBleMeshSubGateDisconnect()
{
	static uint32_t timeBleMeshGatewayDisconnect = 0;
	if (timeBleMeshGatewayDisconnect == 0)
	{
		timeBleMeshGatewayDisconnect = xTaskGetTickCount();
		Out_setLedColor(COLOR_YELLOW);
	}
	if ((xTaskGetTickCount() - timeBleMeshGatewayDisconnect) > 800)
	{
		Out_setLedColor(COLOR_RED);
		if ((xTaskGetTickCount() - timeBleMeshGatewayDisconnect) > 1600) timeBleMeshGatewayDisconnect = 0;
	}
}

/*******************************************************************************
 * Process MCU
 ******************************************************************************/
void Out_initResetMcuRa()
{
	gpio_pad_select_gpio(VOICE_RES_PIN);
    gpio_set_direction(VOICE_RES_PIN, GPIO_MODE_OUTPUT);
    printf("Output_Control: Init Pin Reset MCU RA\n");
}

void Out_deinitResetMcuRa()
{
    gpio_set_direction(VOICE_RES_PIN, GPIO_MODE_DISABLE);
    printf("Output_Control: Deinit Pin Reset MCU RA\n");	
}

void Out_initResetMcuMsp()
{
	gpio_pad_select_gpio(TOUCH_TEST_PIN);
    gpio_set_direction(TOUCH_TEST_PIN, GPIO_MODE_OUTPUT);
	gpio_pad_select_gpio(TOUCH_RESET_PIN);
    gpio_set_direction(TOUCH_RESET_PIN, GPIO_MODE_OUTPUT);
    printf("Output_Control: Init Pin Reset MCU MSP\n");
}

void Out_deinitResetMcuMsp()
{
    gpio_set_direction(TOUCH_TEST_PIN, GPIO_MODE_DISABLE);
	gpio_set_direction(TOUCH_RESET_PIN, GPIO_MODE_DISABLE);
    printf("Output_Control: Deinit Pin Reset MCU MSP\n");	
}

void Reset_MCU_RA()
{
	Out_initResetMcuRa();
    gpio_set_level(VOICE_RES_PIN, 1);
    vTaskDelay(10/ portTICK_RATE_MS);
    gpio_set_level(VOICE_RES_PIN, 0);
	vTaskDelay(10/ portTICK_RATE_MS);
    gpio_set_level(VOICE_RES_PIN, 1);
	Out_deinitResetMcuRa();		
}

void Reset_MCU_MSP()
{
	Out_initResetMcuMsp();
	gpio_set_level(TOUCH_RESET_PIN, 1);
    vTaskDelay(10/ portTICK_RATE_MS);
	gpio_set_level(TOUCH_RESET_PIN, 0);
	vTaskDelay(10/ portTICK_RATE_MS);
    gpio_set_level(TOUCH_TEST_PIN, 0);
	gpio_set_level(TOUCH_RESET_PIN, 1);
	Out_deinitResetMcuMsp();		
}

void Restart_Switch(bool state)
{
	if (state == true)
	{
		Reset_MCU_MSP();
		vTaskDelay(100/ portTICK_RATE_MS);
		Reset_MCU_RA();
		vTaskDelay(100/ portTICK_RATE_MS);
        ESP_resetChip();		
	}
}

/*******************************************************************************
 * Relay Control Functions
 ******************************************************************************/
void Out_setLockManual(uint8_t state)
{
	gpio_set_level(LOCK_MANUAL, state);
	log_warning("Set Lock Manual Touch: %d", state);
}

void Out_setRelay(gpio_num_t gpio, uint8_t state)
{
	uint8_t state_current = gpio_get_level(RELAY_STATUS);
	
	// Theo nguyên lý mạch: Relay được điều khiển qua Flip-flop 4013B (T-Flip-Flop)
	// Mỗi xung trên MCU_RLY (GPIO_NUM_12) sẽ TOGGLE trạng thái relay
	// Nếu trạng thái hiện tại đã bằng với trạng thái muốn set thì không làm gì
	if (state_current == state) 
	{
		log_info("Relay already at state %d (current: %d), skipping", state, state_current);
		return;
	}
	
	// Điều khiển relay bằng xung: HIGH trong 10ms rồi về LOW
	// Theo sơ đồ: MCU_RLY (HIGH) → Q5 dẫn → Collector Q5 (DFF_CLK) = LOW
	//            MCU_RLY (LOW) → Q5 ngắt → Collector Q5 (DFF_CLK) = HIGH (qua R31)
	// Flip-flop clock trên cạnh LÊN khi MCU_RLY chuyển từ HIGH → LOW
	log_info("Sending relay pulse on GPIO %d, current state: %d, target state: %d", gpio, state_current, state);
	
	// Đảm bảo bắt đầu ở LOW
	gpio_set_level(gpio, 0);
	vTaskDelay(5/portTICK_PERIOD_MS);
	
	// Tạo xung HIGH → LOW để toggle flip-flop
	gpio_set_level(gpio, 1);
	vTaskDelay(15/portTICK_PERIOD_MS);  // Tăng thời gian xung lên 15ms
	gpio_set_level(gpio, 0);
	
	// Đợi để flip-flop ổn định (cần thời gian cho mạch xử lý qua Q5, Q7, Q8, Q9)
	vTaskDelay(50/portTICK_PERIOD_MS);  // Tăng thời gian đợi lên 50ms
	
	// Đọc lại trạng thái sau khi toggle (đọc nhiều lần để chắc chắn)
	uint8_t state_after = gpio_get_level(RELAY_STATUS);
	vTaskDelay(10/portTICK_PERIOD_MS);
	uint8_t state_after2 = gpio_get_level(RELAY_STATUS);
	
	if (state_after == state_after2)  // Đọc ổn định
	{
		if (state_after == state)
		{
			log_info("Relay pulse successful: GPIO %d, state before: %d, after: %d (target: %d)", 
			         gpio, state_current, state_after, state);
		}
		else
		{
			log_warning("Relay pulse sent but state mismatch: GPIO %d, before: %d, after: %d (target: %d)", 
			            gpio, state_current, state_after, state);
			log_warning("Note: Relay is T-Flip-Flop. If state didn't change, check hardware connection or try longer pulse.");
		}
	}
	else
	{
		log_error("Relay status reading unstable: first=%d, second=%d", state_after, state_after2);
	}
}

/***********************************************/