#include <zephyr/kernel.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/device.h>
#include <string.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/fs/nvs.h>
#include "52840_nvs.h"


#include "52840_SMT_Protocol.h"
extern schedule_t mySchedule;
extern schedule_t myCronjob;
void init_label();


//timer
// #include <cmsis_os2.h>
// #include <time.h>
// #include <stdio.h>
// struct tm timeinfo;
// uint64_t get_time( uint64_t time_mesh){
// uint64_t current_time;
//     current_time = k_uptime_get() / 1000 + time_mesh; // Lấy thời gian hệ thống tính bằng giây
//     // Chuyển đổi thời gian hệ thống thành cấu trúc tm chứa thông tin ngày tháng năm
//     gmtime_r((time_t*)&current_time, &timeinfo);
//     printk("current time%d\n",current_time );
//     // In ra màn hình thông tin ngày tháng năm
//     printf("Current date and time: %04d-%02d-%02d %02d:%02d:%02d\n",
//     timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
//     timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
//     return current_time;
// }
// void print_tm(struct tm *timeinfo) {
//     printf("Date and time: %04d-%02d-%02d %02d:%02d:%02d\n",
//            timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday,
//            timeinfo->tm_hour, timeinfo->tm_min, timeinfo->tm_sec);
// }
// int convert_time(time_t timestamp){
//     if ( timestamp <2179731234){
//     struct tm *utc_timeinfo = gmtime(&timestamp);
//     print_tm(utc_timeinfo);
//     }
//     else{
//         printf("gia tri  time stamp khong dung\n");
//         return;
//     }
// }


// uint64_t time_mesh_test = 121231312;



// int hen_gio_realtime() {
//     while (1)
//     {
//         // convert_time(1679731234);
//         get_time(time_mesh_test);
//         k_sleep(K_SECONDS(5)); // Wait for one second before repeating
//     }
//     return 0;
// }


// task hengio
// #define HEN_GIO_STACK_SIZE 1024
// #define HEN_GIO_PRIORITY 4
// K_THREAD_STACK_DEFINE(hen_gio_stack_area, HEN_GIO_STACK_SIZE);
// static struct k_thread hen_gio_thread_data;
// int hen_gio(){

// 	while (1) {
//         // convert_time(1679731234);
//         get_time(time_mesh_test);
//         k_sleep(K_SECONDS(5)); // Wait for one second before repeating         
		
// 	}
//     return 0;
// }
// void create_hen_gio_task(void)
// {
//     printk("9. henn gio\n");
//     k_thread_create(&hen_gio_thread_data, hen_gio_stack_area, K_THREAD_STACK_SIZEOF(hen_gio_stack_area),
//                     hen_gio, NULL, NULL, NULL, HEN_GIO_PRIORITY, 0, K_NO_WAIT);
//     k_thread_name_set(&hen_gio_thread_data, "Hen_gio");
// }



uint8_t nvs_val=0;
uint8_t rc=0;
struct nvs_data data;
struct nvs_data_state data_state;
struct nvs_data_group data_group[10];
struct nvs_data_label data_label[3];



struct nvs_fs fs;
struct flash_pages_info info;
#define SERIAL "aaa&data"
void init_nvs(void) {

     
    fs.flash_device = NVS_PARTITION_DEVICE;
    if (!device_is_ready(fs.flash_device)) {
        printf("Flash device %s is not ready\n", fs.flash_device->name);
        return;
    }
    fs.offset = 0xf8000;
    rc = flash_get_page_info_by_offs(fs.flash_device, fs.offset, &info);
    if (rc) {        
        printf("Unable to get page info\n");
        return;
    }
    fs.sector_size = info.size;
    fs.sector_count = 3U;
    rc = nvs_mount(&fs);
    if (rc) {
        printf("Flash Init failed\n");
        return;
    }


    nvs_val = nvs_read(&fs, NVS_ID, &data, sizeof(data));
    read_data_state();
    // init_label();
    read_data_label();
    read_data_group();
    read_data_myCronjob();
    // check_ota_success();

    extern uint16_t adrr_gw;
    adrr_gw = data.GW_ADDR;
    printk("Dia chi GW: 0x%04X\n", adrr_gw);
}

bool read_data(){
    nvs_read(&fs, NVS_ID, &data, sizeof(data));
    return 1;

}

bool free_data(){
    nvs_calc_free_space(&fs);
    return 1;
}
void delete_data(){
    nvs_delete(&fs, NVS_ID);

}
bool write_data(){
    
    int bytes_written = nvs_write(&fs, NVS_ID, &data, sizeof(data));
    if ((bytes_written == sizeof(data))||(bytes_written>0)) {
        
        printk("ButtonValue[%d-%d-%d]\n", data.led_1 ,data.led_2,data.led_3);
        printk("Data written to NVS successfully.%d\n", bytes_written);
        return 1;
        
    } else {
        printk("Failed to write data to NVS.\n");
        
        return 0;
    }
}

bool write_data_led_1(){
    
    int bytes_written = nvs_write(&fs, NVS_ID, &data.led_1, sizeof(data.led_1));
    if ((bytes_written == sizeof(data.led_1))||(bytes_written>0)) {
        printk("LED 1 NVS.%d\n", data.led_1);

        return 1;
        
    } else {
        printk("gia tri trung NVS.\n");
   
        
        return 0;
    }
}
bool write_data_led_2(){
    
    int bytes_written = nvs_write(&fs, NVS_ID, &data.led_2, sizeof(data.led_2));
    if ((bytes_written == sizeof(data.led_2))||(bytes_written>0)) {
        printk("LED 2 NVS.%d\n", data.led_2);

        return 1;
        
    } else {
        printk("gia tri trung NVS.\n");
        // sys_reboot(0);
        
        return 0;
    }
}
bool write_data_led_3(){
    
    int bytes_written = nvs_write(&fs, NVS_ID, &data.led_3, sizeof(data.led_3));
    if ((bytes_written == sizeof(data.led_3))||(bytes_written>0)) {
        printk("LED 3 NVS.%d\n", data.led_3);
        return 1;
        
    } else {
        printk("gia tri trung NVS.\n");
        // sys_reboot(0);
        
        return 0;
    }
}



 bool delete_nvs(){
    int result = nvs_clear(&fs); // Gọi hàm xóa NVS
    if (result == 0) {
        printk("NVS cleared successfully\n");
        return 1;
    } else {
        printk("Failed to clear NVS\n");
    }
    return 0;
 }


bool write_data_state(){
    
    int bytes_written = nvs_write(&fs, NVS_ID_state, &data_state.state_mode, sizeof(data_state.state_mode));
    if ((bytes_written == sizeof(data_state.state_mode))||(bytes_written>0)) {
        printk("state mode %d.\n",data_state.state_mode );
        return 1;
    } else {
        printk("gia tri trung NVS.\n");
          
        return 0;
    }
}
bool read_data_state(){
    nvs_read(&fs, NVS_ID_state, &data_state, sizeof(data_state));
    return 1;

}


bool write_data_data_label(){
        int bytes_written = nvs_write(&fs, NVS_ID_label, &data_label, sizeof(data_label));
    if ((bytes_written == sizeof(data_label))||(bytes_written>0)) {
        // printk("data_label %d.\n",data_label );
        return 1;
    } else {
        printk(" fail data_label NVS.\n");
          
        return 0;
    }
}


bool write_data_data_group(){
        int bytes_written = nvs_write(&fs, NVS_ID_group, &data_group, sizeof(data_group));
    if ((bytes_written == sizeof(data_group))||(bytes_written>0)) {
        // printk("data_group %d.\n",data_group );
        return 1;
    } else {
        printk(" fail data_group NVS.\n");
          
        return 0;
    }
}
bool read_data_group(){
         nvs_read(&fs, NVS_ID_group, &data_group, sizeof(data_group));
    return 1;

}
bool write_data_data_label_id(uint8_t id){
        int bytes_written = nvs_write(&fs, NVS_ID_label, &data_label[id], sizeof(data_label[id]));
    if ((bytes_written == sizeof(data_label[id]))||(bytes_written>0)) {
        // printk("data_label %d.\n",data_label[id] );
        return 1;
    } else {
        printk(" fail data_label NVS.\n");
           
        return 0;
    }
}
bool read_data_label(){
         nvs_read(&fs, NVS_ID_label, &data_label, sizeof(data_label));
    return 1;

}

bool write_data_myCronjob(){
    int bytes_written = nvs_write(&fs, NVS_ID_cronjob, &myCronjob, sizeof(myCronjob));
    if ((bytes_written == sizeof(myCronjob))||(bytes_written>0)) {
        
        printk("Data cronjob written to NVS successfully.%d\n", bytes_written);
        return 1;
    } else {
        printk("gia tri trung cronjob NVS.\n");
        // sys_reboot(0);
        return 0;
    }
}
bool read_data_myCronjob(){
        nvs_read(&fs, NVS_ID_cronjob, &myCronjob, sizeof(myCronjob));
    return 1;
}
void delete_data_myCronjob(){
    nvs_delete(&fs, NVS_ID_cronjob);
}

void init_label(){
    for (int i =0; i <=2; i++){
        data_label[i].state_label_on=3;
        data_label[i].state_label_off=4;

    }
}



bool delete_data_data_group(){

    memset(data_group, 0, sizeof(data_group));
        int bytes_written = nvs_write(&fs, NVS_ID_group, &data_group, sizeof(data_group));
    if ((bytes_written == sizeof(data_group))||(bytes_written>0)) {
        // printk("data_group %d.\n",data_group );
        return 1;
    } else {
        printk(" fail data_group NVS.\n");
          
        return 0;
    }
}

void delete_data_group(){
    nvs_delete(&fs, NVS_ID_group);

}