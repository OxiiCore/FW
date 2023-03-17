/*
 * userGpio.c
 *
 *  Created on: May 6, 2022
 *      Author: tranq
 *      Editor: NguyenTienHung
 */
#include "userGpio.h"

extern uint32_t timeLastZCR;
extern volatile uint32_t g_sysTime;

void userGpio_init()
{
     P1DIR |= (BIT2 | BIT3 | BIT5 | BIT6); //output relay led
     P1OUT |= BIT2; //tat mau xanh
     P1OUT &= ~(BIT5 | BIT6 | BIT3);       //tat relay, bat mau vang

     P1DIR &= ~BIT0;
     P1REN |= BIT0;     //pull enable
     P1OUT &= ~BIT0;    //pull down
     P1IE |= BIT0;      //interrupt enable
     P1IES &= ~BIT0;    //low to high
     P1IFG &= ~BIT0;    //clear flag
//     //Enable S1 internal resistance as pull-Up resistance
//     GPIO_setAsInputPinWithPullDownResistor(ZCR_PORT,ZCR_PIN);
//     //S1 interrupt enabled
//     GPIO_enableInterrupt(ZCR_PORT,ZCR_PIN);
//     //S1 Hi/Lo edge
//     GPIO_selectInterruptEdge(ZCR_PORT,ZCR_PIN,GPIO_LOW_TO_HIGH_TRANSITION);
//     //S1 IFG cleared
//     GPIO_clearInterrupt(ZCR_PORT, ZCR_PIN);
}

