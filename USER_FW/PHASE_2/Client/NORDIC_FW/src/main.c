
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/printk.h>
#include <inttypes.h>
#include <sys/types.h>
#include "52840_nvs.h"
#include "model_handler.h"

// DFU
static struct bt_mesh_blob_io_flash blob_flash_stream;

K_SEM_DEFINE(button_sem, 0, 1); 
#define SLEEP_TIME_MS	100
#define SW0_NODE	DT_ALIAS(sw0)
#if !DT_NODE_HAS_STATUS(SW0_NODE, okay)
#error "Unsupported board: sw0 devicetree alias is not defined"
#endif
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET_OR(SW0_NODE, gpios,
                                                              {0});
static struct gpio_callback button_cb_data;
struct gpio_dt_spec GPIO_17 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios,
                                                     {0});
struct gpio_dt_spec GPIO_20 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led1), gpios,
                                                    {0});
// // struct gpio_dt_spec GPIO_10 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led1), gpios,
// // {0});
bool app_mesh;                                                  
bool val_count = false;
static int button_press_count = 0;
static bool button_pressed_flag = false;
static uint32_t button_press_start_time;
bool led_state = true;
bool reset_required = false;
bool w_switch_received_reset = false;
bool ble = false;
uint8_t led_MSP;
bool time_BH =false;
bool last_led_state = false;
int nvs=0;
int count =0;
// extern bool printed_odd_hour;


void button_pressed(const struct device *dev, struct gpio_callback *cb,
                    uint32_t pins)
{  
    // printk("nhan nut1\n");
    if (!button_pressed_flag) {
        button_pressed_flag = true;
        button_press_start_time = k_uptime_get_32();
      
        if (gpio_pin_get(button.port, button.pin)) {
            // Đảo trạng thái của LED khi nút được nhấn
            // led_state = !led_state;
            led_state = data.led_0;
            gpio_pin_set(GPIO_17.port, GPIO_17.pin, led_state);
            last_led_state = 1; 
         
        }
        button_pressed_flag = false; // Đặt lại biến sau khi hoàn thành xử lý
    } 
}

void button_task(){
    int ret;
    if (!device_is_ready(button.port)) {
        printk("Error: button device %s is not ready\n",
               button.port->name);
        return;
    }

    ret = gpio_pin_configure_dt(&button, GPIO_INPUT);
    if (ret != 0) {
        printk("Error %d: failed to configure %s pin %d\n",
               ret, button.port->name, button.pin);
        return;
    }

    ret = gpio_pin_interrupt_configure_dt(&button,
                                          GPIO_INT_EDGE_BOTH);
    if (ret != 0) {
        printk("Error %d: failed to configure interrupt on %s pin %d\n",
                ret, button.port->name, button.pin);
        return;
    }
    gpio_init_callback(&button_cb_data, button_pressed, BIT(button.pin));
    gpio_add_callback(button.port, &button_cb_data);
    if (GPIO_17.port && !device_is_ready(GPIO_17.port)) {
        printk("Error %d: LED device %s is not ready; ignoring it\n",
               ret, GPIO_17.port->name);
        GPIO_17.port = NULL;
    }

    printk("Press the button\n");
}
void led_task(void)
{
    bool action_done = false;
    int count = 0;
    while (1) {
        if (GPIO_17.port) {
            /* If we have an LED, match its state to the button's. */
            int val = gpio_pin_get_dt(&button); 
            if (val > 0) {

                count++;
                // printk("thoi gian bam nut3 %d\n", count);
                val_count = count % 2;
                if (count >= 50) {
                    // w_switch_received_reset=1;
                    action_done=true;
                    
                } else {
                    w_switch_received_reset=0;
                    if ((count>=45)) {
                        gpio_pin_set_dt(&GPIO_20, val_count);
                    }
                }
 
            } else {
                if(action_done==true){
                    printk("reset\n");
                    w_switch_received_reset=1;
                    action_done=false;
                }
                count = 0;
            } 
        }
        k_sleep(K_MSEC(100)); 
    }
}
#define LED_TASK_STACK_SIZE 1024
#define LED_TASK_PRIORITY 3
K_THREAD_STACK_DEFINE(led_task_stack, LED_TASK_STACK_SIZE);
struct k_thread led_task_data;
#define REBOOT_STACK_SIZE 1024
#define REBOOT_PRIORITY 3

K_THREAD_STACK_DEFINE(reboot_stack_area, REBOOT_STACK_SIZE);
static struct k_thread reboot_thread_data;
void reboot_task(void *p1, void *p2, void *p3)
{
    while (1) {
        k_sleep(K_SECONDS(0.01));

        if ((reset_required == true)) {
			k_sleep(K_SECONDS(1));
			// printk("rebbot tast\n");
            sys_reboot(0);
        }
    }
}
void create_reboot_task(void)
{
    // printk("4. Reboot_Task\n");
    k_thread_create(&reboot_thread_data, reboot_stack_area, K_THREAD_STACK_SIZEOF(reboot_stack_area),
                    reboot_task, NULL, NULL, NULL, REBOOT_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&reboot_thread_data, "Reboot_Task");
}

#define RESET_STACK_SIZE 1024
#define RESET_PRIORITY 5

K_THREAD_STACK_DEFINE(reset_stack_area, RESET_STACK_SIZE);
static struct k_thread reset_thread_data;

bool check_hard_reset;
void switch_task(void *p1, void *p2, void *p3)
{
    while (1) {
                if (app_mesh==true){
                    app_mesh=0;
                    data.bool_app=true;  
                }
        k_sleep(K_SECONDS(0.01));
	}
}

void create_switch_task(void)
{
    printk("5. switch_task\n");
    k_thread_create(&reset_thread_data, reset_stack_area, K_THREAD_STACK_SIZEOF(reset_stack_area),
                    switch_task, NULL, NULL, NULL, RESET_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&reset_thread_data, "switch_task");
    
}

// task check hard_reset
#define HARD_RESET_STACK_SIZE 1024
#define HARD_RESET_PRIORITY 4
K_THREAD_STACK_DEFINE(hard_reset_stack_area, HARD_RESET_STACK_SIZE);
static struct k_thread hard_reset_thread_data;
void hard_reset(){
	int i; 
	while (1) {
            if ((w_switch_received_reset==1)&&(data.bool_reset==false)) {
            // printk("data.check_mesh lan 1: %d\n", data.mesh);
            data.bool_reset =true;
            w_switch_received_reset=0;
            // app_mesh=1;  
            // reset_required=1;
            }            
		 k_sleep(K_SECONDS(0.5));
	}
}
extern uint16_t addr_gateway;
void create_hard_reset_task(void)
{
    // printk("6. hard_reset\n");
    k_thread_create(&hard_reset_thread_data, hard_reset_stack_area, K_THREAD_STACK_SIZEOF(hard_reset_stack_area),
                    hard_reset, NULL, NULL, NULL, RESET_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&hard_reset_thread_data, "hard_reset");
}

#define SAVE_NVS_STACK_SIZE 1024
#define SAVE_NVS_PRIORITY 3

K_THREAD_STACK_DEFINE(save_nvs_stack_area, SAVE_NVS_STACK_SIZE);
static struct k_thread save_nvs_thread_data;
bool command=false;
extern bool del_mobile;
bool send_app=false;
extern bool del_timer;



void save_nvs_task(void *p1, void *p2, void *p3)
{
    while (1) {
        if (!reset_required) {
            // hard resset
            if (data.bool_reset == true||del_mobile ==true) {
                // init_nvs();
                data.mesh=MESH_DEL;
                data.ble=BLE_OFF;
                data.bool_reset=0;
                del_mobile =false;
                // printk("harrd resset task\n");
                write_data();
                reset_required=1;
            }
            // _END:
            if(data.bool_app==true){

                data.mesh = MESH_ON;
                data.ble = BLE_ON;
                data.bool_app=false;
               
                write_data();
                reset_required=1;
            }
        
            if(data.mesh==MESH_DEL&&ble==true){
                
                data.mesh=0;
                
                data.ble=0;
                ble=false;
                write_data();
                reset_required=1;

            }
            if (last_led_state ==1||send_app==1){
                data.led_0=!led_state;
                write_data();
                
                if(addr_gateway){

                send_data_to_level_server(TID_UP_BT_ID1, data.led_0, addr_gateway); 
                }else{
          
                send_data_to_level_mobile(TID_UP_BT_ID1, data.led_0, 0x0001);
                   
                }

                last_led_state=0;
                send_app=0;
                led_state = !led_state;
              
            }
            if(data.comand==true && command==true){
    
                data.comand=true;
                write_data();
                command=false;

            }
            // if(printed_odd_hour == true&&data.time_BH_nvs==false){
            //     data.time_BH_nvs=true;
            //     del_timer=true;
            //     write_data();
            // }
            
        }
        k_sleep(K_SECONDS(0.1));
    }
}

void create_save_nvs_task(void)
{
    printk("7. save_nvs_task..\n");
    k_thread_create(&save_nvs_thread_data, save_nvs_stack_area, K_THREAD_STACK_SIZEOF(save_nvs_stack_area),
                    save_nvs_task, NULL, NULL, NULL, SAVE_NVS_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&save_nvs_thread_data, "save_nvs_task");
}

void main(void)
{
    init_nvs();   
    get_seri();
    gpio_pin_configure_dt(&GPIO_20, GPIO_OUTPUT);
    gpio_pin_configure_dt(&GPIO_17, GPIO_OUTPUT);
    button_task();
    k_tid_t led_thread = k_thread_create(&led_task_data, led_task_stack,
                                         K_THREAD_STACK_SIZEOF(led_task_stack),
                                         (k_thread_entry_t)led_task, NULL, NULL, NULL,
                                         LED_TASK_PRIORITY, 0, K_NO_WAIT);

                                         

    bt_mesh_blob_io_flash_init(&blob_flash_stream, FIXED_PARTITION_ID(slot1_partition),
					 0);
    dfu_distributor_init(&blob_flash_stream);
	dfu_target_init(&blob_flash_stream);    


    if(app_start()){
    create_reboot_task();
    create_switch_task();
    create_hard_reset_task();
    create_save_nvs_task();
    }
    create_hen_gio_task();
    if(data.time_BH_nvs==false){
        create_time_task();
    }
    gpio_pin_set_dt(&GPIO_17, !data.led_0);
    gpio_pin_set_dt(&GPIO_20, val_count);
    
    k_sem_init(&button_sem, 0, 1); // Khởi tạo semaphore
 
    while (1) {

        // printk(" check data BLE: %d data.led_0 \n", data.mesh );
        k_msleep(3000);
      
    }
}