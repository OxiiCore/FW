/**
 ******************************************************************************
 * @file    button.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "button.h"
#include "captivate.h"                   // CapTIvate Touch Software Library
#include "CAPT_App.h"                    // CapTIvate Application Code
#include "CAPT_BSP.h"                    // CapTIvate EVM Board Support Package
#include "control.h"
#include "espUart.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern volatile uint32_t g_sysTime;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool touchIsLock = false;

BtnControl_t btnControls[BUTTON_NUM] = {
    {BTN_STATE_RELEASE, 0},
    {BTN_STATE_RELEASE, 0},
    {BTN_STATE_RELEASE, 0},
    {BTN_STATE_RELEASE, 0},
};

/*******************************************************************************
 * Code
 ******************************************************************************/
void TouchBtnPressed_cb(ButtonId_t btn)
{
    // if(touchIsLock)
    // {
    //     return;
    // }
    btnControls[btn].state = BTN_STATE_PRESS;
    btnControls[btn].timePress = g_sysTime;
}

void TouchBtnRelease_cb(ButtonId_t btn)
{
    // if(touchIsLock)
    // {
    //    return;
    // }
    if((btnControls[btn].state == BTN_STATE_PRESS) && !touchIsLock)
    {
        control_buttonToggetSetRelay(btn);
        espUart_sendButtonTouch(btn + 1, 1);
    }
    btnControls[btn].state = BTN_STATE_RELEASE;
}

void TouchBtnHold_cb(ButtonId_t btn,uint32_t holdingTime)
{
    // if(touchIsLock)
    // {
    //     return;
    // }
    if(holdingTime == HOLD_TIME2)
    {
        espUart_sendWifiConfigToEsp();
    }
    // else if(holdingTime == HOLD_TIME3)
    // {
    //     tSensor* pSensor;
    //     if(btn == BTN_ID_4) pSensor = &BTN00;
    //     else if(btn == BTN_ID_3) pSensor = &BTN01;
    //     else if(btn == BTN_ID_1) pSensor = &BTN02;
    //     else if(btn == BTN_ID_2) pSensor = &BTN03;
    //     CAPT_calibrateSensor(pSensor);
    // }
}

void Touch_Btn_cb(tSensor* pSensor)
{
    ButtonId_t btnId;

    if(pSensor == &BTN00) btnId = BTN_ID_4;
    else if(pSensor == &BTN01) btnId = BTN_ID_3;
    else if(pSensor == &BTN02) btnId = BTN_ID_1;
    else if(pSensor == &BTN03) btnId = BTN_ID_2;

    if((pSensor->bSensorTouch == true) && (pSensor->bSensorPrevTouch == false))
    {
        // BUTTON PRESSED
        TouchBtnPressed_cb(btnId);
    }
    else if((pSensor->bSensorTouch == false) && (pSensor->bSensorPrevTouch == true))
    {
        // BUTTON RELEASED
        TouchBtnRelease_cb(btnId);
    }
}

void btn_setLockTouch(bool isLock)
{
    touchIsLock = isLock;
    Flash_setStateLocktouch(touchIsLock);
    espUart_sendLockTouch(isLock);
}

bool btn_isLockTouch()
{
    return touchIsLock;
}

void btn_setUpLockTouch()
{
    espUart_sendLockTouch(touchIsLock);
}

void button_btnProcess()
{
    uint8_t btnId;
    for(btnId = 0; btnId< BUTTON_NUM; btnId++)
    {
        if(btnControls[btnId].state != BTN_STATE_RELEASE)
        {
            if(((uint32_t)(g_sysTime - btnControls[btnId].timePress)) > HOLD_TIME1)
            {
                if(btnControls[btnId].state == BTN_STATE_PRESS)
                {
                    btnControls[btnId].state = BTN_STATE_HOLD1;
                    TouchBtnHold_cb((ButtonId_t)btnId,HOLD_TIME1);
                }
                if(((uint32_t)(g_sysTime - btnControls[btnId].timePress)) > HOLD_TIME2)
                {
                    if(btnControls[btnId].state == BTN_STATE_HOLD1)
                    {
                        btnControls[btnId].state = BTN_STATE_HOLD2;
                        TouchBtnHold_cb((ButtonId_t)btnId,HOLD_TIME2);
                    }
                    // if(((uint32_t)(g_sysTime - btnControls[btnId].timePress)) > HOLD_TIME3)
                    // {
                    //     if(btnControls[btnId].state == BTN_STATE_HOLD2)
                    //     {
                    //         btnControls[btnId].state = BTN_STATE_HOLD3;
                    //         TouchBtnHold_cb((ButtonId_t)btnId,HOLD_TIME3);
                    //     }
                    // }
                }
            }
        }
    }
}

void button_init()
{
    // Start the CapTIvate application
    CAPT_registerCallback(&BTN00, &Touch_Btn_cb);
    CAPT_registerCallback(&BTN01, &Touch_Btn_cb);
    CAPT_registerCallback(&BTN02, &Touch_Btn_cb);
    CAPT_registerCallback(&BTN03, &Touch_Btn_cb);
    CAPT_appStart();
}

/***********************************************/
