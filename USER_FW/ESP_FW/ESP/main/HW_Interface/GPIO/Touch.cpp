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

// Biến local cho Touch.cpp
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
            log_info("Touch GPIO %d interrupt, level: %d", touch_num, level);
            
            if (level == 1) 
            {
                // Button pressed (HIGH level)
                if (touch_num == TOUCH_1) 
                {
                    log_info("Touch button pressed");
                    Touch_pressed_cb(touch_num, STT_RELAY_1);
                }
                // Có thể mở rộng thêm:
                // else if (touch_num == TOUCH_2) Touch_pressed_cb(touch_num, STT_RELAY_2);
                // else if (touch_num == TOUCH_3) Touch_pressed_cb(touch_num, STT_RELAY_3);
                // else if (touch_num == TOUCH_4) Touch_pressed_cb(touch_num, STT_RELAY_4);
            }
            else 
            {
                // Button released (LOW level)
                if (touch_num == TOUCH_1) 
                {
                    log_info("Touch button released");
                    Touch_release_cb(touch_num, STT_RELAY_1);
                }
                // Có thể mở rộng thêm:
                // else if (touch_num == TOUCH_2) Touch_release_cb(touch_num, STT_RELAY_2);
                // else if (touch_num == TOUCH_3) Touch_release_cb(touch_num, STT_RELAY_3);
                // else if (touch_num == TOUCH_4) Touch_release_cb(touch_num, STT_RELAY_4);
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
            // g_switchState là uint8_t, cần convert sang bool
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
            // Gửi xung để set relay (sẽ toggle nếu state khác với state hiện tại)
            // Sử dụng GPIO pin RELAY_CTL từ OutputControl.h
            Out_setRelay(RELAY_CTL, state);
            
            // Đợi flip-flop ổn định rồi đọc lại state thực tế
            vTaskDelay(30/portTICK_PERIOD_MS);
            uint8_t actual_state = gpio_get_level(RELAY_STATUS);
            
            // Cập nhật g_switchState theo state thực tế từ hardware
            g_switchState[STT_RELAY_1] = actual_state;
            
            FlashHandler_saveStateSwitchInStore();            
            sprintf(buf, "[W_SWITCH,1:%d]", g_switchState[STT_RELAY_1]);
            log_info("%s (actual HW state: %d)", buf, actual_state);
            MQTT_PublishSwitchState(1, g_switchState[STT_RELAY_1]);
            break;
        
        // Có thể mở rộng thêm các relay khác:
        // case RELAY_CTL_2:
        //     g_switchState[STT_RELAY_2] = (bool)state;
        //     FlashHandler_saveStateSwitchInStore();
        //     Out_setRelay(RELAY_CTL_2, g_switchState[STT_RELAY_2]);
        //     MQTT_PublishSwitchState(2, g_switchState[STT_RELAY_2]);
        //     break;
    }
}

void Touch_toggleRelay(uint8_t touch)
{
    switch (touch)
    {
        case TOUCH_1:
        {
            // Đọc trạng thái hiện tại từ hardware trước khi toggle
            uint8_t current_hw_state = gpio_get_level(RELAY_STATUS);
            
            // Toggle: state mới sẽ là ngược lại state hiện tại
            uint8_t new_state = (current_hw_state == 0) ? 1 : 0;
            
            log_info("Toggle relay: current HW state: %d, new state: %d", current_hw_state, new_state);
            
            // Gửi xung để toggle relay
            Touch_setRelay(RELAY_CTL, new_state);
            
            // Đọc lại state sau khi toggle để đồng bộ với hardware
            vTaskDelay(30/portTICK_PERIOD_MS);  // Đợi flip-flop ổn định
            uint8_t actual_state = gpio_get_level(RELAY_STATUS);
            
            // Cập nhật g_switchState theo state thực tế từ hardware
            g_switchState[STT_RELAY_1] = actual_state;
            
            log_info("Relay toggled: HW state changed from %d to %d, g_switchState updated to %d", 
                     current_hw_state, actual_state, g_switchState[STT_RELAY_1]);
            break;
        }
        
        // Có thể mở rộng thêm:
        // case TOUCH_2:
        //     ...
        //     break;
    }
}

static void Touch_pressed_cb(gpio_num_t touch, uint8_t id)
{
    buttonControl[id].state = BT_STATE_PRESS;
    buttonControl[id].time_press = xTaskGetTickCount();
    log_info("Button %d pressed, time: %u", id, (unsigned int)buttonControl[id].time_press);
}

static void Touch_release_cb(gpio_num_t touch, uint8_t id)
{
    // Sử dụng g_lockState từ UartTouch.cpp hoặc g_lockTouch local
    uint8_t lockState = (g_lockTouch || (g_lockState != 0)) ? 1 : 0;
    if ((buttonControl[id].state == BT_STATE_PRESS) && (lockState == 0))
    {
        log_info("Button %d released, toggling relay", id);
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

