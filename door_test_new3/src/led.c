#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include "et6034a_soft_i2c.h"
#include "door.h"
#include "led.h"


LedCallBack_Typedef    p_LedCallBack = NULL;
static void LED_CallBack_Init(LedCallBack_Typedef LedCallBack);

static const reg_default_t ET6034A_Reg_Default[] = {
    {ET6034A_RSTCTR,        0x00},
    {ET6034A_RGB_OE,        0x3F},
    {ET6034A_FIXBRIT_LED0,  0x00},
    {ET6034A_FIXBRIT_LED1,  0x00},
    {ET6034A_FIXBRIT_LED2,  0x00},
    {ET6034A_FIXBRIT_LED3,  0x00},
    {ET6034A_FIXBRIT_LED4,  0x00},
    {ET6034A_FIXBRIT_LED5,  0x00},
    {ET6034A_FIXBRIT_LED6,  0x00},
    {ET6034A_FIXBRIT_LED7,  0x00},
    {ET6034A_FIXBRIT_LED8,  0x00},
    {ET6034A_FIXBRIT_LED9,  0x00},
    {ET6034A_FIXBRIT_LED10, 0x00},
    {ET6034A_FIXBRIT_LED11, 0x00},
    {ET6034A_FIXBRIT_LED12, 0x00},
    {ET6034A_FIXBRIT_LED13, 0x00},
    {ET6034A_FIXBRIT_LED14, 0x00},
    {ET6034A_FIXBRIT_LED15, 0x00}
};
void LED_I2c_Enable(void)
{
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_RSTCTR, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_RGB_OE, 0x3F);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED1, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED2, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED3, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED4, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED5, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED6, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED7, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED8, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED9, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED10, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED11, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED12, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED13, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED14, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED15, 0x00);


}
void LED_I2c_Diable(void)
{
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED1, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED2, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED3, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED4, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED5, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED6, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED7, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED8, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED9, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED10, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED11, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED12, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED13, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED14, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED15, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_RGB_OE, 0x00);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_RSTCTR, 0x01);
}
void LED_SleepMode(uint8_t mode)
{
    switch (mode)
    {
    case LED_WAKEUP_FROM_SLEEP_MODE:
        LED_I2c_Enable();
        break;

    case LED_ENTER_SLEEP_MODE:
        LED_I2c_Diable();
        break;
    
    default:
        break;
    }
}

void LED_Register_Config(void)
{
    LED_SleepMode(LED_WAKEUP_FROM_SLEEP_MODE);

    for(uint8_t i = 0; i < REGISTER_NUMBER; i++)
    {
        ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, 
            ET6034A_Reg_Default[i].reg, ET6034A_Reg_Default[i].default_val);

    }

}
void LED_LockLeft_Init(void)
{
    GPIO_LOCKLEFT_Init();
}
bool LED_Handle_Display(uint8_t ET6034AAddress, uint8_t LedNumber, uint8_t Value)
{
    ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + LedNumber, Value);
    ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + LedNumber, Value);
    
    return 1;
}

bool LED_Handle_Display_delay(uint8_t ET6034AAddress, uint8_t LedNumber, uint8_t Value, uint16_t ms)
{
   
    ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + LedNumber, 0);

    k_sleep(K_MSEC(ms));
    ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + LedNumber, 200);

    // k_sleep(K_MSEC(1));
    // LED_Handle_Display_ON_ALL(ET6034A_ADDRESS_1, 1);

    // LED_Handle_Display_ON_pad(ET6034AAddress, ET6034A_FIXBRIT_LED0 + LedNumber , Value );
    return 1;
}



void LED_Handle_Display_OFF_ALL(uint8_t ET6034AAddress, uint8_t LedNumber)
{
     for(uint8_t j=0; j<=LedNumber; j++){
        for(uint8_t i=0; i<=20; i++){
            ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + i, 0);

        }
     }
    
}

void LED_Handle_Display_ON_ALL(uint8_t ET6034AAddress, uint8_t LedNumber)
{
        for(uint8_t i=0; i<=20; i++){
            ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + i, 0x60);
            // k_sleep(K_MSEC(2));
            // ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + i, 0x60);
        } 
}

void LED_Handle_Display_ON_pad(uint8_t ET6034AAddress, uint8_t LedNumber, uint8_t i)
{
            ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + i, 200);
            k_sleep(K_MSEC(1));
            ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + i, 0x60);
}
static void LED_CallBack_Init(LedCallBack_Typedef LedCallBack)
{
     printf("p_LedCallBack- check\n");
    if(LedCallBack != NULL)
    {
        printf("p_LedCallBack !=0\n");
        p_LedCallBack = LedCallBack;
        const uint8_t testStr[] = "D";
        p_LedCallBack(testStr, 1); // Gọi callback với trạng thái 1
    }
}

void LED_DisPlay(uint8_t Led_State, const uint8_t* Str)
{
    switch (Led_State)
    {
    case LED_ON:
        {
            if(p_LedCallBack != 0)
            {
                p_LedCallBack(Str, LED_ON);
            }
            
        }
        break;
    case LED_OFF:
        {
            if(p_LedCallBack != 0)
            {
                p_LedCallBack(Str, LED_OFF);
            }

        }
        break;
    default:
        break;
    }
}
void LED_Init(void)
{
    ET6034A_Soft_I2c_Init();
    LED_Register_Config();
    LED_CallBack_Init(LED_App_Handle_Display);
    // LED_LockLeft_Init();
}

void LED_App_Handle_Display_new(const uint8_t* Str, uint8_t State)
{
    uint8_t LedNumber = 0;
    uint8_t DefaultBrightness = 0;
    printf("led state new %d\n",State );
}
void change_pled(void){
    LED_CallBack_Init(LED_App_Handle_Display_new);
}




void LED_Handle_Display_ON_OFF_delay(uint8_t ET6034AAddress, uint8_t LedNumber, uint8_t ms)
{
     for(uint8_t j=0; j<=LedNumber; j++){
        for(uint8_t i=0; i<=13; i++){
            ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + i, 60);
            
             k_sleep(K_MSEC(ms));
             ET6034A_Soft_I2c_Write_Byte(ET6034AAddress, ET6034A_FIXBRIT_LED0 + i, 0);
            
        }
     }
    
}


    uint8_t ledArray[] = {6, 7, 10, 11, 12, 13, 1, 0, 2, 4};
    uint8_t arraySize = sizeof(ledArray) / sizeof(ledArray[0]);


void LED_On_delay_OFF(uint8_t ms){
        for (uint8_t i = 0; i < arraySize; i++) {
        LED_Handle_Display_ON_delay_OFF(ET6034A_ADDRESS_1, ledArray[i], ms);
    }
    // led_();
    // dimmer_led();
}
void LED_Handle_Display_ON_delay_OFF(uint8_t ET6034AAddress, uint8_t LedNumber, uint8_t ms)
{
        ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + LedNumber, 10);
        k_sleep(K_MSEC(ms));
        ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + LedNumber, 0);

}
void led_1(){
        ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[8], 0);
    k_sleep(K_MSEC(10));
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[8], 60);
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[8], 0);

}
void dimmer_led(){

    
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[9], 255);
    led_1();

}

void led_(){
    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[0], 0);
    k_sleep(K_MSEC(1));
     ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[1], 60);
    //   ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[2], 50);
    //    ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[3], 100);
    //     ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[4], 150);
    //      ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[5], 170);
    //       ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[6], 190);
    //        ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[7], 200);
    //        ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[8], 220);
    //        ET6034A_Soft_I2c_Write_Byte(ET6034A_ADDRESS_1, ET6034A_FIXBRIT_LED0 + ledArray[9], 255);


}


