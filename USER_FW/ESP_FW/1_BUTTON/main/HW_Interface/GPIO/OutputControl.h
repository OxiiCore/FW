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

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    BT_STATE_RELEASE = 0,
    BT_STATE_PRESS,
    BT_STATE_HOLD,
} buttontState_t;

typedef struct
{
    buttontState_t state;
    uint32_t time_press;
} buttonControl_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define HOLD_TIME       (5000)

#define LED_1           GPIO_NUM_18
#define LED_2           GPIO_NUM_19

#define RELAY_1         GPIO_NUM_3
#define BUTTON_1        GPIO_NUM_9

/* Exported functions ------------------------------------------------------- */
void GPIO_Initialize();

void Out_ledStart();
void Out_ledWaitConnect();
void Out_ledFailConnect();
void Out_ledHardReset();

void Out_setRelay(bool state);
void Out_toggleRelay();
void Out_button_process();

#endif /*__OUTPUT_CONTROL_H*/