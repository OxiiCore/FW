/**
 ******************************************************************************
 * @file    i2cSensor.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __I2C_SENSOR_H
#define __I2C_SENSOR_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/i2c.h"
#include "driver/gpio.h"

/* Exported types ------------------------------------------------------------*/
typedef struct
{
    float temperature;          /*<! temperature in degrees Celsius */
    float humidity;             /*<! humidity in percentages */
} data_sensor_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define SENSOR_SCL_PIN          (GPIO_NUM_19)
#define SENSOR_SDA_PIN          (GPIO_NUM_18)
#define SENSOR_RST_PIN          (GPIO_NUM_5)

#define I2C_NUM_SENSOR          I2C_NUM_0

/* Exported functions ------------------------------------------------------- */
void I2C_Sensor_Initialize();

#endif /*__I2C_SENSOR_H*/

