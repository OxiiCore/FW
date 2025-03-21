#include <zephyr/types.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/drivers/gpio.h>
#include "door.h"

#define SW0_NODE	DT_ALIAS(sw0)
#define SW1_NODE	DT_ALIAS(sw1)
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET_OR(SW0_NODE, gpios,
                                                              {0});
static const struct gpio_dt_spec button_1 = GPIO_DT_SPEC_GET_OR(SW1_NODE, gpios,
                                                                {0});
static struct gpio_callback button_cb_data;
static struct gpio_callback button_cb_data1;
static struct gpio_callback button_cb_data2;



void button_pressed1(const struct device *dev, struct gpio_callback *cb,
                    uint32_t pins)
{  
    static bool button_pressed_flag_1 = false;

    if (!button_pressed_flag_1) {
        button_pressed_flag_1 = true;
        if (gpio_pin_get(button.port, button.pin)) {
           
        
            printk("nhan nut1\n");
           
        }
        button_pressed_flag_1 = false; // Đặt lại biến sau khi hoàn thành xử lý
    } 
}
void button_pressed2(const struct device *dev, struct gpio_callback *cb,
                    uint32_t pins)
{  
    static bool button_pressed_flag_1 = false;

    if (!button_pressed_flag_1) {
        button_pressed_flag_1 = true;
        if (gpio_pin_get(button.port, button.pin)) {
           
        
            printk("nhan nut2 \n" );
               
        }
        button_pressed_flag_1 = false; // Đặt lại biến sau khi hoàn thành xử lý
    } 
}

void button_task(){
    int ret;
    void (*button_handlers[])(const struct device*, struct gpio_callback*, uint32_t) = { button_pressed1, button_pressed2};
    gpio_pin_configure_dt(&button, GPIO_INPUT);
    gpio_pin_configure_dt(&button_1, GPIO_INPUT);

    gpio_pin_interrupt_configure_dt(&button, GPIO_INT_EDGE_BOTH);
    gpio_pin_interrupt_configure_dt(&button_1, GPIO_INT_EDGE_BOTH);

    gpio_init_callback(&button_cb_data1, button_handlers[0], BIT(button.pin));
    gpio_init_callback(&button_cb_data2, button_handlers[1], BIT(button_1.pin));

    gpio_add_callback(button.port, &button_cb_data1);
    gpio_add_callback(button_1.port, &button_cb_data2);

}