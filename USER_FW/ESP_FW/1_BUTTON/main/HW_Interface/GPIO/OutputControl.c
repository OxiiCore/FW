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
#include "gateway_config.h"
#include "MqttHandler.h"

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

#define GPIO_OUTPUT_PIN_SEL  	((1ULL<<LED_1) | (1ULL<<LED_2) | (1ULL<<RELAY_1))
#define GPIO_INPUT_PIN_SEL  	((1ULL<<BUTTON_1))

#define ESP_INTR_FLAG_DEFAULT 	0

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool relay_state = false;
static QueueHandle_t gpio_evt_queue = NULL;
buttonControl_t buttonControl = {BT_STATE_RELEASE, 0};

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void button_pressed_cb();
void button_release_cb();

/*******************************************************************************
 * Initialize GPIO
 ******************************************************************************/
static void IRAM_ATTR bt_isr_handler(void* arg)
{
    uint32_t gpio_num = (uint32_t) arg;
    xQueueSendFromISR(gpio_evt_queue, &gpio_num, NULL);
}

static void task_process_bt(void* arg)
{
    uint32_t bt_num = 0;

    while (1)
	{
        if (xQueueReceive(gpio_evt_queue, &bt_num, portMAX_DELAY)) 
		{
			if (gpio_get_level(bt_num) == 0) button_pressed_cb();
			else button_release_cb();
        }
    }
}

void GPIO_Initialize()
{
	gpio_config_t io_conf_out;
	//disable interrupt
	io_conf_out.intr_type = GPIO_INTR_DISABLE;
	//set as output mode
	io_conf_out.mode = GPIO_MODE_OUTPUT;
	//bit mask of the pins that you want to set
	io_conf_out.pin_bit_mask = GPIO_OUTPUT_PIN_SEL;
	//disable pull-down mode
	io_conf_out.pull_down_en = GPIO_PULLDOWN_DISABLE;
	//disable pull-up mode
	io_conf_out.pull_up_en = GPIO_PULLUP_DISABLE;
	//configure GPIO with the given settings
	gpio_config(&io_conf_out);
	Out_ledStart();

	gpio_config_t io_conf_in;
	//interrupt of rising edge
    io_conf_in.intr_type = GPIO_INTR_ANYEDGE;
    //bit mask of the pins
    io_conf_in.pin_bit_mask = GPIO_INPUT_PIN_SEL;
    //set as input mode
    io_conf_in.mode = GPIO_MODE_INPUT;
    //enable pull-up mode
    io_conf_in.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&io_conf_in);

	//create a queue to handle gpio event from isr
    gpio_evt_queue = xQueueCreate(10, sizeof(uint32_t));
    //start gpio task
    xTaskCreate(task_process_bt, "process_bt", 2048, NULL, 10, NULL);

	//install gpio isr service
    gpio_install_isr_service(ESP_INTR_FLAG_DEFAULT);
    //hook isr handler for specific gpio pin
    gpio_isr_handler_add(BUTTON_1, bt_isr_handler, (void*) BUTTON_1);
}

/*******************************************************************************
 * Led Functions
 ******************************************************************************/
void Out_setLed(gpio_num_t gpio, uint8_t state)
{
	gpio_set_level(gpio, state);
}

void Out_ledStart()
{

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

/*******************************************************************************
 * Button Functions
 ******************************************************************************/
void Out_setRelay(bool state)
{
	relay_state = state;
	gpio_set_level(RELAY_1, relay_state);
	log_warning(" [RELAY_STATE,%d]", relay_state);
	MQTT_PublishSwitchState(1, relay_state);
}

void Out_toggleRelay()
{
	relay_state = !relay_state;
	gpio_set_level(RELAY_1, relay_state);
	log_warning(" [RELAY_STATE,%d]", relay_state);
	MQTT_PublishSwitchState(1, relay_state);
}

void button_pressed_cb()
{
    buttonControl.state = BT_STATE_PRESS;
    buttonControl.time_press = xTaskGetTickCount();
}

void button_release_cb()
{
    if (buttonControl.state == BT_STATE_PRESS)
    {
        Out_toggleRelay();
    }
    buttonControl.state = BT_STATE_RELEASE;
}

void button_hold_cb(uint32_t time_hold)
{
    if (time_hold == HOLD_TIME)
    {
		log_warning(" [HARD_RESET,1]");
        GatewayConfig_hardResetInit();
    }
}

void Out_button_process()
{
	if (buttonControl.state != BT_STATE_RELEASE)
	{
		if ((xTaskGetTickCount() - buttonControl.time_press) > HOLD_TIME)
		{
			if (buttonControl.state == BT_STATE_PRESS)
			{
				buttonControl.state = BT_STATE_HOLD;
				button_hold_cb(HOLD_TIME);
			}
		}
	}
}

/***********************************************/