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
    LED_STATUS_RED = 0,
    LED_STATUS_GREEN = 1,
    LED_STATUS_BLUE = 2,
	LED_STATUS_SWITCH = 3,
} led_status;

typedef enum
{
    COLOR_NONE = 0,
    COLOR_BLUE,
    COLOR_GREEN,
    COLOR_RED,
    COLOR_YELLOW,
    COLOR_PINK,
    COLOR_CYAN,
    COLOR_WHITE
} led_color;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define LED_RED             GPIO_NUM_13
#define LED_GREEN           GPIO_NUM_14
#define LED_BLUE            GPIO_NUM_15
#define LED_SWITCH          GPIO_NUM_33

/* Exported functions ------------------------------------------------------- */
void GPIO_Initialize();

void Out_setLedChange(uint8_t percent);
void Out_setLedChangeFade(uint8_t percent, uint16_t time_ms);
void Out_setAllLed_RGB(uint8_t state);
void Out_setLedColor(uint8_t color);

void Out_setLedSwitch(uint8_t percent);
void Out_ledVoiceFade();
void Out_ledWaitConnect();
void Out_ledFailConnect();
void Out_ledAddUser();
void Out_ledHardReset();
void Out_ledBleMeshProvisionFail();
void Out_ledBleMeshGatewayDisconnect();
void Out_ledBleMeshSubGateDisconnect();

/* Callback functions ------------------------------------------------------- */
void Out_initResetMcuRa();
void Out_deinitResetMcuRa();
void Out_initResetMcuMsp();
void Out_deinitResetMcuMsp();
void Reset_MCU_RA();
void Reset_MCU_MSP();
void Restart_Switch(bool state);

}

#endif /*__OUTPUT_CONTROL_H*/