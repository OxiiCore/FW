/**
 ******************************************************************************
 * @file    WatchDog.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#if !defined(WATCH_DOG_H)
#define WATCH_DOG_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
// #include "driver/gpio.h"

extern "C" {
   
/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
// #define WATCHDOG_GPIO GPIO_NUM_14

/* Exported functions ------------------------------------------------------- */
// void EWD_init(void);
// void EWD_hardRestart();
// void EWD_enableHardTimer();
// void EWD_disableHardTimer();
void ESP_resetChip();
void ESP_resetChipWithMcu();

}

#endif /*WATCH_DOG_H*/
