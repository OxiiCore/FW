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
#include "MqttHandler.h"
#include "gateway_config.h"
#include "FlashHandler.h"
#include "OutputControl.h"
#include "UartTouch.h"  // Để sử dụng NUM_SWITCH_TOUCH và các biến global
#include <stdio.h>  // Cho sprintf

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
// Sử dụng biến global từ UartTouch.cpp để tránh xung đột
extern uint8_t g_switchState[NUM_SWITCH_TOUCH];
extern uint8_t g_stateMode;
extern uint8_t g_lockState;

bool g_lockTouch = false;  // Có thể dùng chung với g_lockState nếu cần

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
            // Đọc trạng thái hiện tại của GPIO
            int level = gpio_get_level(touch_num);
            if (level == 1) 
            {
                if (touch_num == TOUCH_1) 
                {
                    Touch_pressed_cb(touch_num, STT_RELAY_1);
                }
            }
            else 
            {
                if (touch_num == TOUCH_1) 
                {
                    Touch_release_cb(touch_num, STT_RELAY_1);
                }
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
            Touch_setRelay(RELAY_CTL, (g_switchState[STT_RELAY_1] ? RELAY_ON : RELAY_OFF));
            break;
    }
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void Touch_Initialize()
{
    // Load switch state from flash (nếu chưa được load)
    FlashHandler_getStateSwitchInStore();
    
    gpio_config_t io_conf_in_touch;
    //interrupt of any edge (rising or falling)
    io_conf_in_touch.intr_type = GPIO_INTR_ANYEDGE;
    //bit mask of the pins
    io_conf_in_touch.pin_bit_mask = GPIO_INPUT_TOUCH_PIN_SEL;
    //set as input mode
    io_conf_in_touch.mode = GPIO_MODE_INPUT;
    //enable pull-up mode (touch button có thể cần pull-up hoặc pull-down tùy hardware)
    io_conf_in_touch.pull_up_en = GPIO_PULLUP_ENABLE;
    io_conf_in_touch.pull_down_en = GPIO_PULLDOWN_DISABLE;
    gpio_config(&io_conf_in_touch);

    //create a queue to handle gpio event from isr
    gpio_evt_queue = xQueueCreate(20, sizeof(uint32_t));
    
    //start gpio task
    xTaskCreate(task_process_touch, "process_bt", 1024*4, NULL, 5, NULL);

    //install gpio isr service (chỉ install một lần)
    static bool gpio_isr_installed = false;
    if (!gpio_isr_installed)
    {
        gpio_install_isr_service(ESP_INTR_FLAG_DEFAULT);
        gpio_isr_installed = true;
    }
    
    //hook isr handler for specific gpio pin
    gpio_isr_handler_add(TOUCH_1, Touch_isr_handler, (void*) TOUCH_1);
    
    log_info("Touch button initialized on GPIO %d", TOUCH_1);
    
    // Khởi động relay theo mode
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
            // Đảo giá trị publish: state 0 → publish 1, state 1 → publish 0
            MQTT_PublishSwitchState(1, (g_switchState[STT_RELAY_1] == 0) ? 1 : 0);
            
            // Cập nhật LED_SWITCH theo trạng thái relay
            // Out_updateLedSwitchByRelayState(g_switchState[STT_RELAY_1]);
            break;
    }
}

void Touch_toggleRelay(uint8_t touch)
{
    switch (touch)
    {
        case TOUCH_1:
        {
            uint8_t current_state = g_switchState[STT_RELAY_1];
            uint8_t new_state = (current_state == 0) ? 1 : 0;
            Out_setRelay(RELAY_CTL, new_state);
            
            // Cập nhật state trong code sau khi toggle
            g_switchState[STT_RELAY_1] = new_state;

            // Lưu state vào flash
            FlashHandler_saveStateSwitchInStore();
            // Log và publish state mới
            char buf[50] = "";
            sprintf(buf, "[W_SWITCH,1:%d]", g_switchState[STT_RELAY_1]);
            MQTT_PublishSwitchState(1, (g_switchState[STT_RELAY_1] == 0) ? 1 : 0);
            break;
        }
    }
}

static void Touch_pressed_cb(gpio_num_t touch, uint8_t id)
{
    buttonControl[id].state = BT_STATE_PRESS;
    buttonControl[id].time_press = xTaskGetTickCount();
}

static void Touch_release_cb(gpio_num_t touch, uint8_t id)
{
    // Sử dụng g_lockState từ UartTouch.cpp hoặc g_lockTouch local
    uint8_t lockState = (g_lockTouch || (g_lockState != 0)) ? 1 : 0;
    if ((buttonControl[id].state == BT_STATE_PRESS) && (lockState == 0))
    {
        Touch_toggleRelay((uint8_t)touch);
    }
    else
    {
        if (lockState != 0)
        {
            log_info("Button %d released but touch is locked", id);
        }
        else
        {
            log_info("Button %d released but state is not PRESS (state: %d)", id, buttonControl[id].state);
        }
    }
    buttonControl[id].state = BT_STATE_RELEASE;
}

static void Touch_hold_cb(uint32_t time_hold)
{
    // Đã được kiểm tra ở Touch_process(), nên luôn gọi hard reset
    log_info("[HARD_RESET,1] - Button held for %d ms", time_hold);
    GatewayConfig_hardResetInit();
}

void Touch_process()
{
    for (uint8_t id = 0; id < MAX_STT_RELAY; id++)
    {
        if (buttonControl[id].state != BT_STATE_RELEASE)
        {
            // Kiểm tra thời gian giữ button
            uint32_t hold_time = xTaskGetTickCount() - buttonControl[id].time_press;
            
            // Nếu đã giữ > 5 giây và vẫn ở trạng thái PRESS
            if (hold_time > HOLD_TIME && buttonControl[id].state == BT_STATE_PRESS)
            {
                // Kiểm tra xem button có thực sự vẫn đang được giữ không
                // Chỉ kiểm tra cho TOUCH_1 (có thể mở rộng cho các button khác)
                gpio_num_t touch_pin = (id == STT_RELAY_1) ? TOUCH_1 : GPIO_NUM_MAX;
                
                if (touch_pin != GPIO_NUM_MAX)
                {
                    int current_level = gpio_get_level(touch_pin);
                    
                    // Chỉ trigger hard reset nếu button vẫn đang được giữ (HIGH level)
                    if (current_level == 1)
                    {
                        buttonControl[id].state = BT_STATE_HOLD;
                        log_info("Button %d held for %d ms (>= %d ms), triggering hard reset", id, hold_time, HOLD_TIME);
                        Touch_hold_cb(hold_time);  // Truyền thời gian giữ thực tế
                    }
                    else
                    {
                        // Button đã được release, reset state
                        log_info("Button %d released before hold time completed", id);
                        buttonControl[id].state = BT_STATE_RELEASE;
                    }
                }
            }
        }
    }
}

void Touch_sendSwitchState(uint8_t id, uint8_t state, bool ack)
{
    // Dành cho tích hợp với hệ thống khác nếu cần
    // Hiện tại không sử dụng
}

void Touch_sendLockTouch(uint8_t state)
{
    g_lockTouch = (bool)state;
    // Có thể cập nhật g_lockState nếu cần đồng bộ với UartTouch
    // g_lockState = state;
}

void Touch_sendStateMode(uint8_t state)
{
    if (state <= RECOVER_STATE)
    {
        g_stateMode = state;
        Touch_modeStart();
    }
}

void Touch_resetAllStateSwitch()
{
    // Sử dụng NUM_SWITCH_TOUCH thay vì MAX_STT_RELAY để tương thích
    for (uint8_t i = 0; i < NUM_SWITCH_TOUCH && i < MAX_STT_RELAY; i++)
    {
        g_switchState[i] = 0;
        if (i == 0)  // Chỉ có RELAY_CTL hiện tại
        {
            Touch_setRelay(RELAY_CTL, RELAY_OFF);
        }
    }
    FlashHandler_saveStateSwitchInStore();
}

bool Touch_getSwitchState(uint8_t relay_id)
{
    if (relay_id < NUM_SWITCH_TOUCH && relay_id < MAX_STT_RELAY)
    {
        return (g_switchState[relay_id] != 0);
    }
    return false;
}

uint8_t Touch_getStateMode()
{
    return g_stateMode;
}

/***********************************************/

