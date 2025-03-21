/**
 ******************************************************************************
 * @file    main.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/* --COPYRIGHT--,BSD
 * Copyright (c) 2017, Texas Instruments Incorporated
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * *  Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * *  Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * *  Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 * --/COPYRIGHT--*/

//*****************************************************************************
// Development main.c for MSP430FR2676 CapTIvate devices.
//
// This starter application initializes the CapTIvate touch library
// for the touch panel specified by CAPT_UserConfig.c/.h via a call to
// CAPT_appStart(), which initializes and calibrates all sensors in the
// application, and starts the CapTIvate interval timer.
//
// Then, the capacitive touch interface is driven by calling the CapTIvate
// application handler, CAPT_appHandler().  The application handler manages
// whether the user interface (UI) is running in full active scan mode, or
// in a low-power wake-on-proximity mode.
//
// version 1.83.00.05
// Released on May 15, 2020
//
//*****************************************************************************

/*******************************************************************************
 * Include
 ******************************************************************************/
#include <msp430.h>                      // Generic MSP430 Device Include
#include "driverlib.h"                   // MSPWare Driver Library
#include "captivate.h"                   // CapTIvate Touch Software Library
#include "CAPT_App.h"                    // CapTIvate Application Code
#include "CAPT_BSP.h"                    // CapTIvate EVM Board Support Package
#include "button.h"
#include "timer.h"
#include "control.h"
#include "userGpio.h"
#include "espUart.h"
#include "hlw8012.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern volatile uint32_t g_sysTime;
extern volatile uint8_t g_run1msFlag;

/*******************************************************************************
 * Variables
 ******************************************************************************/
uint32_t mclk_source = 0;
uint32_t smclk_source = 0;
volatile uint8_t g_task1ms, g_task10ms, g_task100ms, g_task1s, g_task5s;
volatile uint32_t g_taskCalib = 0;

/*******************************************************************************
 * Code
 ******************************************************************************/
void BSP_configreMcuCustom()
{
    //init 16Mhz
    CSCTL3  &=  ~(SELREF_3);        //reset bit SELREF
    CSCTL3 |= SELREF__REFOCLK;      //bit SELREF 01b = REFOCLK
    
    //see function CS_initFLLSettle();
    volatile uint16_t x = 488 * 32;
    volatile uint16_t fsystem = 16000;
    uint16_t dco_FLLN, dco_FLLD = FLLD__1;

    //Save actual state of FLL loop control, then disable it. This is needed to
    //prevent the FLL from acting as we are making fundamental modifications to
    //the clock setup.
    uint16_t srRegisterState = __get_SR_register() & SCG0;

    //Do not want the Oscillator Fault Flag to trigger during this routine.
    //So disable interrupt, save the state, and reapply later if necessary.
    uint8_t sfr_ofie_status = HWREG8(SFR_BASE + OFS_SFRIE1_L) & OFIE;
    HWREG8(SFR_BASE + OFS_SFRIE1_L) &= ~(OFIE);

    //Have at least a divider of 2
    dco_FLLN = 488;

    // Disable FLL
    __bis_SR_register(SCG0);

    //Set DCO to lowest Tap
    HWREG16(CS_BASE + OFS_CSCTL0) &= ~(DCO8 | DCO7 | DCO6 | DCO5 | DCO4 | DCO3 | DCO2 | DCO1 | DCO0);

    //Reset FLLN bits
    HWREG16(CS_BASE + OFS_CSCTL2) &= ~(FLLN9 | FLLN8 | FLLN7 | FLLN6 | FLLN5 | FLLN4 | FLLN3 | FLLN2 | FLLN1 | FLLN0);
    HWREG16(CS_BASE + OFS_CSCTL2) = dco_FLLD | (dco_FLLN - 1);

    HWREG8(CS_BASE + OFS_CSCTL1) &= ~DCORSEL_7;

    // else if (fsystem <=  18000) {     //14MHz < fsystem <= 18MHz
        HWREG8(CS_BASE + OFS_CSCTL1) |= DCORSEL_5;
    // }

    // Re-enable FLL
    __bic_SR_register(SCG0);

    while ((HWREG16(CS_BASE + OFS_CSCTL7) & (FLLUNLOCK0 | FLLUNLOCK1)) || (HWREG8(CS_BASE + OFS_CSCTL7_L) & DCOFFG))
    {
        //Clear OSC fault flags
        HWREG8(CS_BASE + OFS_CSCTL7_L) &= ~(DCOFFG);

        //Clear OFIFG fault flag
        HWREG8(SFR_BASE + OFS_SFRIFG1) &= ~OFIFG;
    }

    // Restore previous SCG0
    __bis_SR_register(srRegisterState);

    // Reapply Oscillator Fault Interrupt Enable if needed
    HWREG8(SFR_BASE + OFS_SFRIE1_L) |= sfr_ofie_status;

    while (x--)
    {
        __delay_cycles(30);
    }
}

void main(void)
{
	//
	// Initialize the MCU
	// BSP_configureMCU() sets up the device IO and clocking
	// The global interrupt enable is set to allow peripherals
	// to wake the MCU.
	//
	WDTCTL = WDTPW | WDTHOLD;
#ifdef DEBUG_TOUCH
	BSP_configureMCU();
#else
    PM5CTL0 &= ~LOCKLPM5;
    SYSCFG3 |= USCIARMP;//remap pin uart 1
	BSP_configreMcuCustom();
#endif
	__bis_SR_register(GIE);
    //mclk_source = CS_getMCLK();
    //smclk_source = CS_getSMCLK();
	//
	// Start the CapTIvate application
	//
	userGpio_init();
    timerInit();
    button_init();
#ifndef DEBUG_TOUCH
    espUart_Init();
    espUart_sendResetToEsp();
#endif
    hlw8012_initPin();
    checkInfoSwitch();
	//
	// Background Loop
	//
	while(1)
	{
		//
		// Run the captivate application handler.
		//
		CAPT_appHandler();

		if(g_run1msFlag)
		{
		    g_run1msFlag = 0;
		    button_btnProcess();
#ifndef DEBUG_TOUCH
		    espUart_Task();
#endif
		}

		if((uint32_t)(g_sysTime - g_task10ms) > 10)
		{
		    g_task10ms = g_sysTime;
		    control_task();
            hlw8012_task();
		}

        if((uint32_t)(g_sysTime - g_taskCalib) > 60000)
        {
            g_taskCalib = g_sysTime;
            Touch_Calibration();
        }

		//
		// This is a great place to add in any 
		// background application code.
		//
		__no_operation();

		//
		// End of background loop iteration
		// Go to sleep if there is nothing left to do
		//
		// CAPT_appSleep();
		
	} // End background loop
} // End main()

/***********************************************/
