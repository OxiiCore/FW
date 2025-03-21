#include <zephyr/kernel.h>
#include <cmsis_os.h>
#include "52840_timer.h"
#include <zephyr/drivers/gpio.h>
#include "52840_SMT_Protocol.h"
extern myCronjobCountDown_t cronjobCountDown_setting;
extern struct gpio_dt_spec GPIO_17;
extern struct gpio_dt_spec GPIO_20;
schedule_t mySchedule;
#define STACK_SIZE 1024
#define PRIORITY 5
K_THREAD_STACK_DEFINE(thread_stack_area, STACK_SIZE);
struct k_thread thread_data;
extern uint16_t addr_gateway;
extern bool time_BH;

extern uint64_t time_mesh_test;
void time_tracking_task(void *p1, void *p2, void *p3)
{
    uint32_t start_time = k_uptime_get(); // Lấy thời gian khởi đầu
    bool printed_odd_hour = false; // Biến kiểm tra đã in giờ lẻ hay chưa

    while (1) {
        uint32_t current_time = k_uptime_get(); // Lấy thời gian hiện tại
        uint32_t elapsed_time = current_time - start_time;

        uint32_t seconds = elapsed_time / 1000; // Chuyển đổi thời gian sang giây
        uint32_t minutes = seconds / 60;        // Chia cho 60 để tính phút
        uint32_t hours = minutes / 60;          // Chia cho 60 để tính giờ

        seconds = seconds % 60;                // Lấy phần dư để tính số giây
        minutes = minutes % 60;                // Lấy phần dư để tính số phút

        // printk("Thoi gian hoat dong: %02d:%02d:%02d\n", hours, minutes, seconds);
        if ((hours % 2 != 0)&&(printed_odd_hour==false)) {
            
            printed_odd_hour = true; // Đánh dấu là đã in
            send_data_to_level_server(35, hours, addr_gateway); 
            send_data_to_level_mobile(35, hours, 0x0001); 
        }
            if (hours % 2 == 0) {
            printed_odd_hour = false;
        }
        if (time_BH==true){
            k_thread_abort(k_current_get());
        }
        // printk("Gio: %02d phut: %02d giay:%02d\n", hours,minutes,seconds);

        k_sleep(K_SECONDS(1)); // Ngủ trong 1 giây trước khi tính toán thời gian lại
    }
}
void create_time_task(){
	k_tid_t thread_id = k_thread_create(&thread_data, thread_stack_area,
									K_THREAD_STACK_SIZEOF(thread_stack_area),
									time_tracking_task, NULL, NULL, NULL,
									PRIORITY, 0, K_NO_WAIT);
}


void print_bits(uint8_t byte) {
    printk("Cac bit trong byte 0x%02X: ", byte);
    for (int i = 7; i >= 0; --i) {
        uint8_t bit_value = (byte >> i) & 0x01;
        printk("[%d] - %d  ",i, bit_value);
    }
    printk("\n");
}
void get_bits_array(char  byte, int bits_array[8]) {
    printk("Giá trị các bit trong byte 0x%02X:",byte);
    for (int i = 7; i >= 0; --i) {
        bits_array[i] = (byte >> i) & 0x01;
        printk(" %d ", bits_array[i]);
    }
    printk("\n");
}

#include <time.h>
#include <stdio.h>

struct tm timeinfo;

void mySheduleExecute(){
    for (uint8_t sch_count = 0; sch_count < mySchedule.totalJob; sch_count++){
       if ((mySchedule.myTimeSetting[sch_count].hour == timeinfo.tm_hour) && (mySchedule.myTimeSetting[sch_count].minute == timeinfo.tm_min) && (timeinfo.tm_sec < 3)){

        printk("hen gio thanh cong: gio %d, %d\n", mySchedule.myTimeSetting[sch_count].hour,mySchedule.myTimeSetting[sch_count].minute );
        // uartVoice_sendSwitchState_3button(1,1,2,1,3,1);
        gpio_pin_set_dt(&GPIO_17, 1);   // blue
        k_sleep(K_SECONDS(2)); // Wait for one second before repeating   
        gpio_pin_set_dt(&GPIO_17, 0);   // blue
        


       }

    }

}



uint64_t get_time(uint64_t time_mesh) {
    uint64_t job_time_1=cronjobCountDown_setting.countDown_setting[0].time_run;
    uint64_t job_time_2=cronjobCountDown_setting.countDown_setting[1].time_run;
    uint64_t current_time;
    int gmt_offset = 7 * 3600;  // Chênh lệch múi giờ GMT+7 (7 giờ * 3600 giây/giờ)
    current_time = k_uptime_get() / 1000 + time_mesh;
    // printk("thoi gian 1: %llu 2: %llu\n", (60*job_time_1)+time_mesh, (60*job_time_2)+time_mesh);
    if(time_mesh>1706083430){
        if(current_time>=((60*job_time_1)+time_mesh)&&(current_time<(60*job_time_1)+time_mesh+2)){
            // uartVoice_sendSwitchState_3button(
            // 1,
            // cronjobCountDown_setting.countDown_setting[0].data_setting.value[0],
            // 2,
            // cronjobCountDown_setting.countDown_setting[0].data_setting.value[1],
            // 3,
            // cronjobCountDown_setting.countDown_setting[0].data_setting.value[2]
            // );
        }
        if(current_time>=((60*job_time_2)+time_mesh)&&(current_time<(60*job_time_2)+time_mesh+2)){
            // uartVoice_sendSwitchState_3button(
            // 1,
            // cronjobCountDown_setting.countDown_setting[1].data_setting.value[0],
            // 2,
            // cronjobCountDown_setting.countDown_setting[1].data_setting.value[1],
            // 3,
            // cronjobCountDown_setting.countDown_setting[1].data_setting.value[2]);
        }
    }

    printk("time stamp %llu\n",current_time );
    
    // Chuyển đổi thời gian hệ thống thành cấu trúc tm chứa thông tin ngày tháng năm
    gmtime_r((time_t*)&current_time, &timeinfo);
    // Thêm chênh lệch múi giờ
    current_time += gmt_offset;
    // Chuyển đổi thời gian đã thêm chênh lệch múi giờ thành cấu trúc tm
    gmtime_r((time_t*)&current_time, &timeinfo);
    // In ra màn hình thông tin ngày tháng năm theo múi giờ GMT+7
    printk("time cronjob (GMT+7): %04d-%02d-%02d %02d:%02d:%02d\n",
        timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
        timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
       

    // if ((timeinfo.tm_hour==mySchedule.myTimeSetting[0].hour)&&(timeinfo.tm_min==mySchedule.myTimeSetting[0].minute&&(timeinfo.tm_sec < 3))){
    //     printk("hen gio thanh cong: gio %d, %d\n", mySchedule.myTimeSetting[0].hour,mySchedule.myTimeSetting[0].minute );
    //     uartVoice_sendSwitchState_3button(1,1,2,1,3,1);
    // }
    mySheduleExecute();

    return current_time;
}
void print_tm(struct tm *timeinfo) {
    printf("Date and time: %04d-%02d-%02d %02d:%02d:%02d\n",
           timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday,
           timeinfo->tm_hour, timeinfo->tm_min, timeinfo->tm_sec);
}
int convert_time(time_t timestamp){
    if ( timestamp <2179731234){
    struct tm *utc_timeinfo = gmtime(&timestamp);
    print_tm(utc_timeinfo);
    }
    else{
        printf("gia tri  time stamp khong dung\n");
        return;
    }
}

// task hengio
#define HEN_GIO_STACK_SIZE 1024
#define HEN_GIO_PRIORITY 4
K_THREAD_STACK_DEFINE(hen_gio_stack_area, HEN_GIO_STACK_SIZE);
static struct k_thread hen_gio_thread_data;
int hen_gio(){
	while (1) {
        get_time(time_mesh_test);
        k_sleep(K_SECONDS(2)); // Wait for one second before repeating         
	}
    return 0;
}
void create_hen_gio_task(void)
{
    k_thread_create(&hen_gio_thread_data, hen_gio_stack_area, K_THREAD_STACK_SIZEOF(hen_gio_stack_area),
                    hen_gio, NULL, NULL, NULL, HEN_GIO_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&hen_gio_thread_data, "Hen_gio");
}



