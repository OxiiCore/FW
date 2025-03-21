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
#include "driver/ledc.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    STT_RELAY_1 = 0,
    STT_RELAY_2 = 1,
    MAX_STT_RELAY,
} relay_number_t;

typedef enum
{
    RELAY_OFF = 0,
    RELAY_ON = 1,
} state_relay_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define LED_B1              GPIO_NUM_26
#define LED_R1              GPIO_NUM_25

#define LED_B2              GPIO_NUM_32
#define LED_R2              GPIO_NUM_33

#define RELAY_1             GPIO_NUM_13
#define RELAY_2             GPIO_NUM_4

/* Exported functions ------------------------------------------------------- */
void GPIO_Initialize();

void Out_setLed(gpio_num_t gpio_num, uint8_t state);
void Out_setRelay(gpio_num_t gpio_num, uint8_t state);

// void Out_setLedChange(uint8_t percent);
// void Out_setLedChangeFade(uint8_t percent, uint16_t time_ms);

void Out_ledWaitConnect();
void Out_ledFailConnect();
void Out_ledAddUser();
void Out_ledHardReset();
void Out_ledBleMeshProvisionFail();

void Out_setLedRelay(uint8_t relay, uint8_t state);

/* Callback functions ------------------------------------------------------- */
void Restart_Socket(bool state);

}

#endif /*__OUTPUT_CONTROL_H*/