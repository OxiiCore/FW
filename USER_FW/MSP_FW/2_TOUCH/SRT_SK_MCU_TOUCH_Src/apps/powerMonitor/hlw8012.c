/**
 ******************************************************************************
 * @file    hlw8012.c
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "hlw8012.h"
#include "control.h"
#include "userGpio.h"
#include "espUart.h"
#include "framctl.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern uint32_t timeLastZCR;
extern volatile uint32_t g_sysTimeUs;
extern volatile uint32_t g_sysTime;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool _enable_threshold = false;
volatile uint8_t _noti_count = 0;  
volatile uint32_t _last_cf_interrupt = 0;
volatile uint32_t _power_pulse_width = 0;                   // Unit: us
volatile uint32_t _pulse_count = 0;                         // _pulse_count = nT //(T = 1/f)
volatile uint32_t _pulse_count_old = 0;
volatile uint32_t _threshold_detect = 0;                    // default _threshold_detect = 25 <=> pulse = 18000(1h) <=> E = 60Wh

/*******************************************************************************
 * Code
 ******************************************************************************/
#if defined(__TI_COMPILER_VERSION__) || defined(__IAR_SYSTEMS_ICC__)
#pragma vector=PORT1_VECTOR
__interrupt
#elif defined(__GNUC__)
__attribute__((interrupt(PORT2_VECTOR)))
#endif

void P1_ISR (void)
{
    if(GPIO_getInterruptStatus(CF_PORT,CF_PIN))
    {
        // interrupt CF
        _power_pulse_width = g_sysTimeUs - _last_cf_interrupt;
        _last_cf_interrupt = g_sysTimeUs;
        _pulse_count++;
        P1IFG &= ~BIT1;
        // S1 IFG cleared
        // GPIO_clearInterrupt(CF_PORT,CF_PIN);
    }

    if(GPIO_getInterruptStatus(ZCR_PORT,ZCR_PIN))
    {
        timeLastZCR = g_sysTime;
        P1IFG &= ~BIT0;
        // S1 IFG cleared
        // GPIO_clearInterrupt(ZCR_PORT,ZCR_PIN);
    }
}

void hlw8012_initPin()
{
    P1DIR &= ~BIT1;
    // P1REN |= BIT1;       //pull enable
    // P1OUT |= BIT1;       //pull up
    P1IE |= BIT1;           //interrupt enable
    P1IES |= BIT1;          //high to low
    P1IFG &= ~BIT1;         //clear flag
    
    // Enable S1 internal resistance as pull-Up resistance
    // GPIO_setAsInputPinWithPullUpResistor(CF_PORT,CF_PIN);
    // S1 interrupt enabled
    // GPIO_enableInterrupt(CF_PORT,CF_PIN);
    // S1 Hi/Lo edge
    // GPIO_selectInterruptEdge(CF_PORT,CF_PIN,GPIO_HIGH_TO_LOW_TRANSITION);
    // S1 IFG cleared
    // GPIO_clearInterrupt(CF_PORT,CF_PIN);

    // hlw8012_setResistors(CURRENT_RESISTOR, VOLTAGE_RESISTOR_UPSTREAM, VOLTAGE_RESISTOR_DOWNSTREAM);
}

uint32_t hlw8012_getEnergy_pulseCnt() 
{
    return _pulse_count;
}

void hlw8012_resetEnergy() 
{
    _pulse_count = 0;
    _pulse_count_old = 0;
}

void Flash_setStateThreshold(bool state)
{
    _enable_threshold = (uint8_t)state;
    FRAMCtl_write8((uint8_t*)&_enable_threshold, (uint8_t*)(THRESHOLD_ADR), sizeof(_enable_threshold));
}

void Flash_setThreshold(uint32_t value)
{
    _threshold_detect = value;
    FRAMCtl_write32((uint32_t*)&_threshold_detect, (uint32_t*)(THRESHOLD_ADR + 2), 1);
}

void checkPulseOverThreshold()
{
    if (_enable_threshold)
    {
        static uint32_t _pulse_count_temp;
        _pulse_count_temp = abs(_pulse_count - _pulse_count_old);
        if (_pulse_count_temp > _threshold_detect)
        {
            if (_noti_count == 0) {
                espUart_sendInfoThreshold(UPPER_THRESHOLD, _pulse_count_temp);
                _noti_count = 1;
            }
        }
        else 
        {
            if (_noti_count == 1) {
                espUart_sendInfoThreshold(LOWER_THRESHOLD, _pulse_count_temp);
                _noti_count = 0;
            }
        }
    }
    _pulse_count_old = _pulse_count;
}

void hlw8012_task()
{
    static uint32_t lastTimeUpdate = 0;
    if ((uint32_t)(g_sysTime - lastTimeUpdate) > 5000)
    {
        lastTimeUpdate = g_sysTime;
        checkPulseOverThreshold();
    }
}

/***********************************************/
