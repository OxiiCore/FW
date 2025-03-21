/**
 ******************************************************************************
 * @file    OutputControl.h
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/

#ifndef __OUTPUT_CONTROL_H
#define __OUTPUT_CONTROL_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "driver/gpio.h"
#include "driver/ledc.h"

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    SOCKET_1 = 0,
    SOCKET_2,
    MAX_SOCKET,
} socket_number;

typedef enum
{
    RELAY_1_ON = 0,
    RELAY_1_OFF,
    RELAY_2_ON,
    RELAY_2_OFF,
} relay_status;

// typedef enum
// {
//     COLOR_NONE = 0,
//     COLOR_BLUE,
//     COLOR_GREEN,
//     COLOR_RED,
//     COLOR_YELLOW,
//     COLOR_PINK,
//     COLOR_CYAN,
//     COLOR_WHITE
// } led_color;

// typedef enum
// {
//     LED_STATUS_BLUE = 0,
//     LED_STATUS_GREEN,
//     LED_STATUS_RED,
//     NUMBER_LED
// } led_status;

// typedef struct
// {
//     uint8_t enable;
//     uint8_t range[2];
// } icon_enale_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
// #define LED_BLUE GPIO_NUM_15
// #define LED_GREEN GPIO_NUM_14
// #define LED_RED GPIO_NUM_13

// #define RESET_MCU_RA GPIO_NUM_21
// #define RESET_MCU_MSP GPIO_NUM_23

#define LED_BLUE_R1     GPIO_NUM_33
#define LED_RED_R1      GPIO_NUM_32
#define LED_BLUE_R2     GPIO_NUM_26
#define LED_RED_R2      GPIO_NUM_25

#define GPIO_RELAY_1    GPIO_NUM_13
#define GPIO_RELAY_2    GPIO_NUM_4

// #define USE_LED_CHANGE

/* Exported functions ------------------------------------------------------- */
void Out_initializeLed();
#ifdef USE_LED_CHANGE
// void Out_setLedChange(uint8_t led_status, uint8_t percent);
// void Out_setLedChangeFade(uint8_t led_status, uint8_t percent, uint16_t time_ms);
#else
// void Out_setLed(gpio_num_t gpio_num, uint8_t state);
#endif
void Out_setLedColor(uint8_t color);
// void Out_setEnableIcon(bool isEnable, uint8_t rangeStart, uint8_t rangeStop);
void Out_ledStart();
void Out_ledWaitConnect();
void Out_ledFailConnect();
void Out_ledAddUser();
void Out_ledHardReset();
void Out_ledBleMesh();

/* Callback functions ------------------------------------------------------- */
// void Out_initResetMcuRa();
// void Out_deinitResetMcuRa();
// void Out_initResetMcuMsp();
// void Out_deinitResetMcuMsp();
// void Reset_MCU_RA();
// void Reset_MCU_MSP();
void Restart_Socket(bool state);

void Out_initLedRelay();
void Out_setRelay(relay_status relay_status_t);
void Out_setToggleSocket(uint8_t socket_number);

#endif /*__OUTPUT_CONTROL_H*/