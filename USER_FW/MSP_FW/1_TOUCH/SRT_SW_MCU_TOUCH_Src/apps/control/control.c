/**
 ******************************************************************************
 * @file    control.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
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
 * Definitions
 ******************************************************************************/
#define RELAY1_ON           P2OUT |= BIT5
#define RELAY1_OFF          P2OUT &= ~BIT5

#define LED_BLUE_OFF        P1OUT |= BIT3
#define LED_BLUE_ON         P1OUT &= ~BIT3
#define LED_RED_OFF         P1OUT |= BIT2
#define LED_RED_ON          P1OUT &= ~BIT2

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool call_switch;
extern bool touchIsLock;
extern bool _enable_threshold;
extern volatile uint32_t g_sysTime;
extern volatile uint32_t _threshold_detect;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool relayState[RELAY_IDX_NUM] = {false};
bool relayStateExpect[RELAY_IDX_NUM] = {false};
bool needUpdateEsp[RELAY_IDX_NUM] = {false};
bool updateEsp[RELAY_IDX_NUM] = {false};
bool needUpdateEnergy = false;
uint8_t mode_switch = 0;
uint8_t write_stateSwitch[BUTTON_NUM] = {0};
uint8_t write_stateLocktouch = 0;
uint8_t *read_modeSwitch = (uint8_t*)(BEGIN_ADR);
uint8_t *read_stateSwitch = (uint8_t*)(BEGIN_ADR + 2);
uint8_t *read_stateLocktouch = (uint8_t*)(BEGIN_ADR + 4);
uint8_t *read_stateThreshold = (uint8_t*)(THRESHOLD_ADR);
uint32_t *read_threshold = (uint32_t*)(THRESHOLD_ADR + 2);
uint32_t timeLastZCR = 0;
uint32_t lastTimeControl[RELAY_IDX_NUM] = {0};
volatile uint32_t count_timer = 0;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void control_turnAllLed(bool isOn);

/*******************************************************************************
 * Code
 ******************************************************************************/
void checkInfoSwitch()
{
    mode_switch = *read_modeSwitch;
    if (mode_switch > 2)
    {
        Flash_setStateMode(2);
        Flash_setStateSwitch(false);
        Flash_setStateLocktouch(false);
        Flash_setStateThreshold(true);
        Flash_setThreshold(25);
    }

    switch (mode_switch)
    {
        case ALWAY_OFF:
            control_espSetSwitchState(1, 0, true);
            break;
        case ALWAY_ON:
            control_espSetSwitchState(1, 1, true);
            break;
        default:
            control_espSetSwitchState(1, *read_stateSwitch, true);
            touchIsLock = (bool)*read_stateLocktouch;
            break;
    }

    _enable_threshold = (bool)*read_stateThreshold;
    _threshold_detect = *read_threshold;
}

void Flash_setStateMode(uint8_t value)
{
    mode_switch = value;
    FRAMCtl_write8((uint8_t*)&mode_switch, (uint8_t*)(BEGIN_ADR), sizeof(mode_switch));
}

void Flash_setStateSwitch(bool state)
{
    write_stateSwitch[BTN_ID_1] = (uint8_t)state;
    FRAMCtl_write8((uint8_t*)&write_stateSwitch[BTN_ID_1], (uint8_t*)(BEGIN_ADR + 2), sizeof(write_stateSwitch[BTN_ID_1]));
}

void Flash_setStateLocktouch(bool state)
{
    write_stateLocktouch = (uint8_t)state;
    FRAMCtl_write8((uint8_t*)&write_stateLocktouch, (uint8_t*)(BEGIN_ADR + 4), sizeof(write_stateLocktouch));
}

void control_turnRelay(bool isOn)
{
    if (isOn)
    {
        RELAY1_ON;
    }
    else 
    {
        RELAY1_OFF;
    }
}

void control_turnLedBtn(bool isOn)
{
    if (isOn)
    {
        LED_RED_OFF; 
        LED_BLUE_ON;
    }
    else 
    {
        LED_RED_ON; 
        LED_BLUE_OFF;
    }
}

void control_turnAllLed(bool isOn)
{
    if (isOn)
    {
        LED_RED_OFF; 
        LED_BLUE_ON;
    }
    else 
    {
        LED_RED_ON; 
        LED_BLUE_OFF;
    }
}

void control_checkControlRelay()    //in isr 1ms
{
    uint8_t i = RELAY_IDX_1;

    if (relayStateExpect[i] != relayState[i])
    {
        if (((((uint32_t)(g_sysTime - timeLastZCR)) > 13) && ((uint32_t)(g_sysTime - timeLastZCR)) < 15)        //turn after 1cycle 20ms: 15ms + 5ms(delayRelay)
                                            || (((uint32_t)(g_sysTime - lastTimeControl[i])) > 100))            //hoac timeout do loi ZCR
        {
            relayState[i] = relayStateExpect[i];
            Flash_setStateSwitch(relayState[i]);
            control_turnRelay(relayState[i]);
            control_turnLedBtn(relayState[i]);
            needUpdateEsp[i] = updateEsp[i];
            if (relayState[i] == false)
            {
                needUpdateEnergy = true;
            }
        }
    }
}

void control_buttonToggleSetRelay(btn_id_t btn)
{
    relayStateExpect[BTN_ID_1] = !relayStateExpect[BTN_ID_1];
    lastTimeControl[BTN_ID_1] = g_sysTime;
    updateEsp[BTN_ID_1] = true;
}

void control_espSetSwitchState(uint8_t id, uint8_t state, bool ack)
{
    if (id != 1)
    {
        return;
    }

    lastTimeControl[RELAY_IDX_1] = g_sysTime;
    relayStateExpect[RELAY_IDX_1] = state;

    // neu bang hien tai thi update luon trang thai, neu khac thi se update khi control relay xong
    if (relayState[RELAY_IDX_1] == (bool)state)
    {
        needUpdateEsp[RELAY_IDX_1] = ack;
    }
    else
    {
        updateEsp[RELAY_IDX_1] = ack;
    }
}

void control_updateSwtichToEsp()
{
    uint8_t i = RELAY_IDX_1;

    if (needUpdateEsp[i])
    {
        needUpdateEsp[i] = false;
        updateEsp[i] = false;
        espUart_sendSwitchState(i+1, relayState[i]);
    }
    if (needUpdateEnergy)
    {
        needUpdateEnergy = false;
        espUart_sendEnergyRaw(hlw8012_getEnergy_pulseCnt());
    }
}

void control_setNeedUpAllSwitch()
{
    espUart_sendButtonTouch(1, relayState[RELAY_IDX_1]);
}

void control_callSwitchFromEsp()
{
    uint8_t count_blink = 0;

    while (call_switch)
    {
        if (count_timer == 0)
        {
            count_timer = g_sysTime;
        }
        else if((g_sysTime - count_timer) > 200)
        {
            control_turnAllLed(true);
            if ((g_sysTime - count_timer) > 400)
            {
                count_blink++;
                count_timer = g_sysTime;;
            }
        }
        else
        {
            control_turnAllLed(false);
        }
        if (count_blink == 10) break;
    }

    call_switch = false;
    count_blink = 0;
    count_timer = 0;

    control_turnLedBtn(relayState[RELAY_IDX_1]);
}

void control_task() //10ms
{
    control_updateSwtichToEsp();
}

/***********************************************/
