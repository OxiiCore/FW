

#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "door.h"


void FINGERPRINT_Send(uint8_t* buff, uint8_t length)
{
    uint8_t len = strlen(buff);
    // printf("send  %d UART1 = %s\n",len, buff); // In chuỗi nhận được
    UART_Send_String( buff, length);
}

void FINGERPRINT_DisPlay(uint8_t color)
{
    uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A, 0x00, 0x0C,\
    0x81, 0x00, 0x00, 0x00, 0x00, 0x02, 0x0F, 0x01, 0x00, 0x64, 0x00, 0x32, 0x56};

    switch (color)
    {
    case NoColor:
        {
            data[18] = NoColor;
            data[sizeof(data)-1] = SUM_Caculator(data, 11, sizeof(data)-1);
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case Green:
        {
            data[18] = Green;
            data[sizeof(data)-1] = SUM_Caculator(data, 11, sizeof(data)-1);
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case Red:
        {
            data[18] = Red;
            data[sizeof(data)-1] = SUM_Caculator(data, 11, sizeof(data)-1);
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case Blue:
        {
            data[18] = Blue;
            data[sizeof(data)-1] = SUM_Caculator(data, 11, sizeof(data)-1);
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case GreenWithRed:
        {
            data[18] = GreenWithRed;
            data[sizeof(data)-1] = SUM_Caculator(data, 11, sizeof(data)-1);
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case RedWithBlue:
        {
            data[18] = RedWithBlue;
            data[sizeof(data)-1] = SUM_Caculator(data, 11, sizeof(data)-1);
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case GreenWithBlue:
        {
            data[18] = GreenWithBlue;
            data[sizeof(data)-1] = SUM_Caculator(data, 11, sizeof(data)-1);
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    default:
        break;
    }
}

static void FINGERPRINT_ClearAllFingerprint(void)
{
    uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
    0x00, 0x0A, 0x83, 0x00, 0x00, 0x00, 0x00, 0x01, 0x31, 0x01, 0x00, 0x01, 0xCC};
    FINGERPRINT_Send(data, sizeof(data));
}


void FINGERPRINT_ClearAllID(void)
{
    FINGERPRINT_ClearAllFingerprint();
}



void FINGERPRINT_Register(uint8_t step)
{
    switch (step)
    {
    case 1:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x01, 0xED};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case 2:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x02, 0xEC};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case 3:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x03, 0xEB};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case 4:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x04, 0xEA};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case 5:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x05, 0xE9};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case 6:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x06, 0xE8};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    default:
        break;
    }
}


void test_FINGERPRINT_Register(uint8_t step_test){


}

void FINGERPRINT_RegisterResult(void)
{
    uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
    0x00, 0x07, 0x86, 0x00, 0x00, 0x00, 0x00, 0x01, 0x12, 0xED};
    FINGERPRINT_Send(data, sizeof(data));
}

void test_FINGERPRINT_RegisterResult(){
   

}

static void FINGERPRINT_FingerprintMatching(void)
{
    uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
    0x00, 0x07, 0x86, 0x00, 0x00, 0x00, 0x00, 0x01, 0x21, 0xDE};
    FINGERPRINT_Send(data, sizeof(data));
}


static void FINGERPRINT_FingerprintMatchingResult(void)
{
    uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
    0x00, 0x07, 0x86, 0x00, 0x00, 0x00, 0x00, 0x01, 0x22, 0xDD};
    FINGERPRINT_Send(data, sizeof(data));
}
void FINGERPRINT_FingerprintState(void)
{
    uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
    0x00, 0x07, 0x86, 0x00, 0x00, 0x00, 0x00, 0x01, 0x35, 0xCA};
    FINGERPRINT_Send(data, sizeof(data));
}

uint8_t FP_InquireStateFlag1;
uint8_t FP_MatchingSuccessFlag1;
uint8_t FP_InquireMatchingSuccessFlag1;
uint8_t Step=0;
// uint16_t FINGERPRINT_ShearchID(void){
//     // printf("step...\n");
//     switch(Step){
//                 case 0:
//             {
//                 // FINGERPRINT_FingerprintState();
//                 // k_sleep(K_MSEC(100));
//                 printf("step 0\n");
//                 // FINGERPRINT_DisPlay(Red);
//                 FP_InquireStateFlag1=1;
//                 if(FP_InquireStateFlag1 == 1)
//                 {

//                     Step = 1;
//                     // FP_InquireStateFlag = 0;
//                 }else
//                 {
//                     Step = 0;
//                 }
//             }
//             break;
//             case 1:
//             {
//                 FINGERPRINT_DisPlay(Green);
//                 k_sleep(K_MSEC(100));
//                 // printf("step 1\n");
//                 FP_InquireMatchingSuccessFlag1=1;
//                 if(FP_InquireStateFlag1 == 1)
//                 {
//                     Step = 2;
//                     // FP_InquireStateFlag = 0;
//                 }else
//                 {
//                     Step = 1;
//                 }

//             }
//             break;
//             case 2:
//             {
//                 FINGERPRINT_FingerprintMatching();
//                 k_sleep(K_MSEC(100));
//                 // printf("step 2\n");
//                 // FINGERPRINT_DisPlay(GreenWithRed);
//                 FP_MatchingSuccessFlag1=1;
//                 if(FP_MatchingSuccessFlag1 == 1)
//                 {
//                     // FP_MatchingSuccessFlag = 0;
//                     Step = 3;
//                 }else
//                 {
//                     Step = 2;
//                 }

//             }
//             break;
//             case 3:
//             {
//                 FINGERPRINT_FingerprintMatchingResult();
//                 k_sleep(K_MSEC(100));
//                 printf("step 3\n");
//                 FINGERPRINT_DisPlay(Blue);
//                 FP_InquireMatchingSuccessFlag1=1;
//                 if(FP_InquireMatchingSuccessFlag1 == 1)
//                 {
//                     FP_InquireMatchingSuccessFlag1 = 0;  
//                     Step = 0;
                    

//                 }else
//                 {
//                     Step = 3;
//                 }
//             }
//             break;
//             default:
//             break;
//     }
// }

uint8_t count_ID;
uint8_t count_ID_1;
uint16_t FINGERPRINT_ShearchID(void)
{
    uint32_t StartTime = 0;
    uint8_t Step = 0;
    ID_Result = 0;
    FP_MatchingSuccessFlag = 0;
    FP_InquireMatchingSuccessFlag = 0;
    while(FP_CheckQueue() == 0)
    {
        FINGERPRINT_GetQueue();
    }
    // StartTime = SYSTICK_Get_Tick();
  
    while(1)
    {
        // printf("ID --  %d\n", count_ID );
        count_ID++;
        delay_ms(200);
        switch (Step)
        {
        case 0:
            {
                
                FINGERPRINT_FingerprintState();
                delay_ms(20);
                FINGERPRINT_Proc();
                // printf("ID 0.1 - %d \n" , FP_InquireStateFlag);
                count_ID_1++;
                if(count_ID_1>5){
                           
        // printf("PAsss \n");

        // FINGERPRINT_EnterSleepMode(0);
        //  k_sleep(K_MSEC(20));
        // FINGERPRINT_EnterSleepMode(0);
        // sys_poweroff();
                }
                if(FP_InquireStateFlag == 1)
                {
                    Step = 1;
                    count_ID_1=0;
                    FP_InquireStateFlag = 0;
                    printf("ID 0.1  \n" );
                }
                // else
                // {
                //     Step = 0;//0
                //     printf("ID 0.2  \n" );
                // }
                
            }
            break;

        case 1:
            {
                FINGERPRINT_DisPlay(Blue);
                delay_ms(20);
                FINGERPRINT_Proc();
                if(count_ID >50){
                    Step = 0;
                    count_ID=0;
                }

                if(FP_DisplayFlag == 1)
                {
                    FP_DisplayFlag = 0;
                    Step = 2;
                    printf("ID 1.1 \n");
                }
                // else
                // {
                //     Step = 1;
                //      printf("ID 1.2 \n");
                // }
                
            }
            break;

        case 2:
            {
                FINGERPRINT_FingerprintMatching();
                delay_ms(20);
                FINGERPRINT_Proc();
                if(count_ID >50){
                    Step = 0;
                    count_ID=0;
                }

                if(FP_MatchingSuccessFlag == 1)
                {
                    FP_MatchingSuccessFlag = 0;
                    Step = 3;
                    printf("ID 2.1 \n");
                }
                // else
                // {
                //     Step = 2;
                //     printf("ID 2.2 \n");
                // }
                
            }
            break;
        
        case 3:
            {
                delay_ms(100);
                FINGERPRINT_FingerprintMatchingResult();
                delay_ms(20);
                FINGERPRINT_Proc();
                printf("ID 3.0 %d \n", count_ID);
                if(count_ID >10){
                    Step = 0;
                    count_ID=0;
                    sys_poweroff();
                }
                
          
                if(FP_InquireMatchingSuccessFlag == 1)
                {
                    FP_InquireMatchingSuccessFlag = 0;  
                    // Step = 0;
                    count_ID=0;
                    return ID_Result;

                }
                // else
                // {
                //     Step = 3;
                //     printf("ID 3.2  \n");
                // }
                
                
            }
            break;

        default:
            break;
        }
    }

    if(Step == 0)
    {
        return 0xFE;
    }

    return 0xFF;
}


void FINGERPRINT_SaveFingerPrint(uint16_t ID)
{
    uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
    0x00, 0x09, 0x84, 0x00, 0x00, 0x00, 0x00, 0x01, 0x13, 0x00, 0x01, 0xEB};
    data[17] = (uint8_t)((ID >> 8)&0x00FF);
    data[18] = (uint8_t)(ID&0x00FF);
    data[19] = SUM_Caculator(data, 11, 19);
    FINGERPRINT_Send(data, sizeof(data));
}
void FINGERPRINT_SaveFingerPrintResult(void)
{
   uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
   0x00, 0x07, 0x86, 0x00, 0x00, 0x00, 0x00, 0x01, 0x14, 0xEB};
   FINGERPRINT_Send(data, sizeof(data));
}




static void FP_Inquire_State_Of_FP_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        if(buff[Length-2] == 1)
        {
            FP_InquireStateFlag = 1;

        }else if(buff[Length-2] == 0)
        {
            FP_InquireStateFlag = 0;
        }

    }
}
extern bool motor;
uint16_t count_motor;
void Motor_OFF_with_pass(bool value){

    if(value){
        count_motor++;
        if(count_motor>=50){
            Motor_OFF();
            count_motor=0;

        }
         
    }
   
}

volatile uint8_t Temper_Flag_new = 0;
uint16_t FINGERPRINT_ShearchID_new(void)
{
    uint8_t time_delay = 100;
    uint32_t StartTime = 0;
    uint8_t Step = 0;
    uint16_t count_motor=0;
    ID_Result = 0;
    FP_MatchingSuccessFlag = 0;
    FP_InquireMatchingSuccessFlag = 0;
    while((Temper_Flag_new==0))
    {
        switch (Step)
        {
          
        case 0:
            {
                FINGERPRINT_FingerprintState();
                delay_ms(time_delay);
                Motor_OFF_with_pass(motor);
                if(FP_InquireStateFlag == 1)
                {
                    Step = 1;
                    FP_InquireStateFlag = 0;
                }else
                {
                    Step = 0;
                }
            }
            break;

        case 1:
            {
                FINGERPRINT_DisPlay(Blue);
                delay_ms(time_delay);
                
              

                if(FP_DisplayFlag == 1)
                {
                    FP_DisplayFlag = 0;
                    Step = 2;
                }else
                {
                    Step = 1;
                }
                 
            }
            break;

        case 2:
            {
                FINGERPRINT_FingerprintMatching();
                delay_ms(time_delay);
            //   printf("FINGERPRINT_FingerprintMatching - %d  \n",FP_MatchingSuccessFlag);

                if(FP_MatchingSuccessFlag == 1)
                {
                    FP_MatchingSuccessFlag = 0;
                    Step = 3;
                }else
                {
                    Step = 2;
                }
            }
            break;
        
        case 3:
            {
                delay_ms(time_delay+20);
                FINGERPRINT_FingerprintMatchingResult();
                delay_ms(time_delay);
                // printf("FINGERPRINT_FingerprintMatchingResult : %d  \n",FP_InquireMatchingSuccessFlag);
                if(FP_InquireMatchingSuccessFlag == 1)
                {
                    FP_InquireMatchingSuccessFlag = 0;  
                    Step = 0;
                    FINGERPRINT_DisPlay(GreenWithBlue);
                    
                    return ID_Result;

                }else
                {
                    Step = 3;
                }
                
            }
            break;

        default:
            break;
        }
    }

    if(Step == 0)
    {
        return 0xFE;
    }

    return 0xFF;
}

/* FUNCTION *******************************************************
 *
 * Function Name : FINGERPRINT_EnterSleepMode
 * Description   : 
 *
 * END ***********************************************************/
static void FINGERPRINT_EnterNormalSleepMode(void)
{
    uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
    0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x02, 0x0C, 0x00, 0xF2};
    FINGERPRINT_Send(data, sizeof(data));
}

/* FUNCTION *******************************************************
 *
 * Function Name : FINGERPRINT_EnterSleepMode
 * Description   : 
 *
 * END ***********************************************************/
static void FINGERPRINT_EnterDeepSleepMode(void)
{
    uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
    0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x02, 0x0C, 0x01, 0xF1};
    FINGERPRINT_Send(data, sizeof(data));
}

void FINGERPRINT_EnterSleepMode(uint8_t mode)
{
    switch (mode)
    {
    case 0:
        k_sleep(K_MSEC(20));
        FINGERPRINT_EnterNormalSleepMode();
        k_sleep(K_MSEC(20));
        FINGERPRINT_DisPlay(NoColor);
        break;
    case 1:
        FINGERPRINT_EnterDeepSleepMode();
        break;
    default:
        break;
    }
}

static void FINGERPRINT_CancelFingerprintRegister(void)
{
    uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
    0x00, 0x07, 0x86, 0x00, 0x00, 0x00, 0x00, 0x01, 0x15, 0xEA};
    FINGERPRINT_Send(data, sizeof(data));
}
void FINGERPRINT_CancelRegister(void)
{
    FINGERPRINT_CancelFingerprintRegister();
}







