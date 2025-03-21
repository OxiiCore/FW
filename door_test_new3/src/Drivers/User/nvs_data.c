#include <zephyr/kernel.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/device.h>
#include <string.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/fs/nvs.h>
#include "door.h"


uint8_t rc=0;
struct nvs_fs fs;
struct flash_pages_info info;

struct nvs_data data;

struct nvs_data data_new;

struct nvs_data_user data_user;

struct nvs_data_pass_word data_pass_word[100];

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

    nvs_read(&fs, NVS_ID, &data, sizeof(data));
    read_data_pass_word();
}

bool read_data(){
    nvs_read(&fs, NVS_ID, &data, sizeof(data));
    return 1;
}

void delete_data(){
    nvs_delete(&fs, NVS_ID);
}

bool write_data(){
    int bytes_written = nvs_write(&fs, NVS_ID, &data, sizeof(data));
    if ((bytes_written == sizeof(data))||(bytes_written>0)) {
        printk("Data written to NVS successfully.%d\n", bytes_written);
        return 1;
    } else {
        printk("Failed to write data to NVS.\n");
        return 0;
    }
}




void delete_data_pass_word(){
    nvs_delete(&fs, NVS_ID_PASS_WORD);

}

bool read_data_pass_word(){
         nvs_read(&fs, NVS_ID_PASS_WORD, &data_pass_word, sizeof(data_pass_word));
    return 1;
}
bool write_data_pass_word(){
        int bytes_written = nvs_write(&fs, NVS_ID_PASS_WORD, &data_pass_word, sizeof(data_pass_word));
    if ((bytes_written == sizeof(data_pass_word))||(bytes_written>0)) {
        printk("save data  pass.\n" );
        return 1;
    } else {
        printk(" Fail data_pass_word NVS.\n");
          
        return 0;
    }
}


uint8_t check_logInfor_data_pass_is_00()
{
    for (uint8_t i = 1; i < data_pass_word[0].total_user; i++)
    {
        if(data_pass_word[i].pass_user==0){
            printk(" Id = 0: %d      i - %d \n",i,data_pass_word[i].ID_pass_user);
            return i;
        }
    }
    return ;
}
void logInfor_data_pass_word()
{
    printk(" new total user: %d - %d\n", data_pass_word[0].total_user, data_pass_word[1].Ad_1_user_0);
    // for (uint8_t i = 0; i <= 20; i++){
    //     // printk(" table user - %d\n", data_pass_word[i].ID_pass_user);
        
    // }
    for (uint8_t i = 0; i <= data_pass_word[0].total_user; i++)
    {
        printk(" Id: %d, State: 0x%llx, -  ad %d\n", i, data_pass_word[i].pass_user, data_pass_word[i].Ad_1_user_0);
    }
}

uint8_t total_users = 0; // Số lượng người dùng hiện tại
uint16_t pass_user = 0;
uint16_t count_id_save=0;
uint8_t add_user(uint8_t id, uint8_t password, uint8_t count_id) {
    data_pass_word[total_users].ID_pass_user = total_users;
    data_pass_word[total_users].pass_user = pass_user;
    printf("pass_user: 0x%04X\n", pass_user);
    printf("id pass_word 0x%04X - %d\n", data_pass_word[total_users].pass_user,data_pass_word[total_users].ID_pass_user);
    if(total_users%2!=0){
        write_data_pass_word();
        logInfor_data_pass_word();
    }
    total_users++; // Tăng số lượng người dùng

    return 0; // Thêm thành công
}



uint8_t add_user_uint64(uint64_t pass_u,  uint8_t count_id) {
    uint8_t ID_emtty= check_logInfor_data_pass_is_00(); 
    printf("ad id -  %d\n" , ID_emtty);
    if(ID_emtty>0&&data_pass_word[ID_emtty].pass_user==00){
        printf("old id -\n");
        data_pass_word[ID_emtty].ID_pass_user=ID_emtty;
        data_pass_word[ID_emtty].pass_user = pass_u;
        data_pass_word[data_pass_word[0].total_user].Ad_1_user_0=count_id;
        logInfor_data_pass_word();
    }else{
        data_pass_word[0].total_user++;
        data_pass_word[data_pass_word[0].total_user].ID_pass_user =  data_pass_word[0].total_user;
        data_pass_word[data_pass_word[0].total_user].pass_user = pass_u;
        data_pass_word[data_pass_word[0].total_user].Ad_1_user_0=count_id;
        printf("add id pass_word - %d - AD %d\n", data_pass_word[0].total_user, data_pass_word[data_pass_word[0].total_user].Ad_1_user_0);
        write_data_pass_word();
        logInfor_data_pass_word();
        
    }
    return 0; // Thêm thành công
}
extern bool Setting_mode;

void check_password_ON_OFF(uint64_t passs, bool setting_mode)
{
    for (uint8_t i = 0; i < 10; i++)
    {
        printk(" Id - : %d, State: 0x%08x,\n", i, data_pass_word[i].pass_user);
        if(data_pass_word[i].pass_user ==passs){
            printf(" pass trung ID %d - s_mode %d\n",data_pass_word[i].ID_pass_user,data_pass_word[i].Ad_1_user_0 );
            if(data_pass_word[i].Ad_1_user_0==1){
                Setting_mode=true;
            }
      
            Motor_ON();
        }
    }
} 

bool delete_data__ID(uint8_t ID_clear){

    memset(&data_pass_word[ID_clear], 0, sizeof(struct nvs_data_pass_word));


    int bytes_written = nvs_write(&fs, NVS_ID_PASS_WORD, &data_pass_word, sizeof(data_pass_word));

    if ((bytes_written == sizeof(data_pass_word))||(bytes_written>0)) {
        printk("data_id .\n" );
        return 1;
    } else {
        printk(" fail data_id NVS.\n");
          
        return 0;
    }
}