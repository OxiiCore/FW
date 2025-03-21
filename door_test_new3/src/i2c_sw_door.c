
#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include "gpio_door.h"
#include "door.h"
struct gpio_dt_spec SDA_04 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led4sda), gpios,
{0});
struct gpio_dt_spec SCL_05 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led5scl), gpios,
{0});
struct gpio_dt_spec SDA0_08 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led008sda), gpios,
{0});
struct gpio_dt_spec SCL1_08 = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led108scl), gpios,
{0});


void disconnect_gpio_i2c(){
    gpio_pin_configure_dt(&SDA_04, GPIO_DISCONNECTED);
    gpio_pin_configure_dt(&SCL_05, GPIO_DISCONNECTED);
    gpio_pin_configure_dt(&SCL_05, GPIO_DISCONNECTED);
    gpio_pin_configure_dt(&SCL_05, GPIO_DISCONNECTED);
}
void TSM12_I2c_Out(){
    if (!device_is_ready(SDA_04.port)) {
        printk("Error: SDA_04 GPIO device is not ready\n");
        return;
    }
    gpio_pin_configure_dt(&SDA_04, GPIO_OUTPUT_HIGH);
    if (!device_is_ready(SCL_05.port)) {
        printk("Error: SCL_05 GPIO device is not ready\n");
        return;
    }
    gpio_pin_configure_dt(&SCL_05, GPIO_OUTPUT_HIGH);
}
void SDA_HIGH(){
    gpio_pin_set_dt(&SDA_04,1);
}
void SDA_LOW(){
    gpio_pin_set_dt(&SDA_04,0);
}
void SCL_HIGH(){
    gpio_pin_set_dt(&SCL_05,1);
}
void SCL_LOW(){
    gpio_pin_set_dt(&SCL_05,0);
}

void TSM12_I2c_Start(void)
{
    TSM12_I2c_Out();
    SDA_HIGH();
    SCL_HIGH();
    SDA_LOW();
    _delayus(I2C_DELAY_TIME);
    SCL_LOW();
}
void TSM12_I2c_Stop(void)
{
    TSM12_I2c_Out();
    SDA_LOW();
    SCL_LOW();
    SCL_HIGH();
    _delayus(I2C_DELAY_TIME);
    SDA_HIGH();
}
void TSM12_I2c_Clk(void)
{
    SCL_HIGH();
    _delayus(I2C_DELAY_TIME);
    SCL_LOW();
}
void TSM12_I2c_Nack(void)
{
    TSM12_I2c_Out();
    SDA_HIGH();
    TSM12_I2c_Clk();
}

void TSM12_I2c_Ack(void)
{
    TSM12_I2c_Out();
    SDA_LOW();
    TSM12_I2c_Clk();
}
void TSM12_I2c_Write(uint8_t data)
{
    for(uint8_t i = 0; i < 8; i++)
    {
        if((data & 0x80) == 0x80)
        {
            SDA_HIGH();
        }else
        {
            SDA_LOW();
        }
        data <<= 1;
        TSM12_I2c_Clk();
    }
    TSM12_I2c_Clk();
}
void  TSM12_I2c_In(){
    uint8_t ret=0;

        if (!device_is_ready(SDA_04.port)) {
        printk("Error: SDA_04 GPIO device is not ready\n");
        return;
    }
    gpio_pin_configure(SDA_04.port, SDA_04.pin, GPIO_INPUT);
    // printk("config input thanh cong\n");
}
uint8_t SDA_IN()
{
    uint8_t bit;
    bit = gpio_pin_get(SDA_04.port, SDA_04.pin);
    // printf("bit in%d\n", bit);
    return bit;
}
uint8_t TSM12_I2c_Read(uint8_t ackoption)
{
    uint8_t data = 0;
    TSM12_I2c_In();
    for(uint8_t i = 0; i < 8; i++)
    {
        data <<= 1;
        SCL_HIGH();
        _delayus(I2C_DELAY_TIME);

        if(SDA_IN() != 0)
        {
            data |= 1;
        }

        SCL_LOW();
    }

    if(ackoption == 0)
    {
        TSM12_I2c_Nack();
    }else
    {
        TSM12_I2c_Ack();
    }

    return data;
   
}
void KEYPAD_Write_Byte(uint8_t reg_add, uint8_t value)
{
    TSM12_I2c_Start();
    TSM12_I2c_Write(TSM12_WR);
    TSM12_I2c_Write(reg_add);
    TSM12_I2c_Write(value);
    TSM12_I2c_Stop();
}
uint8_t KEYPAD_Read_Byte(uint8_t address)
{
    uint8_t data = 0x00;
    TSM12_I2c_Start();
    TSM12_I2c_Write(TSM12_WR);
    TSM12_I2c_Write(address);
    TSM12_I2c_Start();
    TSM12_I2c_Write(TSM12_RD);
    data = TSM12_I2c_Read(I2C_NACK);
    TSM12_I2c_Stop();
    if(data!= 0xFF){
        return data;
    }
    
}
