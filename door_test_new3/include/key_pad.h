

#ifndef KEYPAD_H
#define KEYPAD_H

#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include "et6034a_soft_i2c.h"


#define KEYPAD_ADDR 0xD0

#define I2C_SUCCESS   0x01
#define I2C_FAIL      0x00

#define TSM12_ID_SEL_GND_ADDR     0xD0
#define TSM12_ID_SEL_VCC_ADDR     0xF0
 
#define I2C_SLAVE_ADDRESS7        TSM12_ID_SEL_GND_ADDR

// TSM12 Register Definition

#define TSM12_SENSITIVITY_1       0x02
#define TSM12_SENSITIVITY_2       0x03
#define TSM12_SENSITIVITY_3       0x04
#define TSM12_SENSITIVITY_4       0x05
#define TSM12_SENSITIVITY_5       0x06
#define TSM12_SENSITIVITY_6       0x07

#define TSM12_CTRL1               0x08
#define TSM12_CTRL2               0x09

#define TSM12_REF_RST_1           0x0A
#define TSM12_REF_RST_2           0x0B

#define TSM12_CH_HOLD_1           0x0C
#define TSM12_CH_HOLD_2           0x0D

#define TSM12_CAL_HOLD_1          0x0E
#define TSM12_CAL_HOLD_2          0x0F

// #define TSM12_OUTPUT_1            0x10
// #define TSM12_OUTPUT_2            0x11
// #define TSM12_OUTPUT_3            0x12

#define TSM12_OUTPUT_1            0x10
#define TSM12_OUTPUT_2            0x12
#define TSM12_OUTPUT_3            0x13

// Defaul Value 
#define TSM12_SENSITIVITY_HIGH 0x00
#define TSM12_SENSITIVITY_DEFAULT 0x44
#define TSM12_SENSITIVITY_LOW 0xEE

#define TSM12_7BIT_GND_ADDR    0xD0
#define TSM12_7BIT_VDD_ADDR    0xF0

#define TSM12_WR   0xD0
#define TSM12_RD   0xD1

#define TOUCH_PAD_NUMBER    12

#define TSM12_Timeout 150

#define TSM12_WR   0xD0
#define TSM12_RD   0xD1
#define I2C_ACK         0xFF
#define I2C_NACK        0x00


#define BUTTTON_0       0x30
#define BUTTTON_1       0x31
#define BUTTTON_2       0x32
#define BUTTTON_3       0x33
#define BUTTTON_4       0x34    
#define BUTTTON_5       0x35
#define BUTTTON_6       0x36
#define BUTTTON_7       0x37
#define BUTTTON_8       0x38
#define BUTTTON_9       0x39
#define BUTTTON_STAR    0x2A
#define BUTTTON_Hash    0x23

#define BUTTTON_SET_0       1
#define BUTTTON_SET_1       1
#define BUTTTON_SET_2       1
#define BUTTTON_SET_3       1
#define BUTTTON_SET_4       1    
#define BUTTTON_SET_5       1
#define BUTTTON_SET_6       1
#define BUTTTON_SET_7       1
#define BUTTTON_SET_8       1
#define BUTTTON_SET_9       1
#define BUTTTON_SET_STAR    1
#define BUTTTON__SET_Hash   1


struct data_button {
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
    bool btn_star;
    bool btn_hash;
    // bool btn_0;
    // bool btn_0;
    // bool btn_0;
};

extern uint8_t number_led;
#define MAX_PASS_LENGTH_pass 10
extern struct data_button data_btn;
extern char user_pass[MAX_PASS_LENGTH_pass + 1];
extern uint8_t pass_index;
extern char *button_led;
extern uint8_t number_led;

enum
{
    KEYPAD_TIMEOUT = 0,
    KEYPAD_BACK = 1,
    KEYPAD_NEXT = 2
};

enum
{
    KEYPAD_WAKEUP_FROM_SLEEP_MODE = 1,
    KEYPAD_ENTER_SLEEP_MODE = 2,
};



// task check KEYPAD_touch
typedef void (*Keypad_Exti_CallBack_Typedef)(void);
typedef void (*Keypad_CallBack_Typedef)(uint8_t);
typedef void (*Keypad_App_CallBack_Typedef)(void);
void KEYPAD_Exti_CallBack_Init(Keypad_Exti_CallBack_Typedef Keypad_Exti_CallBack);
void KEYPAD_CallBack_Init(Keypad_CallBack_Typedef Keypad_CallBack);
void KEYPAD_App_CallBack_Init(Keypad_App_CallBack_Typedef Keypad_App_CallBack);

void KEYPAD_Register_Config(void);
uint8_t KEYPAD_Task_Manager(void);
uint8_t KEYPAD_Read_Byte(uint8_t address);
uint8_t KEYPAD_Key_Pad_Scan_Again(void);
void create_task_KEYPAD_Task_Manager(void);
void KEYPAD_SleepMode(uint8_t mode);
void MAP_Key_to_Led(uint8_t button);
uint8_t KEYPAD_Task_Manager(void);
#endif // KEYPAD_H
