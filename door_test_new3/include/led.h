#ifndef _LED_H_
#define _LED_H_

#include "door.h"

#define REGISTER_NUMBER 18
#define ET6034A_NUMBER   2  
#define ALL_LED		    "1234567890*#$!@()"
// #define WOODEN_DOOR_LOCK
#define ALUMINUM_DOOR_LOCK

enum{
  ET6034A_ADDRESS_0 = 0x4E,
  ET6034A_ADDRESS_1 = 0x46,
  ET6034A_ADDRESS_2 = 0x4A,
  ET6034A_ADDRESS_3 = 0x4C
};

enum{

    ET6034A_RSTCTR          = 0x00,
    ET6034A_RGB_OE          = 0x01,
    ET6034A_FIXBRIT_LED0    = 0x02,
    ET6034A_FIXBRIT_LED1    = 0x03,
    ET6034A_FIXBRIT_LED2    = 0x04,
    ET6034A_FIXBRIT_LED3    = 0x05,
    ET6034A_FIXBRIT_LED4    = 0x06,
    ET6034A_FIXBRIT_LED5    = 0x07,
    ET6034A_FIXBRIT_LED6    = 0x08,
    ET6034A_FIXBRIT_LED7    = 0x09,
    ET6034A_FIXBRIT_LED8    = 0x0C,
    ET6034A_FIXBRIT_LED9    = 0x0D,
    ET6034A_FIXBRIT_LED10   = 0x0E,
    ET6034A_FIXBRIT_LED11   = 0x0F,
    ET6034A_FIXBRIT_LED12   = 0x10,
    ET6034A_FIXBRIT_LED13   = 0x11,
    ET6034A_FIXBRIT_LED14   = 0x12,
    ET6034A_FIXBRIT_LED15   = 0x13
};

enum{
    LED_ON = 0,
    LED_OFF = 1,
    LED_UNKNOWN = 2
};

enum{
    LED_RED_LOCKLEFT = 0,
    LED_BLUE_LOCKLEFT = 1
};

enum{
  LED_Global_On = 0x3C,
  LED_Global_Off = 0x3D
};

enum
{
    LED_WAKEUP_FROM_SLEEP_MODE = 0,
    LED_ENTER_SLEEP_MODE = 1
};

typedef struct reg_default_t
{
    uint8_t reg;
    uint8_t default_val;
}reg_default_t;

typedef void (*LedCallBack_Typedef)(const uint8_t* Str, uint8_t State);


void LED_Register_Config(void);
void LED_Init(void);
void LED_LockLeft_Init(void);
void LED_LockLeft_DeInit(void);
void LED_LockLeft_ReInit(void);
void LED_DisPlay(uint8_t Led_State, const uint8_t* Str);
void LED_LockLeft_Display(uint8_t Mode, uint8_t State);
bool LED_Handle_Display(uint8_t ET6034AAddress, uint8_t LedNumber, uint8_t Value);
void LED_Handle_Display_OFF_ALL(uint8_t ET6034AAddress, uint8_t LedNumber);
bool LED_Handle_Display_delay(uint8_t ET6034AAddress, uint8_t LedNumber, uint8_t Value, uint16_t ms);
void LED_Handle_Display_ON_ALL(uint8_t ET6034AAddress, uint8_t LedNumber);
void LED_Handle_Display_ON_OFF_delay(uint8_t ET6034AAddress, uint8_t LedNumber, uint8_t ms);
void LED_I2c_Enable(void);
void LED_I2c_Diable(void);
void LED_SleepMode(uint8_t mode);
void LED_On_delay_OFF(uint8_t ms);


#endif /*_LED_H_*/