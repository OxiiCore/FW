#ifndef _52840_TIMER_H_
#define _52832_TIMER_H_

#ifdef __cplusplus
extern "C" {
#endif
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

// extern uint16_t src_adr;
void print_bits(uint8_t byte);
void create_time_task();
void timer_Tan();
void create_hen_gio_task(void);
#ifdef __cplusplus
}
#endif

#endif /* _52832_TIMER_H_ */
