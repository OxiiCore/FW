/**
 ******************************************************************************
 * @file    timer.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "stdint.h"
#include <msp430.h>                      // Generic MSP430 Device Include
#include "driverlib.h"
#include "gpio.h"
#include "control.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TIMER_PERIOD 1600      //100us

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern volatile bool g_beforemain;

/*******************************************************************************
 * Variables
 ******************************************************************************/
volatile uint8_t g_run1msFlag = 0;
volatile uint8_t g_run100usFlag = 0;
volatile uint8_t s_100usTick = 0;
volatile uint16_t s_1000msCnt = 0;
volatile uint32_t g_sysTimeUs = 0;
volatile uint32_t g_sysTime = 0;

/*******************************************************************************
 * Code
 ******************************************************************************/
//******************************************************************************
//
//This is the Timer A0 interrupt vector service routine.
//
//******************************************************************************
#if defined(__TI_COMPILER_VERSION__) || defined(__IAR_SYSTEMS_ICC__)
#pragma vector=TIMER0_A0_VECTOR
__interrupt
#elif defined(__GNUC__)
__attribute__((interrupt(TIMERB0_VECTOR)))
#endif

void TIMERA0_ISR (void)
{
    //userGpio_checkControlRelay();

    if(++s_100usTick == 10)
    {
        s_100usTick = 0;
        g_sysTime ++;
        g_run1msFlag = 1;
        control_checkControlRelay();
    }
    g_run100usFlag = 1;
    g_sysTimeUs += 100;

}

void timerInit()
{
    Timer_A_clearTimerInterrupt(TIMER_A0_BASE);

    Timer_A_initUpModeParam param = {0};
    param.clockSource = TIMER_A_CLOCKSOURCE_SMCLK;
    param.clockSourceDivider = TIMER_A_CLOCKSOURCE_DIVIDER_1;
    param.timerPeriod = TIMER_PERIOD;
    param.timerInterruptEnable_TAIE = TIMER_A_TAIE_INTERRUPT_DISABLE;
    param.captureCompareInterruptEnable_CCR0_CCIE = TIMER_A_CCIE_CCR0_INTERRUPT_ENABLE;
    param.timerClear = TIMER_A_DO_CLEAR;
    param.startTimer = true;
    Timer_A_initUpMode(TIMER_A0_BASE, &param);
    Timer_A_startCounter(TIMER_A0_BASE,TIMER_A_UP_MODE);
}

/***********************************************/
