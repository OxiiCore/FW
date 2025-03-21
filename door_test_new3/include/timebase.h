#ifndef _TIME_BASE_H_
#define _TIME_BASE_H_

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
extern bool delay_100ms;
extern bool delay_1000ms;
// extern struct device *const cons;
void Timer_base();
void delay_ms_time_base(uint32_t delay_time);
void delay_ms_task(uint8_t ms);
void create_reboot_task();
void main_timer_count(void);






#ifdef __cplusplus
}
#endif

#endif /* _TIME_BASE_H_ */