/**
 ******************************************************************************
 * @file    aiotec_main.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "hal_data.h"
#include "softDebug.h"
#include "voice_main.h"
#include "utils.h"
#include "buzzer.h"
#include "espUart.h"
#include "driver.h"
#include "uartMcu.h"

/*******************************************************************************
 * Variables
 ******************************************************************************/
uint32_t timeout1ms, timeout10ms, timeout1s;
volatile uint8_t g_task1ms, g_task10ms, g_task100ms, g_task1s, g_task5s;
volatile uint32_t g_sysTime = 0;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void aiotec_main(void);

/*******************************************************************************
 * Code
 ******************************************************************************/
void aiotec_main(void)
{
    driver_init();
    voice_init();
    buzzer_init();
    espUart_sendResetToEsp();

    while (1)
    {
        voice_task();

        if (g_task1ms >= 1)
        {
            g_task1ms = 0;
            espUart_Task();
        }

        if (g_task100ms >= 1)
        {
            g_task100ms = 0;
        }

        if (g_task10ms >= 1)
        {
            ledVoice_fade();
            g_task10ms = 0;
        }

        if (g_task1s >= 1)
        {
            g_task1s = 0;
            DEBUG("Main is running %d\r\n", g_sysTime);
        }

        if (g_task5s >= 1)
        {
            g_task5s = 0;
        }
    }
}

/***********************************************/