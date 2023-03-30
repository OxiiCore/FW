#if !defined(WATCH_DOG_H)
#define WATCH_DOG_H

#include "Global.h"
// #include "driver/gpio.h"
extern "C" {
// #define WATCHDOG_GPIO GPIO_NUM_14


// void EWD_init(void);
// void EWD_hardRestart();
// void EWD_enableHardTimer();
// void EWD_disableHardTimer();
void ESP_resetChip();

}
#endif // WATCH_DOG_H
