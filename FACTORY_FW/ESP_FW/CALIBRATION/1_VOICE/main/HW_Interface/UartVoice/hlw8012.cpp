#include "hlw8012.h"
#include "FlashHandler.h"




uint32_t _power_multiplier = 11998588;//nhan them calib 1.16 // 10343611;   // Unit: us/W ~ 10s/W ~ 1s/10W ... f cang cao thi power cang lon

uint32_t hlw8012_getEnergy_Ws(uint32_t _pulse_count) {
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