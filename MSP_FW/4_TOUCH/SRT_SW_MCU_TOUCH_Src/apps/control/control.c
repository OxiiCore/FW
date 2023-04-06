/*
 * control.c
 *
 *  Created on: Apr 21, 2022
 *      Author: tranq
 *      Editor: NguyenTienHung
 */
#include "control.h"
#include "espUart.h"
#include "userGpio.h"
#include "flashHande.h"

extern bool g_ioTestEn;

// Bit
#define UTY_GET_BIT(n,k)    ((n>>k) & 0x01)
#define UTY_SET_BIT(n,k)    (n |= (0x01<<k))
#define UTY_CLEAR_BIT(n,k)  (n &= ~(0x01<<k))
#define UTY_TOGGLE_BIT(n,k) (n ^= (0x01<<k))


#define BLOCK_LED_BLUE_ON  (P2OUT |= BIT2)
#define BLOCK_LED_BLUE_OFF  (P2OUT &= ~BIT2)

#define HC595_DS_1  (P1OUT |= BIT1)
#define HC595_DS_0  (P1OUT &= ~BIT1)
#define HC595_STCP_1    (P1OUT |= BIT3)
#define HC595_STCP_0    (P1OUT &= ~BIT3)
#define HC595_SHCP_1    (P1OUT |= BIT2)
#define HC595_SHCP_0    (P1OUT &= ~BIT2)

uint32_t timeLastZCR = 0;
extern volatile uint32_t g_sysTime;
extern uint8_t wifiState;
bool isErrorBlink = false;
bool ledErrorIsOn = false;
bool blueIsOn = true;
uint32_t lastTimeErrorBlink = 0;
uint32_t lastTimeControl[RELAY_IDX_NUM] = {0,0,0,0};
extern bool call_switch;
volatile uint32_t count_timer = 0;

bool relayState[RELAY_IDX_NUM] = {false, false, false, false};
bool relayStateExpect[RELAY_IDX_NUM] = {false, false, false, false};
bool needUpdateEsp[RELAY_IDX_NUM] = {false, false, false, false};
static uint8_t s_value595 = 0b00000000;
void control_turnAllLed(bool isOn);
void control_turnAllRelay(bool isOn);
void control_checkLedInWifiConfig();
//out 595 onto model
void control_serial595()    //200us
{
   int8_t i = 0;
   for(i = 7; i >= 0; i--)
   {
       if((s_value595 & (1<<i)) != 0)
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
    uint8_t mapRelayBit[RELAY_IDX_NUM] = {4,5,7,6};
    if(isOn)
    {
        UTY_SET_BIT(s_value595, mapRelayBit[relayIdx]);
    }
    else
    {
        UTY_CLEAR_BIT(s_value595, mapRelayBit[relayIdx]);
    }
    control_serial595();
}
void control_turnLedBtn(led_idx_t ledIdx, bool isOn)
{
    uint8_t mapLedBit[LED_IDX_NUM] = {3,2,1,0};
    if(isOn)
    {
        UTY_SET_BIT(s_value595, mapLedBit[ledIdx]);
    }
    else
    {
        UTY_CLEAR_BIT(s_value595, mapLedBit[ledIdx]);
    }
    control_serial595();
}
void control_turnAllLed(bool isOn)
{
    uint8_t i = 0;
    for(i = 0; i < LED_IDX_NUM; i++)
    {
        control_turnLedBtn((led_idx_t)i, isOn);
    }
}
void control_turnAllRelay(bool isOn)
{
    uint8_t i = 0;
    for(i = 0; i < RELAY_IDX_NUM; i++)
    {
        control_turnRelay((relay_idx_t)i, isOn);
    }
}

void control_checkControlRelay() //in isr 1ms
{
    uint8_t i;
    for(i = 0; i < RELAY_IDX_NUM; i++)
    {
       if(relayStateExpect[i] != relayState[i])
       {
           if((((uint32_t)(g_sysTime - timeLastZCR)) > 14 && ((uint32_t)(g_sysTime - timeLastZCR)) < 16)   //turn after 1cycle 20ms: 15ms + 5ms(delayRelay)
                   || (((uint32_t)(g_sysTime - lastTimeControl[i])) > 100 && !g_ioTestEn))                         //hoac timeout do loi ZCR
           {
               relayState[i] = relayStateExpect[i];
               Flash_setStateSwitch(relayState[i], i, i*2 + 2);
               control_turnRelay((relay_idx_t)i, relayState[i]);
               control_turnLedBtn((led_idx_t)i, relayState[i]);
               needUpdateEsp[i] = true;
           }
       }
    }
}

void control_buttonToggetSetRelay(btn_id_t btn)
{
    relayStateExpect[btn] = !relayStateExpect[btn];
    lastTimeControl[btn] = g_sysTime;
}

void control_espSetSwitchState(uint8_t id, uint8_t state)  //id 1,2,3,4
{
    uint8_t i;
    for(i = 0; i < RELAY_IDX_NUM; i++)
    {
        if(i == (id-1))
        {
            lastTimeControl[i] = g_sysTime;
            relayStateExpect[i] = state;
            //neu bang hien tai thi van update, neu khac thi se up khi control relay xong
            if(relayState[i] == (bool)state)
            {
                needUpdateEsp[i] = true;
            }
        }
    }
}
void control_updateSwtichToEsp()
{
    uint8_t i = 0;
    for(i = 0; i < RELAY_IDX_NUM; i++)
    {
        if(needUpdateEsp[i])
        {
            needUpdateEsp[i] = false;
            espUart_sendSwitchState(i+1, relayState[i]);
        }
    }
}
void control_setNeedUpAllSwitch()
{
    uint8_t i = 0;
    for(i = 0; i < RELAY_IDX_NUM; i++)
    {
        needUpdateEsp[i] = true;
    }
}
void control_setErrorBlink(bool ledIsOn, bool blueOn)
{
    isErrorBlink = true;
    ledErrorIsOn = ledIsOn;
    blueIsOn = blueOn;
    lastTimeErrorBlink = g_sysTime;
}
void control_checkLedInWifiConfig()
{
    if(g_ioTestEn)
    {
        return;
    }
    static uint32_t timeBlink = 0;
//    static uint32_t timeOutBlink = 0;
    static bool isBlink = false;
    if(wifiState == WIFI_STATE_TO_MCU_CONFIG_CONNECT || wifiState == WIFI_STATE_TO_MCU_CONFIG)
    {
//        if((uint32_t)(g_sysTime - timeOutBlink) > 180000)
//        {
//            uint8_t i = 0;
//            for(i = 0; i < LED_IDX_NUM; i++)
//            {
//               control_turnLedBtn(i, relayState[i]);
//            }
//            return;
//        }
        if((uint32_t)(g_sysTime - timeBlink) > 400)
        {
            timeBlink = g_sysTime;
            control_turnAllLed(true);
        }
        else if((uint32_t)(g_sysTime - timeBlink) > 200)
        {
            control_turnAllLed(false);
        }
        isBlink = true;
    }
    else
    {
//        timeOutBlink = g_sysTime;
        if(isBlink == true)
        {
            isBlink = false;
            uint8_t i = 0;
            for(i = 0; i < LED_IDX_NUM; i++)
            {
                control_turnLedBtn((led_idx_t)i, relayState[i]);
            }
        }

        //for led error
        if(isErrorBlink)
        {
            if(blueIsOn)
            {
                BLOCK_LED_BLUE_ON;
            }
            else
            {
                BLOCK_LED_BLUE_OFF;
            }
            control_turnAllLed(!ledErrorIsOn);
            if((uint32_t)(g_sysTime - lastTimeErrorBlink) > 3000) //esp k dieu khien nua
            {
                isErrorBlink = false;
                uint8_t i = 0;
                for(i = 0; i < LED_IDX_NUM; i++)
                {
                   control_turnLedBtn((led_idx_t)i, relayState[i]);
                }
                BLOCK_LED_BLUE_ON;
                blueIsOn = true;
            }
        }
    }
}
void control_initStateOutput()
{
    int8_t i = 0;
    for(i = 7; i >= 0; i--)
    {
       if((s_value595 & (1<<i)) != 0)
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
void control_callSwitchFromEsp()
{
    int relay_ID, count_blink = 0;
    while(call_switch){
        if (count_timer == 0)
        {
            count_timer = g_sysTime;
        }
        else if((g_sysTime - count_timer) > 300)
        {
            control_turnAllLed(true);
            if ((g_sysTime - count_timer) > 600)
            {
                count_blink++;
                count_timer = g_sysTime;;
            }
        }
        else
        {
            control_turnAllLed(false);
        }
        if (count_blink == 8)
        {
            call_switch = false;
            count_blink = 0;
            count_timer = 0;
            for (relay_ID = 0; relay_ID < RELAY_IDX_NUM; relay_ID++)
            {
                control_turnLedBtn(relay_ID, relayState[relay_ID]);
            }
        }
    }
}
void control_task() //10ms
{
    control_checkLedInWifiConfig();
    control_updateSwtichToEsp();
}
