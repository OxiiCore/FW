
#include "door.h"


struct gpio_dt_spec MOTOR_INA = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios,
{0});
struct gpio_dt_spec MOTOR_INB = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led1), gpios,
{0});
struct gpio_dt_spec MOTOR_POWER = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led2), gpios,
{0});

void MOTOR_Init(){
    if (!device_is_ready(MOTOR_INA.port)) {
        printk("Error: MOTOR_INA\n");
        return;
    }
    gpio_pin_configure_dt(&MOTOR_INA, GPIO_OUTPUT_HIGH);
    if (!device_is_ready(MOTOR_INB.port)) {
        printk("Error: MOTOR_INB\n");
        return;
    }
    gpio_pin_configure_dt(&MOTOR_INB, GPIO_OUTPUT_HIGH);
        if (!device_is_ready(MOTOR_POWER.port)) {
        printk("Error: MOTOR_INB\n");
        return;
    }
    gpio_pin_configure_dt(&MOTOR_POWER, GPIO_OUTPUT_HIGH);
}

void GPIO_MORTOR_OFF(){
    gpio_pin_configure_dt(&MOTOR_POWER, GPIO_OUTPUT_LOW);
    gpio_pin_configure_dt(&MOTOR_INA, GPIO_DISCONNECTED);
    gpio_pin_configure_dt(&MOTOR_INB, GPIO_DISCONNECTED);
    gpio_pin_configure_dt(&MOTOR_POWER, GPIO_DISCONNECTED);

}
void MOTOR_App_Handle_Operation(uint8_t state)
{
    switch (state)
    {
    case MOTOR_OPEN:
        gpio_pin_set_dt(&MOTOR_INA,1);
        gpio_pin_set_dt(&MOTOR_INB,0);
        k_msleep(100);
        gpio_pin_set_dt(&MOTOR_INA,0);
        gpio_pin_set_dt(&MOTOR_INB,0);

      	break;
    case MOTOR_STOP:
        gpio_pin_set_dt(&MOTOR_INA,0);
        gpio_pin_set_dt(&MOTOR_INB,1);
        k_msleep(100);
        gpio_pin_set_dt(&MOTOR_INA,0);
        gpio_pin_set_dt(&MOTOR_INB,0);
      	break;
    default:
      	break;
    }
}
bool motor;
void Motor_OFF(){
        gpio_pin_set_dt(&MOTOR_INA,0);
        gpio_pin_set_dt(&MOTOR_INB,1); 
        k_msleep(100);
        gpio_pin_set_dt(&MOTOR_INA,0);
        gpio_pin_set_dt(&MOTOR_INB,0);
        printf("OFF door\n");
        motor=0;
        FINGERPRINT_DisPlay(NoColor);
        FINGERPRINT_EnterSleepMode(0);
        LED_Handle_Display_OFF_ALL(ET6034A_ADDRESS_1,1);
        sys_poweroff();
}
void Motor_ON(){
        gpio_pin_set_dt(&MOTOR_INA,1);
        gpio_pin_set_dt(&MOTOR_INB,0);
        k_msleep(100);
        gpio_pin_set_dt(&MOTOR_INA,0);
        gpio_pin_set_dt(&MOTOR_INB,0);
        printf("ON door\n");
        motor=1;
        FINGERPRINT_DisPlay(Green);
        
        // k_msleep(20000);
        //   k_sleep(K_SECONDS(10));
        //    printf("OFF door\n");
        // Motor_OFF();
}

void Motor_Power(){
    gpio_pin_set_dt(&MOTOR_POWER,1);
}
void Motor_Power_reset(){
    gpio_pin_set_dt(&MOTOR_POWER,0);
}

