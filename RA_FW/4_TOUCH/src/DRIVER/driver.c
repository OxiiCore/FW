/**
 ******************************************************************************
 * @file    driver.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "driver.h"
#include "softDebug.h"
#include "buzzer.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern volatile uint32_t g_sysTime;
extern volatile uint8_t g_task1ms, g_task10ms, g_task100ms, g_task1s, g_task5s;

/*******************************************************************************
 * Variables
 ******************************************************************************/
volatile uint8_t count10ms = 0, count100ms = 0, count1s = 0, count5s = 0;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void driver_initUartDebug();
void driver_initTimer();

/*******************************************************************************
 * Code
 ******************************************************************************/
void TIMER0_Callback(timer_callback_args_t *p_args)
{
    if(p_args->event == TIMER_EVENT_CYCLE_END)
    {
        g_sysTime++;
        g_task1ms = 1;
        if(++count10ms >= 10)// 10ms
        {
            count10ms = 0;
            g_task10ms = 1;
            buzzer_checkBuzzer();
            if(++count100ms >= 10)// 100ms
            {
                count100ms = 0;
                g_task100ms = 1;
                if(++count1s >= 10) // 1s
                {
                    count1s = 0;
                    g_task1s = 1;
                }
                if(++count5s >= 50) // 5s
                {
                    count5s = 0;
                    g_task5s = 1;
                }
            }
        }
    }
}

void driver_initTimer()
{
    R_GPT_Open(&TIMER0_ctrl,&TIMER0_cfg);
    R_GPT_Start(&TIMER0_ctrl);
}

void driver_init()
{
    driver_initTimer();
}

/***********************************************/
