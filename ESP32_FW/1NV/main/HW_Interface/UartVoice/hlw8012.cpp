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
#include "MKP_W_Protocol.h"
#include "UartVoice.h"
#include "MqttHandler.h"

/*******************************************************************************
 * Variables
 ******************************************************************************/
uint32_t _power_multiplier = 11998588;  //nhan them calib 1.16 // 10343611;   // Unit: us/W ~ 10s/W ~ 1s/10W ... f cang cao thi power cang lon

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

void hlw8012_setPowerThreshold(uint8_t state, uint32_t ws)
{
    if ((state == 0 || state == 1) && (ws >= 0))
    {
        char buf[100] = "";
        uint8_t _enable_threshold = state;
        uint32_t _threshold_detect = (uint32_t)((uint64_t)(ws * 1000000) / _power_multiplier);

        printf("_enable_threshold: %d, _threshold_detect: %d\n", _enable_threshold, _threshold_detect);
        sprintf(buf, "[CP," PROPERTY_SET_PWR_THRESHOLD ",%d:%d]", _enable_threshold, _threshold_detect);
        uartVoice_sendMeassage(buf);
        MQTT_PublishDataCommon("1", PROPERTY_SET_PWR_THRESHOLD);
    }
    else MQTT_PublishDataCommon("0", PROPERTY_SET_PWR_THRESHOLD);
}

void hlw8012_reportInfoThreshold(uint8_t state, uint32_t pulse)
{
    if (state == 2 || state == 3)
    {
        printf("state threshold: %s, value: %d\n", state == 2 ? "upper" : "lower", pulse);
        if (state == 2 ) MQTT_PublishDataCommon("1", PROPERTY_INFO_PWR_THRESHOLD);
        else MQTT_PublishDataCommon("0", PROPERTY_INFO_PWR_THRESHOLD);
    }
}

/***********************************************/