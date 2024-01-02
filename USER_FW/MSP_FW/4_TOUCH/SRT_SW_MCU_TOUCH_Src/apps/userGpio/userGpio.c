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
    P2DIR |= (BIT2);       //output: BLOCK_LED_BLUE
    P2OUT |= BIT2;        //enable blue
    P1DIR |= (BIT1 | BIT2 | BIT3); //output 595

    P1DIR &= ~BIT0;
    P1REN |= BIT0;     //pull enable
    P1OUT &= ~BIT0;    //pull down
    P1IE |= BIT0;      //interrupt enable
    P1IES &= ~BIT0;    //low to high
    P1IFG &= ~BIT0;    //clear flag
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
