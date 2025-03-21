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


struct nvs_data {
    uint8_t mesh;
    uint8_t ble;
    uint8_t led_0;
    uint8_t button_0;
	bool bool_reset;
	bool bool_app;
    bool comand;
    bool time_BH_nvs;
    uint16_t BH_nvs;
    char my_serial[];
};
extern struct nvs_fs fs;
extern struct flash_pages_info info;
extern struct nvs_data data;

#define NVS_PARTITION           storage_partition
#define NVS_PARTITION_DEVICE    FIXED_PARTITION_DEVICE(NVS_PARTITION)
#define NVS_PARTITION_OFFSET    FIXED_PARTITION_OFFSET(NVS_PARTITION)
#define NVS_ID                  1
#define NVS_ID_timer            2



#ifdef __cplusplus
}
#endif

#endif /* _52833_NVS_H_ */
