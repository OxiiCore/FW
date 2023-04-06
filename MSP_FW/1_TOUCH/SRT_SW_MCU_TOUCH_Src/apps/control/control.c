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
#include "hlw8012.h"
#include "flashHande.h"

uint32_t timeLastZCR = 0;
extern bool g_ioTestEn;
extern volatile uint32_t g_sysTime;
extern uint8_t wifiState;
uint32_t lastTimeControl[RELAY_IDX_NUM] = {0};


#define RELAY1_ON      P1OUT |= BIT6;
#define RELAY1_OFF      P1OUT &= ~BIT6;
#define RELAY2_ON      P1OUT |= BIT5;
#define RELAY2_OFF      P1OUT &= ~BIT5;

#define LED_BLUE_OFF      P1OUT |= BIT2;
#define LED_BLUE_ON      P1OUT &= ~BIT2;
#define LED_ORANGE_OFF      P1OUT |= BIT3;
#define LED_ORANGE_ON      P1OUT &= ~BIT3;



bool relayState[RELAY_IDX_NUM] = {false};
bool relayStateExpect[RELAY_IDX_NUM] = {false};
bool needUpdateEsp[RELAY_IDX_NUM] = {false};
bool needUpdateEnergy = false;

bool isErrorBlink = false;
bool ledErrorIsOn = false;
bool blueIsOn = true;
uint32_t lastTimeErrorBlink = 0;
bool needTurnOnForTestPower = false;
extern bool call_switch;
volatile uint32_t count_timer = 0;

void control_turnAllLed(bool isOn);
void control_checkLedInWifiConfig();

void control_turnRelay(bool isOn)
{
    if(isOn)
    {
        RELAY1_ON; RELAY2_ON;
    }
    else {
        RELAY1_OFF; RELAY2_OFF;
    }
}
void control_turnLedBtn(bool isOn)
{
    if(isOn)
    {
       LED_ORANGE_OFF; LED_BLUE_ON;
    }
    else {
        LED_ORANGE_ON; LED_BLUE_OFF;
    }
}
void control_turnAllLed(bool isOn)
{
    if(isOn)
    {
       LED_ORANGE_OFF; LED_BLUE_ON;
    }
    else {
        LED_ORANGE_ON; LED_BLUE_OFF;
    }
}

void control_checkControlRelay() //in isr 1ms
{
    uint8_t i = RELAY_IDX_1;

       if(relayStateExpect[i] != relayState[i])
       {
           if((((uint32_t)(g_sysTime - timeLastZCR)) > 13 && ((uint32_t)(g_sysTime - timeLastZCR)) < 15)   //turn after 1cycle 20ms: 15ms + 5ms(delayRelay)
                  || (((uint32_t)(g_sysTime - lastTimeControl[i])) > 100 && !g_ioTestEn) || needTurnOnForTestPower)                          //hoac timeout do loi ZCR
           {
               relayState[i] = relayStateExpect[i];
               Flash_setStateSwitch(relayState[i]);
               control_turnRelay(relayState[i]); //bat relay 1
               control_turnLedBtn(relayState[i]);//dieu khien led btn id 3
               needUpdateEsp[i] = true;
               if(relayState[i] == false)
               {
                   if(!g_ioTestEn)
                   {
                       needUpdateEnergy = true;
                   }
               }
           }
       }
}

void control_buttonToggetSetRelay(btn_id_t btn)
{
    relayStateExpect[BTN_ID_1] = !relayStateExpect[BTN_ID_1];
    lastTimeControl[BTN_ID_1] = g_sysTime;
}

void control_espSetSwitchState(uint8_t id, uint8_t state)  //id 1,2,3,4
{
    if(id != 1)
    {
        return;
    }

    lastTimeControl[RELAY_IDX_1] = g_sysTime;
    relayStateExpect[RELAY_IDX_1] = state;
    //neu bang hien tai thi van update, neu khac thi se up khi control relay xong
    if(relayState[RELAY_IDX_1] == (bool)state)
    {
        needUpdateEsp[RELAY_IDX_1] = true;
    }

}
void control_updateSwtichToEsp()
{
    uint8_t i = RELAY_IDX_1;

    if(needUpdateEsp[i])
    {
        needUpdateEsp[i] = false;
        espUart_sendSwitchState(i+1, relayState[i]);
    }
    if(needUpdateEnergy)
    {
        needUpdateEnergy = false;
        //espUart_sendEnergy(hlw8012_getEnergy_Ws()/3600);
        espUart_sendEnergyRaw(hlw8012_getEnergy_pulseCnt());
    }
}
void control_setNeedUpAllSwitch()
{
    needUpdateEsp[RELAY_IDX_1] = true;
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
//                if(i != LED_IDX_1)
//                {
//                 continue;
//                }
//                control_turnLedBtn(LED_IDX_3, relayState[i]); //dieu khien led btn id 3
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

            control_turnLedBtn(relayState[RELAY_IDX_1]);
        }

        //for led error
        if(isErrorBlink)
        {
            if(ledErrorIsOn)
            {
                LED_ORANGE_ON; LED_BLUE_OFF;
            }
            else {
                if(blueIsOn)
                {
                    LED_ORANGE_OFF; LED_BLUE_ON;
                }
                else
                {
                    LED_ORANGE_OFF; LED_BLUE_OFF;
                }
            }

            if((uint32_t)(g_sysTime - lastTimeErrorBlink) > 3000) //esp k dieu khien nua
            {
                isErrorBlink = false;
                uint8_t i = 0;
                for(i = 0; i < LED_IDX_NUM; i++)
                {
                   control_turnLedBtn(relayState[i]);
                }
                blueIsOn = true;
            }
        }
    }
}
void control_callSwitchFromEsp()
{
    int count_blink = 0;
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
            control_turnLedBtn(relayState[RELAY_IDX_1]);
        }
    }
}
void control_task() //10ms
{
    control_checkLedInWifiConfig();
    control_updateSwtichToEsp();
}
