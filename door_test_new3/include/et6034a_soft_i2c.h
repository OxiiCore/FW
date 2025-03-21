

#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>


#define ET6034A_I2C_ACK               0xFF
#define ET6034A_I2C_NACK              0x00

#define ET6034A_I2C_TIMEOUT_DEFAULT   1000
#define ET6034A_ADDRESS               0x46

void ET6034A_I2C_DeInit();
void ET6034A_I2C_ReInit();
void TSM12_I2c_Stop(void);
void ET6034A_I2c_Start(void);
void ET6034A_I2c_Stop(void);
void ET6034A_I2c_Write(uint8_t data);
void ET6034A_Soft_I2c_Write_Byte(uint8_t Address_ET6034A, uint8_t Address, uint8_t Byte);
void ET6034A_Soft_I2c_Write_NByte(uint8_t Address_ET6034A, uint8_t Address, uint8_t Byte);
uint16_t ET6034A_Soft_I2c_Read_Byte(uint8_t Address_ET6034A, uint8_t Address);