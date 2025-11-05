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
// LED pins theo sơ đồ nguyên lý:
// SLED_R → ESP_IO13, SLED_G → ESP_IO14, SLED_B → ESP_IO27, LED_PWM → ESP_IO4
#define LED_RED             GPIO_NUM_13  // SLED_R trên sơ đồ
#define LED_GREEN           GPIO_NUM_14  // SLED_G trên sơ đồ
#define LED_BLUE            GPIO_NUM_27  // SLED_B trên sơ đồ
#define LED_SWITCH          GPIO_NUM_4   // LED_PWM trên sơ đồ

// Relay pins theo sơ đồ nguyên lý:
// MCU_RLY → ESP_IO12 (điều khiển relay qua flip-flop 4013B)
// MCU_CL → ESP_IO22 (lock manual)
// RLY_STATUS → ESP_IO23 (đọc trạng thái relay từ flip-flop)
#define RELAY_CTL           GPIO_NUM_12  // MCU_RLY - tạo xung để toggle relay
#define LOCK_MANUAL         GPIO_NUM_22  // MCU_CL - lock manual touch
#define RELAY_STATUS        GPIO_NUM_23  // RLY_STATUS - đọc trạng thái relay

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

/* Relay control functions */
void Out_setRelay(gpio_num_t gpio, uint8_t state);
void Out_setLockManual(uint8_t state);

/* LED Switch control based on relay state */
// void Out_updateLedSwitchByRelayState(uint8_t relay_state);

}

#endif /*__OUTPUT_CONTROL_H*/