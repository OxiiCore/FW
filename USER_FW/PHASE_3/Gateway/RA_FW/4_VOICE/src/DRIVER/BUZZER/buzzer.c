/**
 ******************************************************************************
 * @file    buzzer.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "buzzer.h"
#include "stdbool.h"
#include "time.h"
#include "string.h"
#include "hal_data.h"
#include "softDebug.h"
#include "utils.h"
#include "driver.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
//de neu stop time time thi OUTPUT pin van la gia tri truoc do (co the la 0 hoac 1),
//de tat di thi phai chuyen ve output mode roi set ve 0
//start lai thi chuyen lai ve mode pwm (reset_set)
#define BUZZER_ON   R_GPT_Start(&g_timerPwm_ctrl);//{TA2CCTL1 |= OUTMOD_7; Timer_A_startCounter(TIMER_A2_BASE, TIMER_A_UP_MODE);}
#define BUZZER_OFF  R_GPT_Stop(&g_timerPwm_ctrl);//{Timer_A_stop(TIMER_A2_BASE);     TA2R = 0; TA2CCTL1 &= ~OUTMOD_7;/*set 3 bit = 0, do OUTMOD_7 = 111*/   TA2CCTL1 &= ~BIT2;}

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern volatile uint32_t g_sysTime;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool buzzerIsOn = false;
bool isNeedOnPress = false;
bool isNeedOnRelease = false;
bool isFade = false;

char myMusicSave[] = "cdefgabCCbagfedc";
char durationSave[] ="1111111211111112";

char myMusicTouch[] =  "ec";
char durationTouch[] = "12";

char names[] = {'c', 'd', 'e', 'f', 'g', 'a', 'b', 'C', 'D'};

uint8_t stateOnBuzz = 0;
uint8_t percent_global = 0;

uint32_t tones_primary[] = {2093,2350,2637,2793,3136,3520,3951,4186,4682};
uint32_t timeOnCheck = 0;
uint32_t timeOnIn = 0;
uint32_t timeStartOnIn = 0;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void delay(uint32_t ms);
void buzzer_turnOn(bool isOn);
void buzzer_setFrequency(uint32_t hz);
void buzzer_playNode(uint8_t node, uint8_t duration);
void buzzer_playMusic(char* music, char* durat);
void buzzer_test(bool isOnMelody);

/*******************************************************************************
 * Code
 ******************************************************************************/
void delay(uint32_t ms)
{
    HAL_Delay(ms);
}

void buzzer_turnOn(bool isOn)
{
    if(isOn)
    {
        BUZZER_ON;
    }
    else{
        BUZZER_OFF;
    }
    buzzerIsOn = isOn;
}

/*luu y timer msp430
 *
 * chia thanh 2 nhom timer groupA timer groupB
 * groupA vd fr2676 co cac timer ki hieu theo datasheet nhu TA0, TA1, TA2, TA3
 * groupB vd fr2676 co cac timer ki hieu theo datasheet nhu TB0
 * voi moi timer thÃ¬ co cac thanh ghi CCRx de cau hinh period and duty, thuong CCR0 lam period, cac CCRx con lai duty cho cac mode
 * capture hay compare pwm... tuong ung CCRx. doi voi cu the pin nao thi xem trong
 * timer chapter va trong Input/Output diagram datasheet de cau hinh dung pin dung function hoac remap
 *
 * ngat theo bang vector ngat TIMERx_A0: ngat period, TIMERx_A1: event cac mode khac
 *                            TIMERx_B0: ngat period, TIMERx_B1: event cac mode khac
 *
 * */
void buzzer_setFrequency(uint32_t hz)
{
    uint32_t pclkd_hz = R_FSP_SystemClockHzGet(FSP_PRIV_CLOCK_PCLKD) >> g_timerPwm_cfg.source_div;
//    DEBUG("timer pwm source: %d\n", pclkd_hz); //12000000 hz
    uint32_t period_counts = pclkd_hz/hz;
    R_GPT_PeriodSet(&g_timerPwm_ctrl, period_counts);
    R_GPT_DutyCycleSet(&g_timerPwm_ctrl, period_counts/2, GPT_IO_PIN_GTIOCA);
    //TA2CCR0 = freqValue;
    //TA2CCR1 = freqValue/2;//default duty 50%
}

void buzzer_init()
{
    fsp_err_t err;
    err = R_GPT_Open(&g_timerPwm_ctrl, &g_timerPwm_cfg);
    if(err == FSP_SUCCESS)
    {
        DEBUG("timer pwm open ok\n");
    }
//    err =  R_GPT_Start(&g_timerPwm_ctrl);
//    if(err == FSP_SUCCESS)
//    {
//        DEBUG("timer pwm start ok\n");
//    }

//    delay(500);
//    buzzer_onSave();
    buzzer_setFrequency(2093);  //node 'c'
}

void buzzer_playNode(uint8_t node, uint8_t duration)
{
    uint8_t i;
    for(i = 0; i < 9; i++)
    {
        if(node == names[i])
        {
            buzzer_setFrequency(tones_primary[i]);
            buzzer_turnOn(true);
            delay((uint32_t)120*((uint32_t)duration - 0x30));
            break;
        }
    }
    buzzer_turnOn(false);
    delay(5);
}

void buzzer_test(bool isOnMelody)
{
    if(!isOnMelody)
    {
        uint8_t i;
        for(i = 0; i < strlen(myMusicSave); i++)
        {
            buzzer_playNode((uint8_t)myMusicSave[i], (uint8_t)durationSave[i]);
        }
    }
    else
    {
        buzzer_playNode('a', '1');
        buzzer_playNode('b', '1');
        buzzer_playNode('C', '2');
    }
    buzzer_turnOn(false);
    buzzer_setFrequency(4000);
}

void buzzer_playMusic(char* music, char* durat)
{
    uint8_t i;
    for(i = 0; i < strlen(music); i++)
    {
        buzzer_playNode((uint8_t)music[i], (uint8_t)durat[i]);
    }
}

void buzzer_taskOnTouch()
{
    if(isNeedOnPress)
    {
        switch(stateOnBuzz)
        {
        case 0:
            buzzer_setFrequency(2637);  //'e'
            buzzer_turnOn(true);
            timeOnCheck = g_sysTime;
            stateOnBuzz = 1;
        case 1:
            if(util_elapsedTime(g_sysTime, timeOnCheck) > 120)
            {
                buzzer_turnOn(false);
                stateOnBuzz = 2;
                timeOnCheck = g_sysTime;
                isNeedOnPress = false;
            }
            break;
        }
    }
    if(isNeedOnRelease)
    {
        switch(stateOnBuzz)
        {
            case 2:
                buzzer_setFrequency(2093);  //'c'
                buzzer_turnOn(true);
                timeOnCheck = g_sysTime;
                stateOnBuzz = 3;
                break;
            case 3:
                if(util_elapsedTime(g_sysTime, timeOnCheck) > 80)
                {
                    buzzer_turnOn(false);
                    stateOnBuzz = 0;
                    timeOnCheck = g_sysTime;
                    isNeedOnRelease = false;
                }
                break;
        }
    }

}

void buzzer_onTouch()
{
    stateOnBuzz = 0;
    isNeedOnPress = true;
    isNeedOnRelease = false;
//    buzzer_playMusic((char*)myMusicTouch, (char*)durationTouch);
}

void buzzer_onRelease()
{
//    stateOnBuzz = 2;
    isNeedOnRelease = true;
//    isNeedOnPress = false;
//    buzzer_playMusic((char*)myMusicTouch, (char*)durationTouch);
}

void buzzer_onInMs(uint16_t ms)
{
    timeOnIn = ms;
    buzzer_turnOn(true);
    timeStartOnIn = g_sysTime;
}

void buzzer_checkBuzzer()
{
    if(buzzerIsOn && timeOnIn > 0)
    {
       if(util_elapsedTime(g_sysTime, timeStartOnIn) > timeOnIn)
       {
           buzzer_turnOn(false);
           timeOnIn = 0;
       }
    }

}

void buzzer_onSave()
{
    buzzer_playMusic((char*)myMusicSave, (char*)durationSave);
}

void ledVoice_setDutyPercent(uint8_t percent)
{
    if(percent > 100)
    {
        percent = 100;
    }
    timer_info_t info;
    (uint32_t)R_GPT_InfoGet(&g_timerPwm_ctrl, &info);
    uint32_t current_period_counts = info.period_counts;

    uint32_t duty_cycle_counts = (uint32_t)(((uint64_t)current_period_counts * percent)/100);
    R_GPT_DutyCycleSet(&g_timerPwm_ctrl, duty_cycle_counts, GPT_IO_PIN_GTIOCA);
}

void ledVoice_fade()    //100ms
{
    if(isFade)
    {
        percent_global++;
        if(percent_global > 200)
        {
            percent_global = 0;
        }
        else if(percent_global > 100)
        {
            ledVoice_setDutyPercent(200 - percent_global);
        }
        else
        {
            ledVoice_setDutyPercent(percent_global);
        }
//        ledVoice_setDutyPercent(percent_global);
    }
}

void ledVoice_setFade(bool isOn)
{
    isFade = isOn;
    if(!isFade)
    {
        ledVoice_setDutyPercent(0);
        R_GPT_Stop(&g_timerPwm_ctrl);
        percent_global = 0;
    }
    else
    {
        R_GPT_Start(&g_timerPwm_ctrl);
    }
}

/***********************************************/
