#ifndef _52833_NVS_H_
#define _52833_NVS_H_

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



typedef enum
{
    VOICE_MAP_ID_CHUC_NGU_NGON = 1,
    VOICE_MAP_ID_CHAO_BUOI_SANG = 2,
    VOICE_MAP_ID_BAT_DEN = 3,
    VOICE_MAP_ID_TAT_DEN = 4,
    VOICE_MAP_ID_BAT_TIVI = 5,
    VOICE_MAP_ID_TAT_TIVI = 6,
    VOICE_MAP_ID_BAT_DIEU_HOA = 7,
    VOICE_MAP_ID_TAT_DIEU_HOA = 8,
    VOICE_MAP_ID_BAT_QUAT = 11,
    VOICE_MAP_ID_TAT_QUAT = 12,
    VOICE_MAP_ID_BAT_NONG_LANH = 13,
    VOICE_MAP_ID_TAT_NONG_LANH = 14,
    VOICE_MAP_ID_TANG_AM_LUONG = 19,
    VOICE_MAP_ID_GIAM_AM_LUONG = 20,
    VOICE_MAP_ID_BAT_TIENG = 21,
    VOICE_MAP_ID_TAT_TIENG = 22,
    VOICE_MAP_ID_TANG_NHIET_DO = 23,
    VOICE_MAP_ID_GIAM_NHIET_DO = 24,
} voice_cmd_id;

struct nvs_data {
    bool mesh_app;
    uint8_t mesh;
    uint8_t mesh_RS;
    uint8_t mesh_init;
    uint8_t ble;
    uint8_t led_0;
    uint8_t led_1;
    uint8_t led_2;
    uint8_t led_3;
    uint8_t button_0;
    uint8_t send_data_led;
    bool bool_reset_new;
	bool bool_reset;
	bool bool_app;
    bool comand;
    bool time_BH_nvs;
    uint16_t BH_nvs;
    uint16_t FW_nvs;
    uint16_t GW_ADDR;
    bool Child_look;
    char my_serial[];
    
};

struct nvs_data_state {
    uint8_t state_mode;
};

struct nvs_data_group {
    uint8_t lid[4];
    uint16_t group;
};

struct nvs_data_label {
    uint8_t state_label_on;
    uint8_t state_label_off;
};



extern struct nvs_fs fs;
extern struct flash_pages_info info;
extern struct nvs_data data;
extern struct nvs_data_state data_state;
extern struct nvs_data_group data_group[10];
extern struct nvs_data_label data_label[3];

#define NVS_PARTITION           storage_partition
#define NVS_PARTITION_DEVICE    FIXED_PARTITION_DEVICE(NVS_PARTITION)
#define NVS_PARTITION_OFFSET    FIXED_PARTITION_OFFSET(NVS_PARTITION)
#define NVS_ID                  1
#define NVS_ID_timer            2
#define NVS_ID_cronjob          3
#define NVS_ID_state            4
#define NVS_ID_label            5
#define NVS_ID_group            6



#define FW_VER 2074
#define HW_VER 4
#define COMMON_VER 3074
#define STATUS_BUTTON 0
#define LOOCK_CHILD 0
#define STATE_MODE 1
#define NUMBER_BTN_1 1
#define NUMBER_BTN_2 2
#define NUMBER_BTN_3 7
#define NUMBER_BTN_4 4

#define MODEL_V1 1
#define MODEL_V2 2
#define MODEL_V3 3
#define MODEL_CN1 4
#define MODEL_CN2 5
#define MODEL_CN3 6

bool read_data_label();
bool read_data_state();
bool write_data_data_label();
bool write_data_myCronjob();
bool read_data_myCronjob();
void delete_data_myCronjob();

bool write_data_data_group();
bool read_data_group();

bool write_data();
bool write_data_state();
void init_nvs(void);
void delete_data_group();

#ifdef __cplusplus  
}
#endif

#endif /* _52833_NVS_H_ */
