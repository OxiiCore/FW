/*
 * hlw8012.c
 *
 *  Created on: Mar 2, 2022
 *      Author: tranq
 *      Editor: NguyenTienHung
 */
#include "hlw8012.h"
#include "control.h"
#include "userGpio.h"
// These are the nominal values for the resistors in the circuit
#define CURRENT_RESISTOR                0.001
#define VOLTAGE_RESISTOR_UPSTREAM       ( 2280000 ) // Real: 5 * 470000 = 2280k
#define VOLTAGE_RESISTOR_DOWNSTREAM     ( 1000 ) // Real 1.009k
#define PULSE_TIMEOUT       2000000
volatile uint32_t _last_cf_interrupt = 0;
volatile uint32_t _last_cf1_interrupt = 0;
volatile uint32_t _first_cf1_interrupt = 0;

uint32_t _pulse_timeout = PULSE_TIMEOUT;    //Unit: us
volatile uint32_t _voltage_pulse_width = 0; //Unit: us
volatile uint32_t _current_pulse_width = 0; //Unit: us
volatile uint32_t _power_pulse_width = 0;   //Unit: us
volatile uint32_t _pulse_count = 0;
uint32_t _power;


//double _current_multiplier; // Unit: us/A
//double _voltage_multiplier; // Unit: us/V

// = 1000000 * 128 * Vref * Vref * ((Rvu+Rvd)/Rvd) / (Ri) / 48 / fosc
// = 1000000 * 128 * 2.43 * 2.43 * ((5*470k+1k)/1k) / (0.001) / 48 / 3579000
uint32_t _power_multiplier = 11998588;//nhan them calib 1.16 // 10343611;   // Unit: us/W ~ 10s/W ~ 1s/10W ... f cang cao thi power cang lon
//double _current_resistor = R_CURRENT;
//double _voltage_resistor = R_VOLTAGE;
extern volatile uint32_t g_sysTimeUs;
extern volatile uint32_t g_sysTime;


//void hlw8012_setResistors(double current, double voltage_upstream, double voltage_downstream);
void hlw8012_calculateDefaultMultipliers();
extern uint32_t timeLastZCR;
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
        //interrupt CF
           _power_pulse_width = g_sysTimeUs - _last_cf_interrupt;
           _last_cf_interrupt = g_sysTimeUs;
           _pulse_count++;
           P1IFG &= ~BIT1;
          //S1 IFG cleared
          //GPIO_clearInterrupt(CF_PORT,CF_PIN);
    }
    if(GPIO_getInterruptStatus(ZCR_PORT,ZCR_PIN))
    {
        timeLastZCR = g_sysTime;
        P1IFG &= ~BIT0;
    //    //S1 IFG cleared
    //    GPIO_clearInterrupt(ZCR_PORT,ZCR_PIN);
    }
}
void hlw8012_initPin()
{
    P1DIR &= ~BIT1;
//    P1REN |= BIT1;     //pull enable
//    P1OUT |= BIT1;    //pull up
    P1IE |= BIT1;      //interrupt enable
    P1IES |= BIT1;    //high to low
    P1IFG &= ~BIT1;    //clear flag
//       //Enable S1 internal resistance as pull-Up resistance
////       GPIO_setAsInputPinWithPullUpResistor(CF_PORT,CF_PIN);
//        //S1 interrupt enabled
//        GPIO_enableInterrupt(CF_PORT,CF_PIN);
//        //S1 Hi/Lo edge
//        GPIO_selectInterruptEdge(CF_PORT,CF_PIN,GPIO_HIGH_TO_LOW_TRANSITION);
//        //S1 IFG cleared
//        GPIO_clearInterrupt(CF_PORT,CF_PIN);

//        hlw8012_setResistors(CURRENT_RESISTOR, VOLTAGE_RESISTOR_UPSTREAM, VOLTAGE_RESISTOR_DOWNSTREAM);
}


uint32_t hlw8012_getActivePower()
{
    //check if over timeout return 0
    if((uint32_t)(g_sysTimeUs - _last_cf_interrupt) > PULSE_TIMEOUT)
    {
        _power_pulse_width = 0;
    }

    //code mau la ngat 2 suon nen T = 2*pulsewidth, o day chi ngat 1 suon nen T = pulsewidth
//    _power = (_power_pulse_width > 0) ? _power_multiplier / _power_pulse_width / 2 : 0;

    _power = (_power_pulse_width > 0) ? _power_multiplier / _power_pulse_width : 0;
    return _power;
}

uint32_t hlw8012_getEnergy_Ws() {
    /*
    Pulse count is directly proportional to energy:
    P = m*f (m=power multiplier, f = Frequency)
    f = N/t (N=pulse count, t = time)
    E = P*t = m*N  (E=energy)
    */
    //code mau la ngat 2 suon nen T = 2*pulsewidth, o day chi ngat 1 suon nen T = pulsewidth
//    return _pulse_count * _power_multiplier / 1000000 / 2;

    return (uint32_t)((uint64_t)_pulse_count * _power_multiplier / 1000000);

}
uint32_t hlw8012_getEnergy_pulseCnt() {
    //tam thoi chuyen sang esp tinh va luu ca gia tri calib sx
    return _pulse_count;

}
void hlw8012_resetEnergy() {
    _pulse_count = 0;
}
//void hlw8012_setResistors(double current, double voltage_upstream, double voltage_downstream) {
//    if (voltage_downstream > 0) {
//        _current_resistor = current;
//        _voltage_resistor = (voltage_upstream + voltage_downstream) / voltage_downstream;
//        hlw8012_calculateDefaultMultipliers();
//    }
//}
// These are the multipliers for current, voltage and power as per datasheet
// These values divided by output period (in useconds) give the actual value
// For power a frequency of 1Hz means around 12W
// For current a frequency of 1Hz means around 15mA
// For voltage a frequency of 1Hz means around 0.5V
//void hlw8012_calculateDefaultMultipliers() {
////    _current_multiplier = ( 1000000.0 * 512 * V_REF / _current_resistor / 24.0 / F_OSC );
////    _voltage_multiplier = ( 1000000.0 * 512 * V_REF * _voltage_resistor / 2.0 / F_OSC );
//    _power_multiplier = ( 1000000.0 * 128 * V_REF * V_REF * _voltage_resistor / _current_resistor / 48.0 / F_OSC );
//}


uint32_t g_energy = 0;
uint32_t g_power  = 0;
void hlw8012_task()
{
    static uint32_t lastTimeUpdate = 0;
    if((uint32_t)(g_sysTime - lastTimeUpdate) > 1000)
    {
        lastTimeUpdate = g_sysTime;
        //g_energy = hlw8012_getEnergy_Ws()/3600;
        //g_power = hlw8012_getActivePower();
    }
}
