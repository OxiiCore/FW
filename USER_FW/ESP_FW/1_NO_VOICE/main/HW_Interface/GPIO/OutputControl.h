/**
 ******************************************************************************
 * @file    OutputControl.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __OUTPUT_CONTROL_H
#define __OUTPUT_CONTROL_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/gpio.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
enum
{
    COLOR_WIFI_NONE = 0,
    COLOR_WIFI_BLUE,
    COLOR_WIFI_YELLOW
};

enum
{
    LED_STATUS_IR = 0,
    LED_STATUS_WIFI_YELLOW,
    LED_STATUS_WIFI_BLUE,
    NUM_OF_LED
};

typedef struct
{
    uint8_t enable;
    uint8_t range[2];
} icon_enale_t;


/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define LED1 GPIO_NUM_13
#define LED2 GPIO_NUM_14
#define LED3 GPIO_NUM_15

#define RESET_MCU GPIO_NUM_21

#define NUM_OF_OUTPUT 3

/* Exported functions ------------------------------------------------------- */
void Output_Initialize();
void Out_setLedIdx(uint8_t led, uint8_t state);
void Out_setLedWifi(uint8_t color);
void Out_setGpioState(gpio_num_t gpio_num, uint8_t state);
void Out_toggleAllLed();
void Out_setAllLed(uint8_t state);
void Out_setAllOutput(uint8_t state);
void Out_setEnableIcon(bool isEnable, uint8_t rangeStart, uint8_t rangeStop);
void Out_ledStart();
void Out_ledWaitConnect();
void Out_ledFailConnect();
void Out_ledAddUser();
void Out_ledHardReset();
void Out_initResetMcu();
void Out_deinitResetMcu();
void Reset_MCU();
void Restart_Switch(bool state);

}

#endif /*__OUTPUT_CONTROL_H*/