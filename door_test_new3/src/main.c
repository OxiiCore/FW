/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include "door.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <zephyr/pm/pm.h>
#include <zephyr/pm/device.h>
#include <zephyr/pm/policy.h>
#include <soc.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/pm/device.h>
#include <zephyr/sys/poweroff.h>
#include <zephyr/sys/util.h>
#include <hal/nrf_gpio.h>
// #include <zephyr\include\zephyr\pm\state.h>
// #include <nrfx_example.h>
#include <nrfx_timer.h>
#include <hal/nrf_power.h>



extern bool motor;
void main(void)
{
    const struct device *const cons = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
    uint8_t count_leed;
    Main_init();
    setup_workqueue();
    LED_Handle_Display_OFF_ALL(ET6034A_ADDRESS_1, 1);
    FINGERPRINT_DisPlay(NoColor);
    logInfor_data_pass_word(); 
    uint8_t emtty = check_logInfor_data_pass_is_00();
    printk("check emtty %d\n", emtty);
    process_main();
    while(1){
        count_leed++;
        check_flag();
        printf("PAsss -- %d \n",count_leed );
        FINGERPRINT_EnterSleepMode(0);
        k_sleep(K_MSEC(2000));
        if(motor){

        }else {
        GPIO_MORTOR_OFF();
        pm_device_action_run(cons, 	PM_DEVICE_ACTION_SUSPEND);
        sys_poweroff();
        printf(" Fail: seep mode \n");
         }
        // pm_state_force(0u, &(struct pm_state_info){PM_STATE_SOFT_OFF, 0, 0});
        // printf("ERROR: System off fail\n");
    }
}
//*-0, 1-6, 3-10, 4-4, 0-1,2-7, #-13,, 7-2, 6-11, 5-5, 9-12, 8- 3
// 2,5,6,8,0,#
