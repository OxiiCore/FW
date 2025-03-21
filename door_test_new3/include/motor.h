#ifndef _MOTOR_H_
#define _MOTOR_H_

#include "door.h"
enum{
    MOTOR_OPEN = 0,
	MOTOR_STOP = 1,
	MOTOR_CLOSE = 2
};

enum{
	MOTOR_MT1 = 0,
	MOTOR_MT2 = 1
};
void MOTOR_Init();
void MOTOR_App_Handle_Operation(uint8_t state);
void Motor_ON();
void Motor_OFF();
void MOTOR_Power();
void Motor_Power();
void MOTOR_Set(uint16_t MotorPin);
void MOTOR_Clear(uint16_t MotorPin);
void MOTOR_Set(uint16_t MotorPin);
void Init_motor_power();
void Motor_Power_reset();
void GPIO_MORTOR_OFF();


#endif /*_MOTOR_H_*/