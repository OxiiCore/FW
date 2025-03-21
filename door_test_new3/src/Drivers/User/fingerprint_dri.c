#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include "door.h"

struct k_work keypad_work;
struct k_timer keypad_timer;

/* Hàm xử lý trong Workqueue */
void keypad_work_handler(struct k_work *work)
{
 KEYPAD_Task_Manager(); // Xử lý bàn phím ở đây

}

void setup_workqueue()
{
    k_work_init(&keypad_work, keypad_work_handler);
}

void save_pad_value(uint8_t pad) {
    static uint8_t pad_array[5] = {0}; // Mảng 5 phần tử để lưu giá trị
    static uint8_t index = 0;          // Biến chỉ số cho mảng

    // Lưu giá trị vào mảng
    pad_array[index] = pad;
    printk("INDEX %d 1:0x%02X 2:0x%02X 3:0x%02X 4:0x%02X 5:0x%02X \n", index, pad_array[0], pad_array[1], pad_array[2],pad_array[3],pad_array[4]);

    // Cập nhật chỉ số
    index = (index + 1) % 5; // Quay vòng nếu vượt quá mảng
}

struct gpio_dt_spec FINGER = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios,
{0});
void FINGER_Power(){
    gpio_pin_set_dt(&FINGER,1);
    printf("Error: FINGER1\n");

}
void FINGER_Power_off(){
    gpio_pin_set_dt(&FINGER,0);
    printf("Error: FINGER off\n");

}
void FINGER_Init(){
    if (!device_is_ready(FINGER.port)) {
        printf("khi tao loi FINGER2\n");
        return;
    }
    gpio_pin_configure_dt(&FINGER, GPIO_OUTPUT_HIGH);

}

#define SW0_NODE	DT_ALIAS(sw0)
#define SW1_NODE	DT_ALIAS(sw1)
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET_OR(SW0_NODE, gpios,
                                                              {0});
const struct gpio_dt_spec button_1 = GPIO_DT_SPEC_GET_OR(SW1_NODE, gpios,
                                                                {0});

static struct gpio_callback button_cb_data1;
static struct gpio_callback button_cb_data2;


void button_pressed1(const struct device *dev, struct gpio_callback *cb,
                    uint32_t pins)
{  
   
    if (gpio_pin_get(button.port, button.pin)) {
        // printf("van tay 22 \n");
        //
    }else {
        //  printf("van tay \n");
        //   gpio_pin_configure_dt(&button, GPIO_DISCONNECTED);
    }
}
uint8_t button2_pressed = false; // Đánh dấu nút bấm 2 đã được nhấn


#define DEBOUNCE_TIME_MS 50  // Thời gian debounce (ms)

static uint64_t last_button_press_time = 0;  // Thời gian lần nhấn trước (ms)
static uint64_t current_time_ms = 0;        // Thời gian hiện tại (ms)
static uint32_t button_press_count = 0;     // Số lần nhấn nút đã xử lý
bool button_pressed_flag_2 = true;  // Cờ debounce
static struct k_timer debounce_timer;       // Timer debounce
uint8_t count_id_padd=0;
extern bool check_ms_500;
void button_pressed2(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    static bool button_pressed_flag_1 = false;
    static uint32_t last_time = 0;
    static uint8_t last_pad = 0;
    uint32_t current_time;
    uint8_t pad = 0;
        if (!button_pressed_flag_1) {
        
            button_pressed_flag_1 = true;
            if (gpio_pin_get(button_1.port, button_1.pin)) {  
                 k_work_submit(&keypad_work); // Gửi công việc vào Workqueue
                 check_ms_500=0;
              
            }
            else {
                 button_pressed_flag_2=true;
           
            }
            button_pressed_flag_2 = false;
            button_pressed_flag_1 = false; 
        } 
}

void INT_button_task(){
    void (*button_handlers[])(const struct device*, struct gpio_callback*, uint32_t) = { button_pressed1, button_pressed2};
    gpio_pin_configure_dt(&button, GPIO_INPUT);
    gpio_pin_interrupt_configure_dt(&button, GPIO_INT_LEVEL_INACTIVE);
    gpio_init_callback(&button_cb_data1, button_handlers[0], BIT(button.pin));
    gpio_add_callback(button.port, &button_cb_data1);

    gpio_pin_configure_dt(&button_1, GPIO_INPUT);
    gpio_pin_interrupt_configure_dt(&button_1, GPIO_INT_EDGE_BOTH);
    gpio_init_callback(&button_cb_data2, button_handlers[1], BIT(button_1.pin));
    gpio_add_callback(button_1.port, &button_cb_data2);
}

void disconnect_gpio(){
        printf("van tay 1 \n");
          gpio_pin_configure_dt(&button, GPIO_INT_LEVEL_ACTIVE);
}


