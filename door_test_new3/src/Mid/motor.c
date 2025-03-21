#include "door.h"



extern struct gpio_dt_spec MOTOR_INB;
extern struct gpio_dt_spec MOTOR_INA;
void MOTOR_Set(uint16_t MotorPin)
{
    switch (MotorPin)
    {
    case MOTOR_MT1:
       
        gpio_pin_set_dt(&MOTOR_INA,1);
        gpio_pin_set_dt(&MOTOR_INB,0);

        break;
    case MOTOR_MT2:

        gpio_pin_set_dt(&MOTOR_INA,0);
        gpio_pin_set_dt(&MOTOR_INB,1);
        break;
    case 3:
        
        gpio_pin_set_dt(&MOTOR_INA,0);
        gpio_pin_set_dt(&MOTOR_INB,0);
        break;
    default:
        break;
    }
}