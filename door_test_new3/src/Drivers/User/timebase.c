
#include <stddef.h>
#include <stdio.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/device.h>
#include <string.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/fs/nvs.h>
#include <zephyr/kernel.h>
#include <cmsis_os.h> 
#include <time.h>
#include <zephyr/kernel.h>
#include <zephyr/pm/device.h>
#include <zephyr/sys/poweroff.h>


#include "door.h"
struct k_timer my_timer;

uint32_t check_count=0;
uint64_t count_1s=0;
bool delay_100ms=0;
bool delay_1000ms=0;
bool delay_5000ms=0;
static uint32_t count_rs = 0;
extern bool motor;
extern bool button_pressed_flag_2;
uint8_t count_ti;
uint8_t count_s1;
uint8_t timer_1s;
// struct device *const cons = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
uint8_t check_ms_500 ;
void my_timer_handler(struct k_timer *dummy) {
    if(motor){
        check_count++;
        printf(" check_count .. %d ", check_count);
    }
    
    if(check_count>=10){
        Motor_OFF();
        check_count=0;
    }
    check_ms_500++;
    // printf(" check_ms_500 .. %d \n", check_ms_500);
    // if(check_ms_500>=10){
    //     check_ms_500=0;
    //     FINGERPRINT_DisPlay(NoColor);
    //     FINGERPRINT_EnterSleepMode(0);
    //     LED_Handle_Display_OFF_ALL(ET6034A_ADDRESS_1,1);
    //     sys_poweroff();

    // }



}
void init_my_timer() {
    k_timer_init(&my_timer, my_timer_handler, NULL);
}
void start_my_timer() {
    k_timer_start(&my_timer, K_NO_WAIT, K_MSEC(1000));
}
void stop_my_timer() {
    k_timer_stop(&my_timer);
}
void Timer_base(){
    init_my_timer(); 
    start_my_timer(); 
    
}
void delay_ms_time_base(uint32_t delay_time) {
    uint32_t start_time = check_count; // Lưu lại thời điểm bắt đầu
    printk("Delay time: %d ms\n", delay_time); // In giá trị delay_time
    while ((check_count - start_time) < delay_time) {
        __asm__ volatile("nop"); // Không làm gì, giảm tải CPU
    }
}

bool led_state = false; // Trạng thái LED
void Timer_Callback(void *arg) {
    // Tắt LED sau 5 giây
    LED_Handle_Display(ET6034A_ADDRESS_1, *(uint8_t *)arg, 0x00);
    led_state = false; // Cập nhật trạng thái LED
}


#define REBOOT_STACK_SIZE 1024
#define REBOOT_PRIORITY 3

K_THREAD_STACK_DEFINE(reboot_stack_area, REBOOT_STACK_SIZE);
static struct k_thread reboot_thread_data;
bool reset_required =false;
void reboot_task(void *p1, void *p2, void *p3)
{
    while (1) {
        k_sleep(K_SECONDS(1));
        printf("rebbot tast\n");
        sys_reboot(0);
    }
}


void create_reboot_task(void)
{
    printk("4. Reboot_Task\n");
    k_thread_create(&reboot_thread_data, reboot_stack_area, K_THREAD_STACK_SIZEOF(reboot_stack_area),
                    reboot_task, NULL, NULL, NULL, REBOOT_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&reboot_thread_data, "Reboot_Task");
}






