
#ifndef _NVS_DATA_H_
#define _NVS_DATA_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdio.h>
#include <stdbool.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/device.h>
#include <string.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/fs/nvs.h>
#include "door.h"

#define NVS_PARTITION           storage_partition
#define NVS_PARTITION_DEVICE    FIXED_PARTITION_DEVICE(NVS_PARTITION)
#define NVS_PARTITION_OFFSET    FIXED_PARTITION_OFFSET(NVS_PARTITION)
#define NVS_ID                          1
#define NVS_ID_USER                     2
#define NVS_ID_PASS_WORD                    3


#define MAX_PASS_LENGTH 10  // Độ dài mật khẩu tối đa
#define CORRECT_PASS "1234#"
#define CORRECT_PASS_Admin_level_1 "1234"
#define CORRECT_PASS_Admin "121"
#define CORRECT_PASS_User "122"
#define CORRECT_PASS_0 "0#"
#define CORRECT_PASS_clear_22 "22"
#define CORRECT_PASS_clear_25 "25"
struct nvs_data {
    uint8_t count_ID;
    uint8_t ID_user;
    bool btn_hash;
    bool btn_star;
    bool btn_0;
    bool btn_1;
    bool btn_2;
    bool btn_3;
    bool btn_4;
    bool btn_5;
    bool btn_6;
    bool btn_7;
    bool btn_8;
    bool btn_9;
    char my_pass[6];
};


struct nvs_data_user {
    bool mesh_app;
    uint8_t count_ID;

};

struct nvs_data_finger{
    uint8_t ID;
    uint8_t type;
    char common[20];

};


struct nvs_data_pass_word {
    uint64_t pass_user;
    uint8_t ID_pass_user;
    uint8_t total_user;
    uint8_t Ad_1_user_0;

     uint8_t ID_AD_USER;
};


extern struct nvs_data data;
extern struct nvs_data_user data_user;
extern struct nvs_data_finger data_finger;
extern struct nvs_data_pass_word data_pass_word[100];


void init_nvs(void);
bool write_data();
bool read_data();




void delete_data_pass_word();
bool read_data_pass_word();
bool write_data_pass_word();

void logInfor_data_pass_word();
uint8_t add_user(uint8_t id, uint8_t password, uint8_t count_id);

uint8_t add_user_uint64(uint64_t pass_u,  uint8_t count_id);
void check_password_ON_OFF(uint64_t passs, bool setting_mode);
bool delete_data__ID(uint8_t ID_clear);
uint8_t check_logInfor_data_pass_is_00();

#ifdef __cplusplus  
}
#endif

#endif /* _NVS_DATA_H_ */