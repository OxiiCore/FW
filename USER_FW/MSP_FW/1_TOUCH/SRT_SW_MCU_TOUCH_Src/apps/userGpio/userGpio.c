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
 * Code
 ******************************************************************************/
void userGpio_init()
{
     P1DIR |= (BIT2 | BIT3);       // output led
     P1OUT |= BIT3;                // tat mau xanh
     P1OUT &= ~BIT2;               // bat mau do

     P2DIR |= BIT5;                // output relay
     P2OUT &= ~BIT5;               // tat relay

     P2DIR |= BIT2;                // output reset esp
     P2OUT &= ~BIT2;               // pull low

     P1DIR &= ~BIT0;
     P1REN |= BIT0;                // pull enable
     P1OUT &= ~BIT0;               // pull down
     P1IE |= BIT0;                 // interrupt enable
     P1IES &= ~BIT0;               // low to high
     P1IFG &= ~BIT0;               // clear flag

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
