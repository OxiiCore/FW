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
#include "framctl.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define UTY_GET_BIT(n,k)        ((n>>k) & 0x01)
#define UTY_SET_BIT(n,k)        (n |= (0x01<<k))
#define UTY_CLEAR_BIT(n,k)      (n &= ~(0x01<<k))
#define UTY_TOGGLE_BIT(n,k)     (n ^= (0x01<<k))

#define RELAY1_ON               P1OUT |= BIT6
#define RELAY1_OFF              P1OUT &= ~BIT6
#define RELAY2_ON               P2OUT |= BIT3
#define RELAY2_OFF              P2OUT &= ~BIT3
#define RELAY3_ON               P2OUT |= BIT0
#define RELAY3_OFF              P2OUT &= ~BIT0
#define RELAY4_ON               P2OUT |= BIT1
#define RELAY4_OFF              P2OUT &= ~BIT1

#define HC595_DS_1              (P2OUT |= BIT4)
#define HC595_DS_0              (P2OUT &= ~BIT4)
#define HC595_STCP_1            (P2OUT |= BIT6)
#define HC595_STCP_0            (P2OUT &= ~BIT6)
#define HC595_SHCP_1            (P2OUT |= BIT5)
#define HC595_SHCP_0            (P2OUT &= ~BIT5)

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool call_switch;
extern bool touchIsLock;
extern volatile uint32_t g_sysTime;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool relayState[RELAY_IDX_NUM] = {false, false, false, false};
bool relayStateExpect[RELAY_IDX_NUM] = {false, false, false, false};
bool needUpdateEsp[RELAY_IDX_NUM] = {false, false, false, false};
bool updateEsp[RELAY_IDX_NUM] = {false, false, false, false};
static uint8_t s_value595 = 0b01010101;     // G4 R4 G3 R3 G2 R2 G1 R1
uint8_t mode_switch = 0;
uint8_t write_stateSwitch[BUTTON_NUM] = {0,0,0,0};
uint8_t write_stateLocktouch = 0;
uint8_t *read_modeSwitch = (uint8_t*)(BEGIN_ADR);
uint8_t *read_stateSwitch[BUTTON_NUM] = {(uint8_t*)(BEGIN_ADR + 2),(uint8_t*)(BEGIN_ADR + 4),(uint8_t*)(BEGIN_ADR + 6),(uint8_t*)(BEGIN_ADR + 8)};
uint8_t *read_stateLocktouch = (uint8_t*)(BEGIN_ADR + 10);
uint32_t timeLastZCR = 0;
uint32_t lastTimeControl[RELAY_IDX_NUM] = {0,0,0,0};
volatile uint32_t count_timer = 0;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void control_turnAllLed(bool isOn);
void control_turnAllRelay(bool isOn);

/*******************************************************************************
 * Code
 ******************************************************************************/
void checkInfoSwitch()
{
    uint8_t i, j;
    mode_switch = *read_modeSwitch;
    if (mode_switch > 2)
    {
        Flash_setStateMode(2);
        for (i = 0; i < BUTTON_NUM; i++)
        {
            Flash_setStateSwitch(false, i, i*2 + 2);
        }
        Flash_setStateLocktouch(false);
    }

    switch (mode_switch)
    {
        case ALWAY_OFF:
            for (j = 0; j < BUTTON_NUM; j++)
            {
                control_espSetSwitchState(j + 1, 0, true);
            }
            break;
        case ALWAY_ON:
            for (j = 0; j < BUTTON_NUM; j++)
            {
                control_espSetSwitchState(j + 1, 1, true);
            }
            break;
        default:
            for (j = 0; j < BUTTON_NUM; j++)
            {
                control_espSetSwitchState(j + 1, *read_stateSwitch[j], true);
            }
            touchIsLock = (bool)*read_stateLocktouch;
            break;
    }
}

void Flash_setStateMode(uint8_t value)
{
    mode_switch = value;
    FRAMCtl_write8((uint8_t*)&mode_switch, (uint8_t*)(BEGIN_ADR), sizeof(mode_switch));
}

void Flash_setStateSwitch(bool state, uint8_t btId, uint8_t adr)
{
    write_stateSwitch[btId] = (uint8_t)state;
    FRAMCtl_write8((uint8_t*)&write_stateSwitch[btId], (uint8_t*)(BEGIN_ADR + adr), sizeof(write_stateSwitch[btId]));
}

void Flash_setStateLocktouch(bool state)
{
    write_stateLocktouch = (uint8_t)state;
    FRAMCtl_write8((uint8_t*)&write_stateLocktouch, (uint8_t*)(BEGIN_ADR + 10), sizeof(write_stateLocktouch));
}

void control_serial595()    //200us
{
    int8_t i = 0;

    for (i = 0; i < 8; i++)
    {
        if ((s_value595 & (1<<i)) != 0)
        {
            HC595_DS_1;
        }
        else
        {
            HC595_DS_0;
        }
        HC595_SHCP_0;
        HC595_SHCP_1;
    }
    HC595_STCP_0;
    HC595_STCP_1;
}

void control_turnRelay(relay_idx_t relayIdx, bool isOn)
{
    switch (relayIdx)
    {
        case RELAY_IDX_1:
            if (isOn) RELAY1_ON;
            else RELAY1_OFF;
            break;
        case RELAY_IDX_2:
            if (isOn) RELAY2_ON;
            else RELAY2_OFF;
            break;
        case RELAY_IDX_3:
            if (isOn) RELAY3_ON;
            else RELAY3_OFF;
            break;
        case RELAY_IDX_4:
            if (isOn) RELAY4_ON;
            else RELAY4_OFF;
            break;
    }
}

void control_turnLedBtn(led_idx_t ledIdx, bool isOn)
{
    uint8_t map_led_bit_off[LED_IDX_NUM] = {0,2,4,6};
    uint8_t map_led_bit_on[LED_IDX_NUM] = {1,3,5,7};

    if (isOn)
    {
        UTY_SET_BIT(s_value595, map_led_bit_on[ledIdx]);
        UTY_CLEAR_BIT(s_value595, map_led_bit_off[ledIdx]);
    }
    else
    {
        UTY_SET_BIT(s_value595, map_led_bit_off[ledIdx]);
        UTY_CLEAR_BIT(s_value595, map_led_bit_on[ledIdx]);
    }
    control_serial595();
}

void control_turnAllLed(bool isOn)
{
    uint8_t i = 0;

    for (i = 0; i < LED_IDX_NUM; i++)
    {
        control_turnLedBtn((led_idx_t)i, isOn);
    }
}

void control_turnAllRelay(bool isOn)
{
    uint8_t i = 0;

    for (i = 0; i < RELAY_IDX_NUM; i++)
    {
        control_turnRelay((relay_idx_t)i, isOn);
    }
}

void control_checkControlRelay() //in isr 1ms
{
    uint8_t i;

    for (i = 0; i < RELAY_IDX_NUM; i++)
    {
        if (relayStateExpect[i] != relayState[i])
        {
            if ((((uint32_t)(g_sysTime - timeLastZCR)) > 14 && ((uint32_t)(g_sysTime - timeLastZCR)) < 16)          //turn after 1cycle 20ms: 15ms + 5ms(delayRelay)
                                                || (((uint32_t)(g_sysTime - lastTimeControl[i])) > 100))            //hoac timeout do loi ZCR
            {
                relayState[i] = relayStateExpect[i];
                Flash_setStateSwitch(relayState[i], i, i*2 + 2);
                control_turnRelay((relay_idx_t)i, relayState[i]);
                control_turnLedBtn((led_idx_t)i, relayState[i]);
                needUpdateEsp[i] = updateEsp[i];
            }
        }
    }
}

void control_buttonToggleSetRelay(btn_id_t btn)
{
    relayStateExpect[btn] = !relayStateExpect[btn];
    lastTimeControl[btn] = g_sysTime;
    updateEsp[btn] = true;
}

void control_espSetSwitchState(uint8_t id, uint8_t state, bool ack)
{
    uint8_t i;

    for (i = 0; i < RELAY_IDX_NUM; i++)
    {
        if (i == (id-1))
        {
            lastTimeControl[i] = g_sysTime;
            relayStateExpect[i] = state;

            // neu bang hien tai thi update luon trang thai, neu khac thi se update khi control relay xong
            if (relayState[i] == (bool)state)
            {
                needUpdateEsp[i] = ack;
            }
            else
            {
                updateEsp[i] = ack;
            }
        }
    }
}

void control_updateSwtichToEsp()
{
    uint8_t i = 0;

    for (i = 0; i < RELAY_IDX_NUM; i++)
    {
        if (needUpdateEsp[i])
        {
            needUpdateEsp[i] = false;
            updateEsp[i] = false;
            espUart_sendSwitchState(i+1, relayState[i]);
        }
    }
}

void control_setNeedUpAllSwitch()
{
    uint8_t i = 0;
    
    for (i = 0; i < RELAY_IDX_NUM; i++)
    {
        espUart_sendButtonTouch(i+1, relayState[i]);
    }
}

void control_initLedOutput()
{
    control_serial595();
}

void control_callSwitchFromEsp()
{
    uint8_t relay_ID, count_blink = 0;
    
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
                count_timer = g_sysTime;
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
    
    for (relay_ID = 0; relay_ID < RELAY_IDX_NUM; relay_ID++)
    {
        control_turnLedBtn((led_idx_t)relay_ID, relayState[relay_ID]);
    }
}

void control_task() //10ms
{
    control_updateSwtichToEsp();
}

/***********************************************/
