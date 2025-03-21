/*
 * Copyright (c) 2021 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

/**
 * @file
 * @brief Model handler
 */

#ifndef MODEL_GPIO_DOOR_H__
#define MODEL_GPIO_DOOR_H__

#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include "et6034a_soft_i2c.h"




#ifdef __cplusplus
extern "C" {
#endif

#define _delayus(time) k_busy_wait(time)
#define delayus(time) k_busy_wait(time)
#define delay_us(time) k_busy_wait(time)

#define LF        0x0A //New Line
#define CR        0x0D //Carriage  return
#define SP        0x20 //Space
#define I2C_DELAY_TIME 1

#define Sensitivity1  0x02 //ch2,ch1
#define Sensitivity2  0x03 //ch4,ch3
#define Sensitivity3  0x04 //ch6,ch5
#define Sensitivity4  0x05 //ch8,ch7
#define Sensitivity5  0x22 //ch10,ch9
#define Sensitivity6  0x23 //ch12,ch11
#define CTRL1     0x08  
#define CTRL2     0x09
#define Ref_rst1		0x0A
#define Ref_rst2		0x0B
#define Ch_Hold1      	0x0C //Touch Key Channel Enable = 0x00
#define Ch_Hold2      	0x0D //Touch Key Channel Enable = 0x00
#define Cal_Hold1     	0x0E //Calibration Enable = 0x00
#define Cal_Hold2     	0x0F //Calibration Enable = 0x00

#define OUTPUT_REG1   0x10 //cs1~cs4 output
#define OUTPUT_REG2   0x12 //cs5~cs8 output
#define OUTPUT_REG3   0x13 //cs9~cs12 output
#define Lock_mask	  0x3B //Lock Mask
#define Force_en	  0x41 //Lock Mask

// =============== TSM12S I2C Chip ID ================================================
#define TSM12S_SLAVE_GND  0x68 //7bit address: 8bit address 0xD0>>1 //Chip_ID Pin = GND
#define TSM12S_SLAVE_VDD  0x78 //7bit address: 8bit address 0xF0>>1 //Chip_ID Pin = VDD


#define I2C0_NODE DT_NODELABEL(mysensor)
static const struct i2c_dt_spec dev_i2c = I2C_DT_SPEC_GET(I2C0_NODE);

#define I2C0_NODE_2 DT_NODELABEL(mysensor_2)
static const struct i2c_dt_spec dev_i2c_2 = I2C_DT_SPEC_GET(I2C0_NODE_2);


extern struct gpio_dt_spec SDA_04;
extern struct gpio_dt_spec SCL_05;

extern struct gpio_dt_spec SDA0_08;
extern struct gpio_dt_spec SCL1_08;




// struct gpio_dt_spec gpio15 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led2), gpios,
// {0});
// struct gpio_dt_spec gpio16 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led3), gpios,
// {0});

void KEYPAD_Write_Byte(uint8_t reg_add, uint8_t value);



#ifdef __cplusplus
}
#endif

#endif /* MODEL_GPIO_DOOR__ */



