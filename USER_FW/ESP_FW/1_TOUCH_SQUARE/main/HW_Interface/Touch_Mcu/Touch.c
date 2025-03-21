/**
 ******************************************************************************
 * @file    Touch.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Touch.h"
#include "HTG_Utility.h"
#include "MqttHandler.h"
#include "Wifi_handler.h"
#include "gateway_config.h"
#include "ProtocolHandler.h"
#include "FlashHandler.h"
#include "OutputControl.h"
#include "timeCheck.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Touch"

#ifndef DISABLE_LOG_ALL
#define TOUCH_LOG_INFO_ON
#endif

#ifdef TOUCH_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define GPIO_INPUT_TOUCH_PIN_SEL  	    ((1ULL<<TOUCH_1))
#define ESP_INTR_FLAG_DEFAULT           0

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool g_isMqttConnected;
extern char g_product_Id[PRODUCT_ID_LEN];

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool g_switchState[MAX_STT_RELAY] = {false};
bool g_lockTouch = false;
uint8_t g_stateMode = RECOVER_STATE;
static QueueHandle_t gpio_evt_queue = NULL;
button_control_t buttonControl[MAX_STT_RELAY] = {{BT_STATE_RELEASE, 0}};

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void Touch_pressed_cb(gpio_num_t touch, uint8_t id);
static void Touch_release_cb(gpio_num_t touch, uint8_t id);
static void Touch_hold_cb(uint32_t time_hold);

/*******************************************************************************
 * Init Touch
 ******************************************************************************/
static void IRAM_ATTR Touch_isr_handler(void* arg)
{
    uint32_t gpio_num = (uint32_t) arg;
    xQueueSendFromISR(gpio_evt_queue, &gpio_num, NULL);
}

static void task_process_touch(void* arg)
{
    gpio_num_t touch_num;

    while (1)
	{
        if (xQueueReceive(gpio_evt_queue, &touch_num, portMAX_DELAY)) 
		{
            // printf("GPIO[%d] intr, val: %d\n", touch_num, gpio_get_level(touch_num));
			if (gpio_get_level(touch_num) == 1) 
            {
                if (touch_num == TOUCH_1) Touch_pressed_cb(touch_num, STT_RELAY_1);
            }
			else 
            {
                if (touch_num == TOUCH_1) Touch_release_cb(touch_num, STT_RELAY_1);
            }
        }
    }
}
static void Touch_modeStart()
{
    switch (g_stateMode)
    {
        case ALWAY_OFF:
            Touch_setRelay(RELAY_CTL, RELAY_OFF);
            break;
        case ALWAY_ON:
            Touch_setRelay(RELAY_CTL, RELAY_ON);
            break;
        case RECOVER_STATE:
            Touch_setRelay(RELAY_CTL, g_switchState[STT_RELAY_1]);
            break;
    }
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void Touch_Initialize()
{
    gpio_config_t io_conf_in_touch;
	//interrupt of rising edge
    io_conf_in_touch.intr_type = GPIO_INTR_ANYEDGE;
    //bit mask of the pins
    io_conf_in_touch.pin_bit_mask = GPIO_INPUT_TOUCH_PIN_SEL;
    //set as input mode
    io_conf_in_touch.mode = GPIO_MODE_INPUT;
    //enable pull-up mode
    io_conf_in_touch.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&io_conf_in_touch);

	//create a queue to handle gpio event from isr
    gpio_evt_queue = xQueueCreate(20, sizeof(uint32_t));
    //start gpio task
    xTaskCreate(task_process_touch, "process_bt", 1024*4, NULL, 5, NULL);

	//install gpio isr service
    gpio_install_isr_service(ESP_INTR_FLAG_DEFAULT);
    //hook isr handler for specific gpio pin
    gpio_isr_handler_add(TOUCH_1, Touch_isr_handler, (void*) TOUCH_1);

    Touch_modeStart();
}

/*******************************************************************************
 * Touch Functions
 ******************************************************************************/
void Touch_setRelay(uint8_t relay, uint8_t state)
{
    char buf[50] = "";
    switch (relay)
    {
        case RELAY_CTL:
            g_switchState[STT_RELAY_1] = (bool)state;
            FlashHandler_saveStateSwitchInStore();            
            Out_setRelay(RELAY_CTL, g_switchState[STT_RELAY_1]);
            sprintf(buf, "[W_SWITCH,1:%d]", g_switchState[STT_RELAY_1]);
            log_info("%s", buf);
            MQTT_PublishSwitchState(1, g_switchState[STT_RELAY_1]);
            break;
    }
}

void Touch_toggleRelay(uint8_t touch)
{
    switch (touch)
    {
        case TOUCH_1:
            g_switchState[STT_RELAY_1] = !g_switchState[STT_RELAY_1];
            Touch_setRelay(RELAY_CTL, g_switchState[STT_RELAY_1]);
            break;
    }
}

static void Touch_pressed_cb(gpio_num_t touch, uint8_t id)
{
    buttonControl[id].state = BT_STATE_PRESS;
    buttonControl[id].time_press = xTaskGetTickCount();
}

static void Touch_release_cb(gpio_num_t touch, uint8_t id)
{
    if ((buttonControl[id].state == BT_STATE_PRESS) && !g_lockTouch)
    {
        Touch_toggleRelay((uint8_t)touch);
    }
    buttonControl[id].state = BT_STATE_RELEASE;
}

static void Touch_hold_cb(uint32_t time_hold)
{
    if (time_hold == HOLD_TIME)
    {
		log_info("[HARD_RESET,1]");
        GatewayConfig_hardResetInit();
    }
}

void Touch_process()
{
    for (uint8_t id = 0; id < MAX_STT_RELAY; id++)
    {
        if (buttonControl[id].state != BT_STATE_RELEASE)
        {
            if ((xTaskGetTickCount() - buttonControl[id].time_press) > HOLD_TIME)
            {
                if (buttonControl[id].state == BT_STATE_PRESS)
                {
                    buttonControl[id].state = BT_STATE_HOLD;
                    Touch_hold_cb(HOLD_TIME);
                }
            }
        }
    }
}

void Touch_sendSwitchState(uint8_t id, uint8_t state, bool ack)
{

}

void Touch_sendLockTouch(uint8_t state)
{

}

void Touch_sendStateMode(uint8_t state)
{

}

void Touch_resetAllStateSwitch()
{

}

/***********************************************/
