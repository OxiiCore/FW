#include "oxii_socket_gpio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#define LONG_PRESS_TIME_MS      5000  // 5 giây

#define GPIO_OUTPUT_PIN_SEL  	((1ULL << OXII_SOCKET_1_LED_BLUE) | \
                                 (1ULL << OXII_SOCKET_1_LED_RED)  | \
                                 (1ULL << OXII_SOCKET_2_LED_BLUE) | \
                                 (1ULL << OXII_SOCKET_2_LED_RED)  | \
                                 (1ULL << OXII_SOCKET_1_RELAY)    | \
                                 (1ULL << OXII_SOCKET_2_RELAY))

#define GPIO_INPUT_PIN_SEL  	((1ULL << OXII_SOCKET_1_BUTTON) | \
                                 (1ULL << OXII_SOCKET_2_BUTTON))

#define OXII_SOCKET_1_ON_RED       do { gpio_set_level(OXII_SOCKET_1_LED_RED, 1); gpio_set_level(OXII_SOCKET_1_LED_BLUE, 0); } while (0);
#define OXII_SOCKET_1_ON_BLUE      do { gpio_set_level(OXII_SOCKET_1_LED_BLUE, 1); gpio_set_level(OXII_SOCKET_1_LED_RED, 0); } while (0);
#define OXII_SOCKET_2_ON_RED       do { gpio_set_level(OXII_SOCKET_2_LED_RED, 1); gpio_set_level(OXII_SOCKET_2_LED_BLUE, 0); } while (0);
#define OXII_SOCKET_2_ON_BLUE      do { gpio_set_level(OXII_SOCKET_2_LED_BLUE, 1); gpio_set_level(OXII_SOCKET_2_LED_RED, 0); } while (0);

static SemaphoreHandle_t x_mutex;
static QueueHandle_t gpio_evt_queue = NULL;
static oxii_button_command_t btn_command;
static bool is_lock_touch = false;

static void oxii_socket_gpio_ctrl_led(uint8_t button_id, bool is_on);
typedef struct {
    bool is_pressed;
    uint32_t pressed_start;    // Thời điểm bắt đầu nhấn
    gpio_num_t pin;
    gpio_num_t relay_pin;
    bool relay_state;
} button_t;

static button_t buttons[2] = {
    {false, 0, OXII_SOCKET_1_BUTTON, OXII_SOCKET_1_RELAY, false},  // Button 1
    {false, 0, OXII_SOCKET_2_BUTTON, OXII_SOCKET_2_RELAY, false}   // Button 2
};

static void init_led_relay(void)
{
    gpio_config_t io_conf;

	io_conf.intr_type = GPIO_INTR_DISABLE;
	io_conf.mode = GPIO_MODE_OUTPUT;
	io_conf.pin_bit_mask = GPIO_OUTPUT_PIN_SEL;
	io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;   
	io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
	gpio_config(&io_conf);
}

static void IRAM_ATTR touch_isr_handler(void* arg)
{
    uint32_t gpio_num = (uint32_t) arg;
    xQueueSendFromISR(gpio_evt_queue, &gpio_num, NULL);
}

static void init_touch_button(void)
{
    gpio_config_t io_conf_in;

    io_conf_in.pin_bit_mask = GPIO_INPUT_PIN_SEL;
    io_conf_in.mode = GPIO_MODE_INPUT;
    io_conf_in.pull_up_en = GPIO_PULLUP_ENABLE;
    io_conf_in.intr_type = GPIO_INTR_ANYEDGE;
    gpio_config(&io_conf_in);

    gpio_evt_queue = xQueueCreate(10, sizeof(uint32_t));
    gpio_install_isr_service(ESP_INTR_FLAG_LEVEL1);
    gpio_isr_handler_add(OXII_SOCKET_1_BUTTON, touch_isr_handler, (void*) OXII_SOCKET_1_BUTTON);
    gpio_isr_handler_add(OXII_SOCKET_2_BUTTON, touch_isr_handler, (void*) OXII_SOCKET_2_BUTTON);

}

oxii_button_command_t oxii_socket_gpio_get_command(void)
{
    xSemaphoreTake(x_mutex, portMAX_DELAY);
    oxii_button_command_t ret = btn_command;
    btn_command.action = OXII_BUTTON_ACTION_NONE;
    xSemaphoreGive(x_mutex);

    return ret;
}
void oxii_socket_gpio_set_socket_state(uint8_t socket_id, bool socket_state)
{
    if (socket_id == 1) {
        if (!socket_state) {
            gpio_set_level(OXII_SOCKET_1_RELAY, 0);
            OXII_SOCKET_1_ON_RED;
        } else {
            gpio_set_level(OXII_SOCKET_1_RELAY, 1);
            OXII_SOCKET_1_ON_BLUE;
        }
    } else if (socket_id == 2) {
        if (!socket_state) {
            gpio_set_level(OXII_SOCKET_2_RELAY, 0);
            OXII_SOCKET_2_ON_RED;
        } else {
            gpio_set_level(OXII_SOCKET_2_RELAY, 1);
            OXII_SOCKET_2_ON_BLUE;
        }
    }
}

void oxii_socket_gpio_lock_touch(bool is_lock)
{
    is_lock_touch = is_lock;
}


static void handle_button_press(uint8_t button_index)
{
    buttons[button_index].is_pressed = true;
    buttons[button_index].pressed_start = pdTICKS_TO_MS(xTaskGetTickCount());
}

static void handle_button_release(uint8_t button_index)
{
    if (buttons[button_index].is_pressed) {
        uint32_t press_duration = pdTICKS_TO_MS(xTaskGetTickCount()) - buttons[button_index].pressed_start;
        if (press_duration < LONG_PRESS_TIME_MS) {
            xSemaphoreTake(x_mutex, portMAX_DELAY);
            buttons[button_index].relay_state = !buttons[button_index].relay_state;
            gpio_set_level(buttons[button_index].relay_pin, buttons[button_index].relay_state);
            oxii_socket_gpio_ctrl_led(button_index + 1, buttons[button_index].relay_state);
            
            btn_command.action = OXII_BUTTON_ACTION_SWITCH;
            btn_command.button_id = button_index + 1;
            btn_command.button_state = buttons[button_index].relay_state;
            xSemaphoreGive(x_mutex);
        }
        buttons[button_index].is_pressed = false;
    }
}

static void check_long_press(uint8_t button_index)
{
    if (buttons[button_index].is_pressed && gpio_get_level(buttons[button_index].pin) == 1) {
        uint32_t press_duration = pdTICKS_TO_MS(xTaskGetTickCount()) - buttons[button_index].pressed_start;
        if (press_duration >= LONG_PRESS_TIME_MS) {
            xSemaphoreTake(x_mutex, portMAX_DELAY);
            btn_command.action = OXII_BUTTON_ACTION_HARD_RESET;
            xSemaphoreGive(x_mutex);
            buttons[button_index].is_pressed = false;
        }
    }
}

static void oxii_socket_gpio_event_task(void *arg)
{
    x_mutex = xSemaphoreCreateMutex();
    gpio_num_t touch_num;
    
    while (1) 
    {
        if (xQueueReceive(gpio_evt_queue, &touch_num, portMAX_DELAY)) {
            if (is_lock_touch) {
                continue;
            }
            if (gpio_get_level(touch_num) == 0) { // Nút được nhả
                if (touch_num == OXII_SOCKET_1_BUTTON) {
                    handle_button_release(0);
                } else if (touch_num == OXII_SOCKET_2_BUTTON) {
                    handle_button_release(1);
                }
            } else { // Nút được nhấn
                if (touch_num == OXII_SOCKET_1_BUTTON) {
                    handle_button_press(0);
                } else if (touch_num == OXII_SOCKET_2_BUTTON) {
                    handle_button_press(1);
                }
            }
        }

        // Kiểm tra long press cho cả 2 nút
        for (int i = 0; i < 2; i++) {
            check_long_press(i);
        }
    }
}

static void oxii_socket_gpio_ctrl_led(uint8_t button_id, bool is_on)
{
    if (button_id == 1) {
        if (is_on) {
            OXII_SOCKET_1_ON_RED;
        } else {
            OXII_SOCKET_1_ON_BLUE;
        }
    } else if (button_id == 2) {
        if (is_on) {
            OXII_SOCKET_2_ON_RED;
        } else {
            OXII_SOCKET_2_ON_BLUE;
        }
    }
}

void oxii_socket_gpio_init(void)
{
    init_led_relay();
    init_touch_button();

    xTaskCreatePinnedToCore(
        oxii_socket_gpio_event_task,    // Task function
        "oxii_socket_gpio_event_task",  // Task name
        1024*3,                          // Stack size
        NULL,                          // Task parameters
        6,                             // Task priority 
        NULL,                          // Task handle
        1                              // Run on core 1
    );

}

