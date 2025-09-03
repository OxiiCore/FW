/**
 ******************************************************************************
 * @file    userGpio.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "userGpio.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern uint32_t timeLastZCR;
extern volatile uint32_t g_sysTime;

/*******************************************************************************
 * Code
 ******************************************************************************/
#if defined(__TI_COMPILER_VERSION__) || defined(__IAR_SYSTEMS_ICC__)
#pragma vector=PORT1_VECTOR
__interrupt
#elif defined(__GNUC__)
__attribute__((interrupt(PORT5_VECTOR)))
#endif

void P1_ISR (void)
{
    timeLastZCR = g_sysTime;
    P1IFG &= ~BIT0;
    //S1 IFG cleared
    // GPIO_clearInterrupt(ZCR_PORT,ZCR_PIN);
}

void userGpio_init()
{
    P2DIR |= (BIT4 | BIT5 | BIT6);      // output 595

    P1DIR |= (BIT6);                    // output relay 1
    P1OUT &= ~(BIT6);                   // tat relay 1
    P2DIR |= (BIT3 | BIT0 | BIT1);      // output relay 2,3,4
    P2OUT &= ~(BIT3 | BIT0 | BIT1);     // tat relay 2,3,4

    P2DIR |= BIT2;                      // output reset esp
    P2OUT &= ~BIT2;                     // pull low

    P1DIR &= ~BIT0;
    P1REN |= BIT0;                      // pull enable
    P1OUT &= ~BIT0;                     // pull down
    P1IE |= BIT0;                       // interrupt enable
    P1IES &= ~BIT0;                     // low to high
    P1IFG &= ~BIT0;                     // clear flag
    
    //Enable S1 internal resistance as pull-Up resistance
    // GPIO_setAsInputPinWithPullDownResistor(ZCR_PORT,ZCR_PIN);
    //S1 interrupt enabled
    // GPIO_enableInterrupt(ZCR_PORT,ZCR_PIN);
    //S1 Hi/Lo edge
    // GPIO_selectInterruptEdge(ZCR_PORT,ZCR_PIN,GPIO_LOW_TO_HIGH_TRANSITION);
    //S1 IFG cleared
    // GPIO_clearInterrupt(ZCR_PORT, ZCR_PIN);
}

/***********************************************/
