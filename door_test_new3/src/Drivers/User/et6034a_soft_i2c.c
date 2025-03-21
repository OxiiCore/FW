#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include "gpio_door.h"
#include "et6034a_soft_i2c.h"


void ET6034A_I2c_Out(){
        if (!device_is_ready(SDA0_08.port)) {
        printf("Error: SDA0_08 GPIO device is not ready\n");
        return;
    }
    gpio_pin_configure_dt(&SDA0_08, GPIO_OUTPUT_HIGH);


    if (!device_is_ready(SCL1_08.port)) {
        printf("Error: SCL1_08 GPIO device is not ready\n");
        return;
    }
    gpio_pin_configure_dt(&SCL1_08, GPIO_OUTPUT_HIGH);
}





void ET6034A_I2C_ReInit(){

}

void ET6034A_I2C_SDA_HIGH(){
    gpio_pin_set_dt(&SDA0_08,1);
}
void ET6034A_I2C_SDA_LOW(){
    gpio_pin_set_dt(&SDA0_08,0);
}
void ET6034A_I2C_SCL_LOW(){
    gpio_pin_set_dt(&SCL1_08,0);
}
void ET6034A_I2C_SCL_HIGH(){
    gpio_pin_set_dt(&SCL1_08,1);
}


void ET6034A_I2c_Clk(void)
{
    ET6034A_I2C_SCL_HIGH();
    delayus(I2C_DELAY_TIME);
    ET6034A_I2C_SCL_LOW();
    delayus(I2C_DELAY_TIME);
}

void ET6034A_I2c_Start(void)
{
    ET6034A_I2c_Out();
    ET6034A_I2C_SDA_HIGH();
    ET6034A_I2C_SCL_HIGH();

    ET6034A_I2C_SDA_LOW();
    delayus(I2C_DELAY_TIME);
    ET6034A_I2C_SCL_LOW();
}
void ET6034A_I2c_Stop(void)
{
    ET6034A_I2c_Out();
    ET6034A_I2C_SDA_LOW();
    ET6034A_I2C_SCL_LOW();
    
    ET6034A_I2C_SCL_HIGH();
    delayus(1);
    ET6034A_I2C_SDA_HIGH();
}
void ET6034A_I2c_Nack(void)
{
    ET6034A_I2c_Out();
    ET6034A_I2C_SDA_HIGH();
    ET6034A_I2c_Clk();
}
void ET6034A_I2c_Ack(void)
{
    ET6034A_I2c_Out();
    ET6034A_I2C_SDA_LOW();
    ET6034A_I2c_Clk();
}
void ET6034A_I2c_Write(uint8_t data)
{
    for(uint8_t i = 0; i < 8; i++)
    {
        if((data & 0x80) == 0x80)
        {
            ET6034A_I2C_SDA_HIGH();
        }else
        {
            ET6034A_I2C_SDA_LOW();
        }
        data <<= 1;
        ET6034A_I2c_Clk();
    }
    ET6034A_I2c_Clk();
}
void ET6034A_Soft_I2c_Init(void)
{
    // ET6034A_Soft_Init_Control_Pin();
    ET6034A_I2c_Out();
    ET6034A_I2C_SDA_HIGH();
    ET6034A_I2C_SCL_HIGH();
}
void ET6034A_I2c_In(){
        uint8_t ret=0;
        if (!device_is_ready(SDA0_08.port)) {
        printk("Error: SDA_08 led GPIO device is not ready\n");
        return;
    }
    gpio_pin_configure_dt(&SDA0_08, GPIO_INPUT);
}

    uint8_t ET6034A_I2C_SDA_IN()
{
    uint8_t bit;
    bit = gpio_pin_get(SDA0_08.port, SDA0_08.pin);
    return bit;
}


uint8_t ET6034A_I2c_Read(uint8_t ackoption)
{
    uint8_t data = 0;
    ET6034A_I2c_In();

    for(uint8_t i = 0; i < 8; i++)
    {
        data <<= 1;
        ET6034A_I2C_SCL_HIGH();
        delayus(1);

        if(ET6034A_I2C_SDA_IN() != 0)
        {
            data |= 1;
        }
        ET6034A_I2C_SCL_LOW();
        
    }
    if(ackoption == 0)
    {
        ET6034A_I2c_Nack();
    }else
    {
        ET6034A_I2c_Ack();
    }
    return data;
   
}


void ET6034A_Soft_I2c_Write_Byte(uint8_t Address_ET6034A, uint8_t Address, uint8_t Byte)
{
    ET6034A_I2c_Start();
    ET6034A_I2c_Write(Address_ET6034A);
    ET6034A_I2c_Write(Address);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Stop();
}



void ET6034A_Soft_I2c_Write_NByte(uint8_t Address_ET6034A, uint8_t Address, uint8_t Byte)
{
    ET6034A_I2c_Start();
    ET6034A_I2c_Write(Address_ET6034A);
    ET6034A_I2c_Write(Address+0);
    ET6034A_I2c_Write(0x00);
    ET6034A_I2c_Write(Address+1);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+2);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+3);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+4);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+5);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+6);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+7);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+8);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+9);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+12);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+13);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+14);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+15);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+16);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+17);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+18);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Write(Address+19);
    ET6034A_I2c_Write(Byte);
    ET6034A_I2c_Stop();
}


uint16_t ET6034A_Soft_I2c_Read_Byte(uint8_t Address_ET6034A, uint8_t Address)
{
    uint8_t data;
    ET6034A_I2c_Start();
    ET6034A_I2c_Write(Address_ET6034A);
    ET6034A_I2c_Write(Address);

    ET6034A_I2c_Start();
    ET6034A_I2c_Write(Address_ET6034A+1);
    data = ET6034A_I2c_Read(ET6034A_I2C_NACK);
    ET6034A_I2c_Stop();
    return data;
}