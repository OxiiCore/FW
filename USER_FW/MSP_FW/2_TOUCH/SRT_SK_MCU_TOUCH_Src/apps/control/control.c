/**
 ******************************************************************************
 * @file    control.c
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "control.h"
#include "espUart.h"
#include "userGpio.h"
#include "hlw8012.h"
#include "framctl.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool touchIsLock;
extern bool _enable_threshold;
extern volatile uint32_t g_sysTime;
extern volatile uint32_t _threshold_detect;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool needUpdateEnergy = false;
uint8_t write_stateLocktouch = 0;
uint8_t *read_stateLocktouch = (uint8_t*)(BEGIN_ADR + 4);
uint8_t *read_stateThreshold = (uint8_t*)(THRESHOLD_ADR);
uint32_t *read_threshold = (uint32_t*)(THRESHOLD_ADR + 2);
uint32_t timeLastZCR = 0;
volatile uint32_t count_timer = 0;

/*******************************************************************************
 * Code
 ******************************************************************************/
void checkInfoSocket()
{
    // touchIsLock = (bool)*read_stateLocktouch;
    // _enable_threshold = (bool)*read_stateThreshold;
    // _threshold_detect = *read_threshold;
}

void Flash_setStateLocktouch(bool state)
{
    write_stateLocktouch = (uint8_t)state;
    FRAMCtl_write8((uint8_t*)&write_stateLocktouch, (uint8_t*)(BEGIN_ADR + 4), sizeof(write_stateLocktouch));
}

void control_updateSocketToEsp()
{
    if(needUpdateEnergy)
    {
        needUpdateEnergy = false;
        espUart_sendEnergyRaw(hlw8012_getEnergy_pulseCnt());
    }
}

void control_task() //10ms
{
    control_updateSocketToEsp();
}

/***********************************************/
