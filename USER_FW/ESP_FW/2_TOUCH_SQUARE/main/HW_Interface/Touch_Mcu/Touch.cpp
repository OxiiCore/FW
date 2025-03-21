/**
 ******************************************************************************
 * @file    Touch.cpp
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
#include "SMT_Protocol.h"
#include "FlashHandler.h"
#include "OutputControl.h"
#include "BLE_Mesh_handler.h"
#include "BLE_Mesh_flash.h"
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

#define GPIO_INPUT_PIN_SEL  	((1ULL<<TOUCH_1) | (1ULL<<TOUCH_2))
#define ESP_INTR_FLAG_DEFAULT   0

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool g_isMqttConnected;
extern bool bleMesh_inited;
extern char g_product_Id[PRODUCT_ID_LEN];
extern ble_mesh_info_provision info_provision;
extern ble_mesh_info_active info_active;
extern ble_mesh_info_group info_group[MAX_GROUP_ONE_NODE];
extern ble_mesh_connect_multi info_conn_multi[MAX_STATE_CONNECT_MULTI];

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool g_socketState[MAX_STT_RELAY] = {true, true};
bool g_lockTouch = false;
uint8_t g_stateMode = 0;
static QueueHandle_t gpio_evt_queue = NULL;
button_control_t buttonControl[MAX_STT_RELAY] = {{BT_STATE_RELEASE, 0},
                                                 {BT_STATE_RELEASE, 0}};

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void Touch_pressed_cb(gpio_num_t touch, uint8_t id);
static void Touch_release_cb(gpio_num_t touch, uint8_t id);
static void Touch_hold_cb(uint32_t time_hold);
static void IRAM_ATTR Touch_isr_handler(void* arg);
static void task_process_touch(void* arg);

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void Touch_Initialize()
{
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
    xTaskCreate(task_process_touch, "process_bt", 1024*4, NULL, 10, NULL);

	//install gpio isr service
    gpio_install_isr_service(ESP_INTR_FLAG_DEFAULT);
    //hook isr handler for specific gpio pin
    gpio_isr_handler_add(TOUCH_1, Touch_isr_handler, (void*) TOUCH_1);
    //hook isr handler for specific gpio pin
    gpio_isr_handler_add(TOUCH_2, Touch_isr_handler, (void*) TOUCH_2);

    Touch_setRelay(RELAY_1, g_socketState[STT_RELAY_1]);
    Touch_setRelay(RELAY_2, g_socketState[STT_RELAY_2]);
}

void Touch_sendSocketState(uint8_t id, uint8_t state, bool ack)
{

}

void Touch_sendLockTouch(uint8_t state)
{

}

void Touch_sendStateMode(uint8_t state)
{

}

void Touch_sendAllSocketState(uint8_t state)
{

}

bool Touch_setStateSum(uint8_t value)
{
    Oxii_Print_Binary(value);
    uint8_t s_id = (value>>4) & 0x0F;
    uint8_t s_state = value & 0x0F;
    
    if (s_id == 0) 
    {
        log_error("ID Invalid");
        return false;
    }
    else 
    {
        for (uint8_t i = 0; i < 4; i++)
        {
            if (((s_id>>i) & 0x01) == 1) {
                uint8_t s_temp = (s_state>>i) & 0x01;
                Touch_sendSocketState(i+1, s_temp, false);
                vTaskDelay(10/portTICK_RATE_MS);
            }
        }
        return true;
    }
}

void Touch_resetAllStateSocket()
{
    Touch_sendStateMode(2);
    vTaskDelay(20/portTICK_RATE_MS);
    Touch_sendLockTouch(0);
}

void Touch_updateButtonTouch(uint8_t id, uint8_t state)
{
    if (g_isMqttConnected == true)
    {
        MQTT_PublishSocketState(id, state);
    }
}

void Touch_updateButtonSum(uint8_t value)
{
    if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() && (s_proxy_conect_direct || s_mobile_join_mesh))
    {
        BLE_Mesh_nodeSendCmdToMobile(TID_CP_BT_SUM, value, 1);
    }
    else if (g_isMqttConnected == true)
    {
       MQTT_PublishSocketState(TID_CP_BT_SUM, value);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        BLE_Mesh_sendOnOffUpdate(TID_UP_BT_SUM, value, info_provision.adr_gateway);
    }
}

void Touch_updateStateSocket(uint8_t id, uint8_t state)
{
    if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() && (s_proxy_conect_direct || s_mobile_join_mesh))
    {
        BLE_Mesh_nodeSendCmdToMobile(id, state, 1);
    }
    else if (g_isMqttConnected == true)
    {
        MQTT_PublishSocketState(id, state);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        BLE_Mesh_sendOnOffUpdate(id+4, state, info_provision.adr_gateway);
    }
}

void Touch_updateStateLockTouch(char* state)
{
    uint8_t state_number = atoi(state);
    if (g_isMqttConnected == true)
    {
        MQTT_PublishDataCommon(state, PROPERTY_CODE_LOCK_TOUCH);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        BLE_Mesh_nodeSendCmdToGateway(TID_UP_LOCK_TOUCH, state_number, 0);
    }
}

void Touch_updateStateMode(char* state)
{
    uint8_t state_number = atoi(state);
    if (g_isMqttConnected == true)
    {
        MQTT_PublishDataCommon(state, PROPERTY_CODE_STATE_MODE);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        BLE_Mesh_nodeSendCmdToGateway(TID_UP_STATE_MODE, state_number, 0);
    }
}

/*******************************************************************************
 * Touch Functions
 ******************************************************************************/
void Touch_setRelay(uint8_t relay, uint8_t state)
{
    char buf[50] = "";
    switch (relay)
    {
        case RELAY_1:
            g_socketState[STT_RELAY_1] = (bool)state;
            Out_setRelay(RELAY_1, g_socketState[STT_RELAY_1]);
            Out_setLedRelay(RELAY_1, g_socketState[STT_RELAY_1]);
            sprintf(buf, "[W_SOCKET,1:%d]", g_socketState[STT_RELAY_1]);
            log_info("%s", buf);
            MQTT_PublishSocketState(SOCKET_1, g_socketState[STT_RELAY_1]);
            break;
        case RELAY_2:
            g_socketState[STT_RELAY_2] = (bool)state;
            Out_setRelay(RELAY_2, g_socketState[STT_RELAY_2]);
            Out_setLedRelay(RELAY_2, g_socketState[STT_RELAY_2]);
            sprintf(buf, "[W_SOCKET,2:%d]", g_socketState[STT_RELAY_2]);
            log_info("%s", buf);
            MQTT_PublishSocketState(SOCKET_2, g_socketState[STT_RELAY_2]);
            break;
    }
}

void Touch_toggleRelay(uint8_t touch)
{
    switch (touch)
    {
        case TOUCH_1:
            g_socketState[STT_RELAY_1] = !g_socketState[STT_RELAY_1];
            Touch_setRelay(RELAY_1, g_socketState[STT_RELAY_1]);
            break;
        case TOUCH_2:
            g_socketState[STT_RELAY_2] = !g_socketState[STT_RELAY_2];
            Touch_setRelay(RELAY_2, g_socketState[STT_RELAY_2]);
            break;
    }
}

void Touch_setSocket(uint8_t socket, uint8_t state)
{
    switch (socket)
    {
        case SOCKET_1:
            Touch_setRelay(RELAY_1, state);
            break;
        case SOCKET_2:
            Touch_setRelay(RELAY_2, state);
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
    if (buttonControl[id].state == BT_STATE_PRESS)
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
			if (gpio_get_level(touch_num) == 0) 
            {
                if (touch_num == TOUCH_1) Touch_pressed_cb(touch_num, STT_RELAY_1);
                else if (touch_num == TOUCH_2) Touch_pressed_cb(touch_num, STT_RELAY_2);
            }
			else 
            {
                if (touch_num == TOUCH_1) Touch_release_cb(touch_num, STT_RELAY_1);
                else if (touch_num == TOUCH_2) Touch_release_cb(touch_num, STT_RELAY_2);
            }
        }
    }
}

/***********************************************/
