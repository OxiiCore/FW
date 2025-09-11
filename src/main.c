#include <stddef.h>
#include <string.h>
#include <errno.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/services/bas.h>
#include <zephyr/bluetooth/services/hrs.h>
#include <zephyr/bluetooth/services/ias.h>

#include <zephyr/types.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/services/bas.h>
#include <zephyr/bluetooth/services/hrs.h>
#include <zephyr/bluetooth/services/ias.h>
#include <zephyr/drivers/uart.h>

#include "52840_nvs.h"
#include "dfu_target.h"
#include "52840_mesh.h"

void blink_led_1(uint8_t seconds, uint8_t mesh, uint8_t key);
void blink_led_2(uint8_t seconds, uint8_t mesh, uint8_t key);
void blink_led_3(uint8_t seconds, uint8_t mesh_connect);


void hrs_notify_new(void)
{
	static uint8_t heartrate1 = 90U;

	/* Heartrate measurements simulation */
	heartrate1+=3;
	if (heartrate1 == 160U) {
		heartrate1 = 90U;
	}
    printk("NEW  ");
	bt_hrs_notify(heartrate1);
    
}



#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/printk.h>
#include <inttypes.h>
#include <sys/types.h>
#include "52840_nvs.h"
#include "model_handler.h"
#include "52840_timer.h"
#include "ultis_oxii.h"




// Định nghĩa hàng đợi với kích thước 10


bool reset_user=false;
extern bool connected_ble;
extern bool printed_odd_hour;
extern uint16_t adrr_gw_tesst;
extern uint8_t reset_new;
// DFU
static struct bt_mesh_blob_io_flash blob_flash_stream;

K_SEM_DEFINE(button_sem, 0, 1); 
#define SLEEP_TIME_MS	100
#define SW0_NODE	DT_ALIAS(sw0)
#define SW1_NODE	DT_ALIAS(sw1)
#define SW2_NODE	DT_ALIAS(sw2)
#define SW3_NODE	DT_ALIAS(sw3)
#if !DT_NODE_HAS_STATUS(SW0_NODE, okay)
#error "Unsupported board: sw0 devicetree alias is not defined"
#endif
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET_OR(SW0_NODE, gpios,
                                                              {0});
static const struct gpio_dt_spec button_1 = GPIO_DT_SPEC_GET_OR(SW1_NODE, gpios,
{0});
static const struct gpio_dt_spec button_2 = GPIO_DT_SPEC_GET_OR(SW2_NODE, gpios,
{0});
static const struct gpio_dt_spec button_rs = GPIO_DT_SPEC_GET_OR(SW3_NODE, gpios,
{0});

static struct gpio_callback button_cb_data1;
static struct gpio_callback button_cb_data2;
static struct gpio_callback button_cb_data3;
static struct gpio_callback button_cb_data_rs;


struct gpio_dt_spec GPIO_2_0 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios,
                                                     {0});
struct gpio_dt_spec GPIO_2_1 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led1), gpios,
                                                    {0});
struct gpio_dt_spec GPIO_1_0 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led2), gpios,
{0});
struct gpio_dt_spec GPIO_1_1 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led3), gpios,
{0});
struct gpio_dt_spec GPIO_3_0 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led4), gpios,
{0});
struct gpio_dt_spec GPIO_3_1 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led5), gpios,
{0});
struct gpio_dt_spec GPIO_k1 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led6), gpios,
{0});
struct gpio_dt_spec GPIO_k2 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led7), gpios,
{0});
struct gpio_dt_spec GPIO_k3 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led8), gpios,
{0});
bool app_mesh;                                                  
bool val_count = false;
bool led_state = true;


bool led_state_rs = true;
bool reset_required = false;
bool w_switch_received_reset = false;
bool ble = false;
uint8_t led_MSP;
bool time_BH =false;
bool last_led_state_3 = false;
bool last_led_state_1 = false;
bool last_led_state_2 = false;
int nvs=0;
int count =0;


#define QUEUE_SIZE 100
K_MSGQ_DEFINE(my_queue, sizeof(data), QUEUE_SIZE, 4);


bool Button_RS_2 = false;
void hard_resset(){
        static uint32_t button_press_start_time = 0;
        static bool button_is_pressed = false;
        static uint32_t last_print_time = 0; // Biến để lưu thời gian in lần cuối
        uint8_t reset = gpio_pin_get(button.port, button.pin);
        uint8_t reset1 = gpio_pin_get(button_1.port, button_1.pin);
        uint8_t reset2 = gpio_pin_get(button_2.port, button_2.pin);
        if ((reset||reset1||reset2) && !button_is_pressed) {
        // Bắt đầu nhấn nút
        button_press_start_time = k_uptime_get_32();
        last_print_time = button_press_start_time;
        button_is_pressed = true;
        Button_RS_2=true;

        
        
    }  else {
        button_is_pressed=false;
         Button_RS_2=false;
    }
    

}

extern uint16_t addr_gateway;
extern uint16_t adrr_gw;

void button_pressed1(const struct device *dev, struct gpio_callback *cb,
                    uint32_t pins)
{  
    static bool button_pressed_flag_1 = false;
    uint8_t led_state_1 = data.led_1;
    if(data.Child_look ==0){
    if (!button_pressed_flag_1) {
        button_pressed_flag_1 = true;
        if (gpio_pin_get(button.port, button.pin)) {
            // Đảo trạng thái của LED khi nút được nhấn
            led_state_1 = !data.led_1;
            // gpio_pin_set(GPIO_1_0.port, GPIO_1_0.pin, data.led_1);
            // gpio_pin_set(GPIO_1_1.port, GPIO_1_1.pin, !data.led_1);
            // gpio_pin_set(GPIO_k1.port, GPIO_k1.pin, data.led_1);
            // printk("nhan nut1 [%d] \n",led_state_1 );
            data.led_1=led_state_1;      
            last_led_state_1 = 1;    
           
        }
        button_pressed_flag_1 = false; // Đặt lại biến sau khi hoàn thành xử lý
    } 
    }
    hard_resset();
}

void button_pressed2(const struct device *dev, struct gpio_callback *cb,
                    uint32_t pins)
{  
    static bool button_pressed_flag_2 = false;
    uint8_t led_state_2 = data.led_2;
    if(data.Child_look ==0){
    if (!button_pressed_flag_2) {
        button_pressed_flag_2 = true;
        if(gpio_pin_get(button_1.port, button_1.pin)){
                led_state_2 = !data.led_2;
            // gpio_pin_set(GPIO_2_0.port, GPIO_2_0.pin, data.led_2);
            // gpio_pin_set(GPIO_2_1.port, GPIO_2_1.pin, !data.led_2);
            // gpio_pin_set(GPIO_k2.port, GPIO_k2.pin, data.led_2);
            // printk("nhan nut2 [%d] \n",led_state_2 );
            data.led_2=led_state_2;    
            last_led_state_2 = 1;   
        }
        button_pressed_flag_2 = false; // Đặt lại biến sau khi hoàn thành xử lý
    } 
    }
hard_resset();
}
void button_pressed3(const struct device *dev, struct gpio_callback *cb,
                    uint32_t pins)
{  
    static bool button_pressed_flag_3 = false;
    uint8_t led_state_3 = data.led_2;
     if(data.Child_look ==0){
    
    if (!button_pressed_flag_3) {
        button_pressed_flag_3 = true;
        
        if(gpio_pin_get(button_2.port, button_2.pin)){
                led_state_3 = !data.led_3;
            // gpio_pin_set(GPIO_3_0.port, GPIO_3_0.pin, data.led_3);
            // gpio_pin_set(GPIO_3_1.port, GPIO_3_1.pin, !data.led_3);
            // gpio_pin_set(GPIO_k3.port, GPIO_k3.pin, data.led_3);
            // printk("nhan nut3 [%d] \n",led_state_3 );
            data.led_3=led_state_3;      
            last_led_state_3 = 1;  

              
        }
        button_pressed_flag_3 = false; // Đặt lại biến sau khi hoàn thành xử lý
    } 
     }
     hard_resset();
}

void button_pressed_rs(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{  
    static bool button_pressed_flag_rs =false;
    static uint32_t count_rs =0;
        if (!button_pressed_flag_rs) {
        button_pressed_flag_rs = true;
        
        if(gpio_pin_get(button_rs.port, button_rs.pin)){
                led_state_rs = !led_state_rs;
            printk("nhan nut rs[%d] \n",count_rs );
            count_rs++;
            if (count_rs ==3){
                    w_switch_received_reset = true;
                    count_rs=0;
            }
              
        }
        button_pressed_flag_rs = false; // Đặt lại biến sau khi hoàn thành xử lý
    } 
}
void button_task(){
    void (*button_handlers[])(const struct device*, struct gpio_callback*, uint32_t) = { button_pressed1, button_pressed2, button_pressed3,button_pressed_rs};
    gpio_pin_configure_dt(&button, GPIO_INPUT);
    gpio_pin_configure_dt(&button_1, GPIO_INPUT);
    gpio_pin_configure_dt(&button_2, GPIO_INPUT);
    gpio_pin_configure_dt(&button_rs, GPIO_INPUT);
    gpio_pin_interrupt_configure_dt(&button, GPIO_INT_EDGE_BOTH);
    gpio_pin_interrupt_configure_dt(&button_1, GPIO_INT_EDGE_BOTH);
    gpio_pin_interrupt_configure_dt(&button_2, GPIO_INT_EDGE_BOTH);
    gpio_pin_interrupt_configure_dt(&button_rs, GPIO_INT_EDGE_BOTH);
    gpio_init_callback(&button_cb_data1, button_handlers[0], BIT(button.pin));
    gpio_init_callback(&button_cb_data2, button_handlers[1], BIT(button_1.pin));
    gpio_init_callback(&button_cb_data3, button_handlers[2], BIT(button_2.pin));
    gpio_init_callback(&button_cb_data_rs, button_handlers[3], BIT(button_rs.pin));
    gpio_add_callback(button.port, &button_cb_data1);
    gpio_add_callback(button_1.port, &button_cb_data2);
    gpio_add_callback(button_2.port, &button_cb_data3);
    gpio_add_callback(button_rs.port, &button_cb_data_rs);
}

// void led_task(void)
// {
//     bool action_done = false;
//     int count = 0;
//     while (1) {
//         if (GPIO_17.port) {
//             /* If we have an LED, match its state to the button's. */
//             int val = gpio_pin_get_dt(&button); 
//             if (val > 0) {

//                 count++;
//                 // printk("thoi gian bam nut3 %d\n", count);
//                 val_count = count % 2;
//                 if (count >= 50) {
//                     // w_switch_received_reset=1;
//                     action_done=true;
                    
//                 } else {
//                     w_switch_received_reset=0;
//                     if ((count>=45)) {
//                         // gpio_pin_set_dt(&GPIO_20, val_count);
//                     }
//                 }
 
//             } else {
//                 if(action_done==true){
//                     printk("reset\n");
//                     w_switch_received_reset=1;
//                     action_done=false;
//                 }
//                 count = 0;
//             } 
//         }
//         k_sleep(K_MSEC(100)); 
//     }
// }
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
    uint8_t count_reset = 0;
	while (1) {
            if ((w_switch_received_reset==1)&&(data.bool_reset==false)) {
            printk("data.check_mesh lan 1: %d\n", data.mesh);
            data.bool_reset =true;
            w_switch_received_reset=0;
            // app_mesh=1;  
            // reset_required=1;
            }    

            if(reset_new){
                printk("data.check_mesh  new:");
                data.bool_reset_new =true;
                reset_new=0;
            }

            count_reset++;   
           
            blink_led_3(count_reset, connected_ble);  
            blink_led_1(count_reset, data.mesh_RS, data.mesh_init);
           
            
		 k_sleep(K_SECONDS(0.5));
	}
}

void create_hard_reset_task(void)
{
    // printk("6. hard_reset\n");
    k_thread_create(&hard_reset_thread_data, hard_reset_stack_area, K_THREAD_STACK_SIZEOF(hard_reset_stack_area),
                    hard_reset, NULL, NULL, NULL, RESET_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&hard_reset_thread_data, "hard_reset");
}
extern uint8_t tid_json;
extern uint8_t level_json;
void check_and_send_data(uint16_t addr_gateway) {
    // Khai báo các biến static để lưu trạng thái LED trước đó

    static int last_led_state_1_prev = -1;
    static int last_led_state_2_prev = -1;
    static int last_led_state_3_prev = -1;
    // printk("send to server 0x%04X", addr_gateway);
    
    if(tid_json==9){
        send_data_to_level_mobile_new(9, level_json,0x0001);
        printk("dieu khien tu app All button\n");
        // update_state_button_3(level_json);
        // k_msleep(100);
        // update_state_button_2(level_json);
        // k_msleep(100);
        // update_state_button_1(level_json);
        data.led_1 = level_json;
        data.led_2=level_json;
        data.led_3=level_json;
        update_state_button(data.led_1,data.led_2,data.led_3);
    }

    // Kiểm tra nếu trạng thái LED 1 thay đổi
    if ((last_led_state_1_prev != data.led_1)&&(tid_json!=9)) {

        bool er1 = send_data_to_server_on_off_server(TID_UP_BT_ID1, data.led_1, adrr_gw);
        if(er1==0){
            send_data_to_level_mobile_new(1,data.led_1, 0x0001 );
        }
        
       
        update_state_button_1(data.led_1);

    }

    // Kiểm tra nếu trạng thái LED 2 thay đổi
    if (last_led_state_2_prev != data.led_2&&(tid_json!=9)) {
        bool er2 = send_data_to_server_on_off_server(TID_UP_BT_ID2, data.led_2, adrr_gw);
        if(er2==0){
            send_data_to_level_mobile_new(2,data.led_2, 0x0001 );

        }
        
        update_state_button_2(data.led_2);
    }

    // Kiểm tra nếu trạng thái LED 3 thay đổi
    if (last_led_state_3_prev != data.led_3&&(tid_json!=9)) {
        bool er3 =send_data_to_server_on_off_server(TID_UP_BT_ID3, data.led_3, adrr_gw);
        if(er3==0){
            send_data_to_level_mobile_new(3,data.led_3, 0x0001 );
        }
        
        update_state_button_3(data.led_3);
    }
    // Cập nhật trạng thái trước đó
    // send_to_update_mesh_button(connected_ble);
    // write_data();
    last_led_state_1_prev = data.led_1;
    last_led_state_2_prev = data.led_2;
    last_led_state_3_prev = data.led_3;
    tid_json=0;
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
               
         
                printk("resset harrd 1\n");
                // data.mesh_RS=0;
                
                data.mesh=MESH_DEL;
                data.ble=BLE_OFF;
                data.bool_reset=0;
                del_mobile =false;
                data.Child_look=0;
                write_data();
                reset_required=1;
            }
            if( reset_user ==true){
                printk("Hard reset user\n");
                
                data.mesh = MESH_ON;
                data.ble= BLE_ON;
                data.bool_app=false;
                write_data();
                reset_required=1;
            }
            // _END:
            if(data.bool_app==true){
                printk("data.mesh=MESH_ON => Hard reset\n");
                data.mesh_RS=1;
                
                data.mesh = MESH_ON;
                data.ble= BLE_ON;
                data.bool_app=false;
                write_data();
                reset_required=1;
                printk("rebooting...\n");
            }
            //  xóa thanh công thi vào đây
            if((data.mesh==MESH_DEL&&ble==true)){
                printk("data.mesh=MESH_DEL => Hard reset\n");
                //  data.mesh_RS=0;
                data.mesh_init=0;
                data.mesh=0;
                data.ble=0;
                ble=false;
                write_data();
                reset_required=1;
                printk("rebooting...\n");


            }
            if (last_led_state_3==1||last_led_state_2==1||last_led_state_1 ==1||send_app==1){
                check_and_send_data(adrr_gw_tesst);
                write_data();
                if(last_led_state_3==1){
                    last_led_state_3=0;
                }if(last_led_state_2==1){
                    last_led_state_2=0;
                }if(last_led_state_1==1){
                    last_led_state_1=0;
                }if(send_app==1){
                    send_app=0;
                }
            }
            if(data.comand==true && command==true){
                printk("resset harrd 4\n");
                data.comand=true;
                write_data();
                command=false;
            }
            if(data.bool_reset_new==true){
                printk("resset harrd 5 \n");
                data.mesh_RS=0;
                data.bool_reset_new=false;
                write_data();
                reset_required=1;
            }
            
            // if(printed_odd_hour == true&&data.time_BH_nvs==false){
            //     data.time_BH_nvs=true;
            //     del_timer=true;
            //     write_data();
            // }
        }
        k_sleep(K_SECONDS(0.001));
    }
}

void create_save_nvs_task(void)
{
    printk("7. save_nvs_task..\n");
    k_thread_create(&save_nvs_thread_data, save_nvs_stack_area, K_THREAD_STACK_SIZEOF(save_nvs_stack_area),
                    save_nvs_task, NULL, NULL, NULL, SAVE_NVS_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&save_nvs_thread_data, "save_nvs_task");
}

void update_state_button(uint8_t button_1, uint8_t button_2,uint8_t button_3){
    gpio_pin_set_dt(&GPIO_1_0,!button_1);
    gpio_pin_set_dt(&GPIO_1_1,button_1);

    gpio_pin_set_dt(&GPIO_2_0,!button_2);
    gpio_pin_set_dt(&GPIO_2_1,button_2);

    gpio_pin_set_dt(&GPIO_3_0,!button_3);
    gpio_pin_set_dt(&GPIO_3_1,button_3);
    
    gpio_pin_set_dt(&GPIO_k1, !button_1);
    gpio_pin_set_dt(&GPIO_k2, !button_2);
    gpio_pin_set_dt(&GPIO_k3, !button_3);
}

void update_state_button_led(uint8_t button_1, uint8_t button_2,uint8_t button_3){
    gpio_pin_set_dt(&GPIO_1_0,!button_1);
    gpio_pin_set_dt(&GPIO_1_1,button_1);

    gpio_pin_set_dt(&GPIO_2_0,!button_2);
    gpio_pin_set_dt(&GPIO_2_1,button_2);

    gpio_pin_set_dt(&GPIO_3_0,!button_3);
    gpio_pin_set_dt(&GPIO_3_1,button_3);
}


void update_state_button_1(uint8_t button_1){
    gpio_pin_set_dt(&GPIO_1_0,!button_1);
    gpio_pin_set_dt(&GPIO_1_1,button_1);
    gpio_pin_set_dt(&GPIO_k1, !button_1);
}
void update_state_button_2(uint8_t button_2){
    gpio_pin_set_dt(&GPIO_2_0,!button_2);
    gpio_pin_set_dt(&GPIO_2_1,button_2);
    gpio_pin_set_dt(&GPIO_k2, !button_2);
 

}
void update_state_button_3(uint8_t button_3){
    gpio_pin_set_dt(&GPIO_3_0,!button_3);
    gpio_pin_set_dt(&GPIO_3_1,button_3);
    gpio_pin_set_dt(&GPIO_k3, !button_3);

}
bool led_1=0;
bool led_2=0;
bool led_3=0;
uint8_t count_blink;
void blink_led_2(uint8_t seconds, uint8_t mesh, uint8_t key){
    

        if(seconds%2==0){
            switch (led_2){
                case 0:
                gpio_pin_set_dt(&GPIO_2_0,led_2);
                led_2 =1;
                break;
                case 1:
                gpio_pin_set_dt(&GPIO_2_0,led_2);
                led_2 =0;
                break;
            }
        }
    
}

void blink_led_3(uint8_t blink_led, uint8_t mesh_connect){
    
    if(mesh_connect){
        if(blink_led%2 ==0){
            switch (led_3){
                case 0:
                gpio_pin_set_dt(&GPIO_3_0,led_3);
                led_3 =1;
                break;
                case 1:
                gpio_pin_set_dt(&GPIO_3_0,led_3);
                led_3 =0;
                break;
            }
        }
    }else return;
}

bool check_update_led;
void blink_led_1(uint8_t seconds, uint8_t mesh, uint8_t key){
    if(mesh==0||key!=6){
     if(seconds%2==0){
            switch (led_1){
                case 0:
                // gpio_pin_set_dt(&GPIO_1_0,led_1);
                gpio_pin_set_dt(&GPIO_2_0,led_1);
                led_1 =1;
                break;
                case 1:
                // gpio_pin_set_dt(&GPIO_1_0,led_1);
                gpio_pin_set_dt(&GPIO_2_0,led_1);
                led_1 =0;
                break;
            }
        }
     }

     if(check_update_led==0&&(mesh==2&&key==6&&data.mesh_RS==1))
     {
        check_update_led=1;
        update_state_button(data.led_1,data.led_2,data.led_3 );
     }

}
void init_gpio(){
    gpio_pin_configure_dt(&GPIO_1_0, GPIO_OUTPUT_HIGH);
    gpio_pin_configure_dt(&GPIO_1_1, GPIO_OUTPUT_HIGH);

    gpio_pin_configure_dt(&GPIO_2_1, GPIO_OUTPUT_HIGH);
    gpio_pin_configure_dt(&GPIO_2_0, GPIO_OUTPUT_HIGH);

    gpio_pin_configure_dt(&GPIO_3_0, GPIO_OUTPUT_HIGH);
    gpio_pin_configure_dt(&GPIO_3_1, GPIO_OUTPUT_HIGH);

    gpio_pin_configure_dt(&GPIO_k1, GPIO_OUTPUT_HIGH);                      
    gpio_pin_configure_dt(&GPIO_k2, GPIO_OUTPUT_HIGH);
    gpio_pin_configure_dt(&GPIO_k3, GPIO_OUTPUT_HIGH);
    read_data_state();
    switch (data_state.state_mode)
    {
    case OFF_BUTTON: //
        /* code */
        data.led_1=0;
        data.led_2=0;
        data.led_3=0;
        break;
    case ON_BUTTON:
        /* code */
        data.led_1=1;
        data.led_2=1;
        data.led_3=1;
        break;
    default:
        break;
    }
    update_state_button(data.led_1,data.led_2,data.led_3 );
}



extern uint16_t led1;
extern uint16_t led2;
extern uint16_t led3;
extern char result_new;
void main(void)
{
    init_nvs();   
    // get_seri();
    get_seri_new();
    init_gpio();
    button_task();
    timer_Tan();
    bt_mesh_blob_io_flash_init(&blob_flash_stream, FIXED_PARTITION_ID(slot1_partition),0);
    dfu_distributor_init(&blob_flash_stream);
	dfu_mesh_target_init(&blob_flash_stream);  
    // if(app_start()){
        create_reboot_task();
        create_switch_task();
        create_hard_reset_task();
        create_save_nvs_task();
    // }
    create_hen_gio_task();
    if(data.time_BH_nvs==false){
        create_time_task();
    }    
    check_button_change(data.mesh_RS);
    uint8_t count_tesst = 0;
    uint8_t tesst_ble = 0;
    uint8_t u_one_send=0;

    while (1) {
        count_tesst++;
        tesst_ble++;
        // printk(" OTA10 FW1 %d W_VER 0x%d BLE: %d mesh %d, 1: %d - 2: %d - 3: %d - [0x%04X]\n",FW_VER,data_state.state_mode, data.mesh , data.mesh_init, data.led_1, data.led_2, data.led_3, adrr_gw);
        // printk("  RESERT25  %d est5 - %d : Mesh_init -%d  mesh_RS %d, [%d%d%d]- 0x%04X\n",tesst_ble,  data.mesh,  data.mesh_init, data.mesh_RS, data.led_1,data.led_2,data.led_3,adrr_gw );
        k_msleep(3000);
        // BLE_Mesh_logInfoGroup();
        if(data.mesh_init==6&&data.mesh==2&&tesst_ble<10){
            update_state_button_led(data.led_1,data.led_2,data.led_3);
            u_one_send=1;
        }
        
        check_led_state_and_send_data(count_tesst, adrr_gw );
        // printk("  RESERT18  %d est5 - %d : Mesh_init -%d  mesh_RS %d, [%d%d%d]- 0x%04X\n",tesst_ble,  data.mesh,  data.mesh_init, data.mesh_RS, data.led_1,data.led_2,data.led_3,adrr_gw );
        if(data.mesh_RS==0 && data.mesh_init==6&&tesst_ble>=40){
            data.mesh_RS=1;
            data.mesh_app=0;
            write_data();
            reset_required=1;
        }
    }

}

