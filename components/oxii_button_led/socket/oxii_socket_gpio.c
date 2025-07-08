#include "oxii_socket_gpio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"

static const char *TAG = "OXII_SOCKET_GPIO";

#define LONG_PRESS_TIME_MS      5000  // 5 giây

// LED Blink intervals
#define BLINK_FAST_MS           250   // Blink nhanh
#define BLINK_NORMAL_MS         500   // Blink bình thường  
#define BLINK_SLOW_MS           1000  // Blink chậm
#define BLINK_VERY_SLOW_MS      2000  // Blink rất chậm

#define GPIO_OUTPUT_PIN_SEL  	((1ULL << OXII_SOCKET_1_LED_BLUE) | \
                                 (1ULL << OXII_SOCKET_1_LED_RED)  | \
                                 (1ULL << OXII_SOCKET_2_LED_BLUE) | \
                                 (1ULL << OXII_SOCKET_2_LED_RED)  | \
                                 (1ULL << OXII_SOCKET_1_RELAY)    | \
                                 (1ULL << OXII_SOCKET_2_RELAY))

#define GPIO_INPUT_PIN_SEL  	((1ULL << OXII_SOCKET_1_BUTTON) | \
                                 (1ULL << BUTTON_CTRL_SOCKET))


static SemaphoreHandle_t x_mutex;
static oxii_button_command_t btn_command;
static bool is_lock_touch = false;

// LED Blink management
static bool is_blink = false;
static bool blink_led_state = false;
static uint32_t last_blink_time = 0, blink_interval = BLINK_SLOW_MS;

static void oxii_socket_gpio_ctrl_led(uint8_t button_id, bool is_on);
typedef struct {
    bool is_pressed;
    uint32_t pressed_start;    // Thời điểm bắt đầu nhấn
    gpio_num_t pin;
    gpio_num_t relay_pin;
    bool relay_state;
} button_t;

static button_t buttons[2] = {
    {false, 0, OXII_SOCKET_1_BUTTON, OXII_SOCKET_1_RELAY, false},  // Button 1 - chỉ long press
    {false, 0, BUTTON_CTRL_SOCKET, OXII_SOCKET_2_RELAY, false}     // Button 2 - điều khiển socket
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

static void init_touch_button(void)
{
    gpio_config_t io_conf_in;

    io_conf_in.pin_bit_mask = GPIO_INPUT_PIN_SEL;
    io_conf_in.mode = GPIO_MODE_INPUT;
    io_conf_in.pull_up_en = GPIO_PULLUP_ENABLE;
    io_conf_in.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&io_conf_in);
}

oxii_button_command_t oxii_socket_gpio_get_command(void)
{
    oxii_button_command_t ret = {0};

    // Timeout 10ms để không block main loop
    if (xSemaphoreTake(x_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        ret = btn_command;
        btn_command.action = OXII_BUTTON_ACTION_NONE;
        xSemaphoreGive(x_mutex);
        return ret;
    }

    return ret;
}


void oxii_socket_gpio_set_socket_state(bool socket_state)
{
    gpio_set_level(buttons[1].relay_pin, socket_state);
    buttons[1].relay_state = socket_state;
    
    if (socket_state) {
        // RELAY BẬT -> LED BLUE sáng, LED RED tắt (active LOW)
        gpio_set_level(OXII_SOCKET_2_LED_BLUE, 0);  // 0 = sáng
        gpio_set_level(OXII_SOCKET_2_LED_RED, 1);   // 1 = tắt
        
    } else {
        // RELAY TẮT -> LED RED sáng, LED BLUE tắt
        gpio_set_level(OXII_SOCKET_2_LED_RED, 0);   // 0 = sáng
        gpio_set_level(OXII_SOCKET_2_LED_BLUE, 1);  // 1 = tắt
    }
}

void oxii_socket_gpio_lock_touch(bool is_lock)
{
    is_lock_touch = is_lock;
    ESP_LOGI(TAG, "Touch %s", is_lock ? "ĐÃ KHÓA" : "ĐÃ MỞ KHÓA");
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
        
        // Chỉ button 2 (index 1) điều khiển relay qua short press
        if (press_duration < LONG_PRESS_TIME_MS && button_index == 1) {
            xSemaphoreTake(x_mutex, portMAX_DELAY);
            buttons[button_index].relay_state = !buttons[button_index].relay_state;
            gpio_set_level(buttons[button_index].relay_pin, buttons[button_index].relay_state);
            oxii_socket_gpio_ctrl_led(button_index + 1, buttons[button_index].relay_state);
            
            ESP_LOGI(TAG, "CTRL_SOCKET SHORT PRESS %ld: Relay %s (GPIO=%d)", press_duration,
            buttons[button_index].relay_state ? "BẬT" : "TẮT", 
            gpio_get_level(buttons[button_index].relay_pin));
            
            btn_command.action = OXII_BUTTON_ACTION_SWITCH;
            btn_command.button_id = button_index;
            btn_command.button_state = buttons[button_index].relay_state;
            xSemaphoreGive(x_mutex);
        }
        buttons[button_index].is_pressed = false;
    }
}

static void check_long_press(uint8_t button_index)
{
    if (buttons[button_index].is_pressed && gpio_get_level(buttons[button_index].pin) == 0) { // AM01B: nhấn giữ = 0
        uint32_t press_duration = pdTICKS_TO_MS(xTaskGetTickCount()) - buttons[button_index].pressed_start;
        if (press_duration >= LONG_PRESS_TIME_MS) {
            ESP_LOGW(TAG, "LONG PRESS DETECTED: Button %d - HARD RESET!", button_index + 1);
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
    // Trạng thái trước đó (1 = không nhấn, 0 = nhấn)
    static uint8_t prev_button_state[2] = {1, 1};
    oxii_socket_gpio_set_socket_state(false);

    while (1) 
    {
        if (!is_lock_touch) {
            // Polling button 1
            uint8_t current_button1_state = gpio_get_level(OXII_SOCKET_1_BUTTON);
            if (current_button1_state != prev_button_state[0]) {
                if (current_button1_state == 0) { // Nút được nhấn (falling edge) - AM01B
                    handle_button_press(0);
                } else { // Nút được nhả (rising edge) - AM01B
                    handle_button_release(0);
                }
                prev_button_state[0] = current_button1_state;
            }

            // Polling BUTTON_CTRL_SOCKET (button 2)
            uint8_t current_button2_state = gpio_get_level(BUTTON_CTRL_SOCKET);
            if (current_button2_state != prev_button_state[1]) {
                if (current_button2_state == 0) { // Nút được nhấn (falling edge) - AM01B
                    handle_button_press(1);
                } else { // Nút được nhả (rising edge) - AM01B
                    handle_button_release(1);
                }
                prev_button_state[1] = current_button2_state;
            }
        }

        // Kiểm tra long press chỉ cho button 1 (index 0)
        check_long_press(0);

        // Xử lý LED blink chỉ cho button 1 (socket 1)
        if (is_blink) {
            uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
            if (current_time - last_blink_time >= blink_interval) {
                // Toggle LED state
                blink_led_state = !blink_led_state;
                
                // Blink chỉ LED của button 1 (index 0)
                if (blink_led_state) {
                    if (buttons[0].relay_state) {
                        gpio_set_level(OXII_SOCKET_1_LED_BLUE, 0);  // 0 = sáng
                        gpio_set_level(OXII_SOCKET_1_LED_RED, 1);   // 1 = tắt
                    } else {
                        gpio_set_level(OXII_SOCKET_1_LED_RED, 0);   // 0 = sáng
                        gpio_set_level(OXII_SOCKET_1_LED_BLUE, 1);  // 1 = tắt
                    }
                } else {
                    gpio_set_level(OXII_SOCKET_1_LED_RED, 1);   // 1 = tắt
                    gpio_set_level(OXII_SOCKET_1_LED_BLUE, 1);  // 1 = tắt
                }
                
                last_blink_time = current_time;
            }
        }

        // Delay để tránh polling quá nhanh
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void oxii_socket_gpio_ctrl_led(uint8_t button_id, bool is_on)
{    
    if (is_on) {
        gpio_set_level(OXII_SOCKET_2_LED_BLUE, 0);  // 0 = sáng
        gpio_set_level(OXII_SOCKET_2_LED_RED, 1);   // 1 = tắt
    } else {
        gpio_set_level(OXII_SOCKET_2_LED_RED, 0);   // 0 = sáng
        gpio_set_level(OXII_SOCKET_2_LED_BLUE, 1);  // 1 = tắt
    }
}

void oxii_socket_gpio_start_blink(oxii_led_indicator_t indicator)
{
    switch (indicator) {
        case OXII_LED_INDICATOR_OFF:
            gpio_set_level(OXII_SOCKET_1_LED_RED, 1);
            gpio_set_level(OXII_SOCKET_1_LED_BLUE, 1); 
            is_blink = false;
            break;
        case OXII_LED_INDICATOR_ONBOARD_NONE:
            blink_interval = BLINK_VERY_SLOW_MS;
            is_blink = true;
            break;
        case OXII_LED_INDICATOR_HARD_RST_PREPARE:
            blink_interval = BLINK_NORMAL_MS;
            is_blink = true;
            break;
        case OXII_LED_INDICATOR_ONBOARDING:
            blink_interval = BLINK_FAST_MS;
            is_blink = true;
            break;
        
        case OXII_LED_INDICATOR_MESH_NODE:
            is_blink = false;
            gpio_set_level(OXII_SOCKET_1_LED_RED, 1);
            gpio_set_level(OXII_SOCKET_1_LED_BLUE, 0); 
            break;

        default:
            is_blink = false;
            break;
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
        15,                             // Task priority 
        NULL,                          // Task handle
        1                              // Run on core 1
    );

}

