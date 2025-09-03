/**
 ******************************************************************************
 * @file    hlw8012.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "hlw8012.h"
#include "FlashHandler.h"
#include "SMT_Protocol.h"
#include "UartTouch.h"
#include "MqttHandler.h"
#include "timeCheck.h"
#include "BLE_Mesh_handler.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define THRESHOLD_ON 1
#define THRESHOLD_OFF 0

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern uint8_t g_switchState[4];
extern uint32_t timeSetPowerThreshold;
extern struct tm timeLocal;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool calculateThreshold = false;
uint8_t count_setThreshold = 0;
uint8_t count_getPulse = 0;
uint8_t _state_pulseDevice = 0;
int32_t rangePulse[2] = {0, 0};
uint32_t _pulse_device_on = 0;
uint32_t _pulse_device_off = 0;
uint32_t _power_multiplier = 11998588;      // nhan them calib 1.16 // 10343611;   // Unit: us/W ~ 10s/W ~ 1s/10W ... f cang cao thi power cang lon
info_pwrThreshold power_threshold;
threshold_current info_thresholdCurrent;
jobPowerDaily powerDaily_hour[MAX_POWER_DAILY_HOUR], powerDaily_day[MAX_POWER_DAILY_DAY];

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
uint32_t hlw8012_getEnergy_Ws(uint32_t _pulse_count) 
{
    /*
    Pulse count is directly proportional to energy:
    P = m*f (m=power multiplier, f = Frequency)
    f = N/t (N=pulse count, t = time)
    E = P*t = m*N  (E=energy)
    */
    //code mau la ngat 2 suon nen T = 2*pulsewidth, o day chi ngat 1 suon nen T = pulsewidth
    // return _pulse_count * _power_multiplier / 1000000 / 2;

    return (uint32_t)((uint64_t)_pulse_count * _power_multiplier / 1000000);

}

bool hlw8012_correctPowerMutiplier(uint32_t currentEnergy, uint32_t refEnergy)
{
    _power_multiplier = (uint32_t)((uint64_t)_power_multiplier *  currentEnergy/ refEnergy);
    if(FlashHandler_savePowerMutiplier())
    {
        return true;
    }
    return false;
}

bool hlw8012_setPowerMultiplierPercent(double percent)
{
    // if(percent > 1500 || percent < 500)
    // {
    //     return;
    // }
    uint32_t cur = (uint32_t)(percent*100);
    printf("perent: %d.%d\n", cur/100, cur%100);
    return hlw8012_correctPowerMutiplier(cur, 10000);
}

uint32_t hlw8012_getPowerMutiplier()
{
    return _power_multiplier;
}

/*******************************************************************************
 * Flash Functions
 ******************************************************************************/
void FlashHandler_hlw8012FlashInit()
{
    // nhận hệ số công suất
    if(!FlashHandler_getPowerMutiplier())
    {
        FlashHandler_savePowerMutiplier();
    }
}

/***********************************************/