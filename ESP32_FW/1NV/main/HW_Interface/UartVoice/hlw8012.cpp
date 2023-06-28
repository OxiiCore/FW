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
 * Extern Variables
 ******************************************************************************/
extern uint32_t timeSetPowerThreshold;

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

void hlw8012_setPowerThreshold(uint8_t state, uint32_t threshold)
{
    if ((state == 1) && (threshold == 1))       // set trạng thái khi thiết bị đang on
    {
        calculateThreshold = true;
        _state_pulseDevice = 1;
        uartVoice_sendGetEnergy();
    }
    else if ((state == 1) && (threshold == 0))      // set trạng thái khi thiết bị đang off
    {
        calculateThreshold = true;
        _state_pulseDevice = 0;
        uartVoice_sendGetEnergy();
    }
    else if (state == 0)        // disable detect power
    {
        char buf1[100] = "";
        char buf2[200] = "";
        power_threshold.state_active = 0;
        FlashHandler_savePowerThreshold();
        printf("_enable_threshold: %d, _threshold_detect: %d\n", power_threshold.state_active, power_threshold.threshold_detect);
        sprintf(buf1, "[CP," PROPERTY_SET_PWR_THRESHOLD ",%d:%d]", power_threshold.state_active, power_threshold.threshold_detect);
        uartVoice_sendMeassage(buf1);
        sprintf(buf2, "{\"active\":%d,\"threshold\":%d}", power_threshold.state_active, power_threshold.threshold_detect);
        MQTT_PublishDataCommon(buf2, PROPERTY_SET_PWR_THRESHOLD);
    }
}

void hlw8012_processInfoThreshold(uint8_t state, uint32_t pulse)
{
    if (state == 2 || state == 3)       // state 2: upper threshold, state 3: lower threshold
    {
        if (state == 2) info_thresholdCurrent.state = 1;
        else info_thresholdCurrent.state = 0;
        info_thresholdCurrent.value = pulse;
        FlashHandler_saveStateThreshold();

        hlw8012_reportStateThreshold();
    }
}

void hlw8012_reportStateThreshold()
{
    char buf[100] = "";
    sprintf(buf, "{\"state\":%d,\"value\":%d}", info_thresholdCurrent.state, info_thresholdCurrent.value);
    MQTT_PublishDataCommon(buf, PROPERTY_INFO_PWR_THRESHOLD);
}

void hlw8012_calculatePowerThreshold(uint32_t pulse)
{
    if (calculateThreshold && (count_setThreshold == 0))        // bắt đầu tính ngưỡng phát hiện xung
    {
        if ((_state_pulseDevice == 1) && (count_getPulse == 0))     // bắt đầu tính xung thiết bị phải đc bật
        {
            rangePulse[0] = pulse;
            printf("pulse_begin: %d\n", rangePulse[0]);
            count_getPulse = 1;
        }
        else if ((_state_pulseDevice == 1) && (count_getPulse == 1))
        {
            rangePulse[1] = pulse;
            printf("pulse_end: %d\n", rangePulse[1]);
            count_getPulse = 2;
        }
        else        // nếu trạng thái cài đặt là tắt sẽ báo không hợp lệ
        {
            calculateThreshold = false;
            timeSetPowerThreshold = 0;
            printf("set power threshold invalid\n");
            char buf1[100] = "{\"active\":-1,\"threshold\":-1,\"value\":-1}";
            MQTT_PublishDataCommon(buf1, PROPERTY_SET_PWR_THRESHOLD);
            return;
        }

        if (count_getPulse == 2)        // kết thúc quá trình tính xung khi thiết bị bật
        {
            _pulse_device_on = abs(rangePulse[1] - rangePulse[0]);
            printf("pulse when device on: %d\n", _pulse_device_on);
            count_getPulse = 0;
            count_setThreshold = 1;
            calculateThreshold = false;
            timeSetPowerThreshold = 0;
            char buf2[100] = "{\"active\":1,\"threshold\":1,\"value\":\"none\"}";
            MQTT_PublishDataCommon(buf2, PROPERTY_SET_PWR_THRESHOLD);
        }
    }
    else if (calculateThreshold && (count_setThreshold == 1))
    {
        if ((_state_pulseDevice == 0) && (count_getPulse == 0))     // bắt đầu tính xung khi thiết bị tắt
        {
            rangePulse[0] = pulse;
            printf("pulse_begin: %d\n", rangePulse[0]);
            count_getPulse = 1;
        }
        else if ((_state_pulseDevice == 0) && (count_getPulse == 1))
        {
            rangePulse[1] = pulse;
            printf("pulse_end: %d\n", rangePulse[1]);
            count_getPulse = 2;
        }
        else        // nếu trạng thái cài đặt là bật sẽ báo không hợp lệ
        {
            calculateThreshold = false;
            timeSetPowerThreshold = 0;
            printf("set power threshold invalid\n");
            char buf1[100] = "{\"active\":-1,\"threshold\":-1,\"value\":-1}";
            MQTT_PublishDataCommon(buf1, PROPERTY_SET_PWR_THRESHOLD);
            return;
        }

        if (count_getPulse == 2)        // kết thúc quá trình tính xung khi thiết bị tắt
        {
            _pulse_device_off = abs(rangePulse[1] - rangePulse[0]);
            printf("pulse when device off: %d\n", _pulse_device_off);
            count_getPulse = 0;
            count_setThreshold = 2;
            calculateThreshold = false;
            timeSetPowerThreshold = 0;
        }
    }

    if(count_setThreshold == 2)     // kết thúc toàn bộ quá trình
    {
        char buf1[100] = "";
        char buf2[200] = "";

        power_threshold.state_active = 1;
        // số xung trung bình trong 1s
        power_threshold.threshold_detect = ((_pulse_device_on + _pulse_device_off)/(TIME_OUT_SET_THRESHOLD/1000))/2;
        printf("pulse average 1s: %d \n", power_threshold.threshold_detect);
        // số xung trung bình trong 5s
        power_threshold.threshold_detect *= 5; 
        printf("pulse average 5s: %d \n", power_threshold.threshold_detect);
        FlashHandler_savePowerThreshold();

        printf("_enable_threshold: %d, _threshold_detect: %d\n", power_threshold.state_active, power_threshold.threshold_detect);
        sprintf(buf1, "[CP," PROPERTY_SET_PWR_THRESHOLD ",%d:%d]", power_threshold.state_active, power_threshold.threshold_detect);
        uartVoice_sendMeassage(buf1);
        sprintf(buf2, "{\"active\":1,\"threshold\":0,\"value\":%d}", power_threshold.threshold_detect);
        MQTT_PublishDataCommon(buf2, PROPERTY_SET_PWR_THRESHOLD);
        count_setThreshold = 0;
    }
}

/***********************************************/