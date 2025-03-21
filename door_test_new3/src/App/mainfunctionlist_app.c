#include "door.h"

uint16_t CurrentAddress;
uint16_t CurrentId;

uint8_t StateOpenStatic;
uint8_t Language = _VIETNAMESE;
uint8_t TamperMode = MainDisableTamper;
uint8_t FpCount, CardPinCodeCount, FpCheckCountFail;
uint8_t ManagerOrUser;
uint8_t PasswordSaveSize;
uint8_t CheckPassWordIsAdminOrUser;
uint8_t IsAutoReLock, IsInSideLock;

#define KEYPAD_WAKEUP_DELAY_TIME    200
#define PASSWORDARRAY_SIZE  24
#define KP_DELAY_TIME       200
uint8_t PasswordArray[PASSWORDARRAY_SIZE];
uint8_t PasswordSave[PASSWORDARRAY_SIZE];
uint8_t PasswordArrayAgain[PASSWORD_SIZE];
uint8_t FpCount, CardPinCodeCount, FpCheckCountFail;


uint8_t MAIN_CheckPassword(uint8_t Source, uint8_t* PasswordSave,\
                             uint8_t* PasswordArray)
{
    switch (Source)
    {
    case MainFpSource:
        {
            return MAIN_HandleCheckFp(Source, PasswordSave, PasswordArray);
        }
        break;
    // case MainCardSource:
    //     {
    //         return MAIN_HandleCheckCard(Source, PasswordSave, PasswordArray);
    //     }
    //     break;
    // case MainPinCodeSource:
    //     {
    //         return MAIN_HandleCheckPinCode(Source, PasswordSave, PasswordArray);
    //     }
    //     break;
    // case MainAppSource:
    //     {
    //         return MAIN_HandleCheckApp(Source, PasswordSave, PasswordArray);
    //     }
    //     break;
    default:
        return PsFalse;
        break;
    }
}
uint8_t MAIN_HandleAlreadyHasData(uint8_t Source)
{
    const struct device *const cons_1 = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
    uint8_t CheckPassword = PsFalse;
    CheckPassword = MAIN_CheckPassword(Source, PasswordSave, PasswordArray);
    printf("CheckPassword %d\n", CheckPassword);

    if(CheckPassword == 1||CheckPassword == 3)
    {   
        // Tan xu ly on off o day
        Motor_ON();
        
        // EEPROM_I2C_Write_Byte(EEPROM_WRITE_ADDRESS, 
        //                         LOCKSTATE_SAVE_ADDRESS, DETECT_UNLOCK);
        // MAIN_HandlePasswordCorrect(Source);
    }else if(CheckPassword == PsUnKnown)
    {
        Motor_OFF();
        LED_Handle_Display_OFF_ALL(ET6034A_ADDRESS_1,1);
        
        return 0;
        
    }else
    {
        Motor_OFF();
        FINGERPRINT_DisPlay(Red);
          k_sleep(K_MSEC(20));
        pm_device_action_run(cons_1, PM_DEVICE_ACTION_SUSPEND);
           sys_poweroff();
        // MAIN_HandePasswordInCorrect(Source, FpCount, CardPinCodeCount);
    }

    return 0;
}

void setup_pass(){
    strcpy(data.my_pass, CORRECT_PASS); // Gán giá trị "1234#" vào my_pass
    write_data();
    
}
void MAIN_Init(){
    // LED_Init();
    // FINGER_Init();
    // TSM12_I2c_Out();
    // KEYPAD_Register_Config();
    // create_task_KEYPAD_Task_Manager();
    // init_nvs();
    // Timer_base();
    // MOTOR_Init();
    // Motor_Power();
    // setup_pass();
    // // main_uart_rec();
    // main_uart_rec_1();
    // FINGERPRINT_DisPlay(NoColor);
    // INT_button_task();
    // FINGERPRINT_EnterSleepMode(0);
}


void Main_init(){
    LED_Init();
    init_nvs();
    Timer_base();
    TSM12_I2c_Out();
    KEYPAD_Register_Config();
    // AUDIO_Init();
    // create_task_KEYPAD_Task_Manager();
    MOTOR_Init();
    Motor_Power();
    main_uart_rec_1();
    INT_button_task();
}

void Main_sleep_mode(){
    const struct device *const cons = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
        GPIO_MORTOR_OFF();
        pm_device_action_run(cons, 	PM_DEVICE_ACTION_SUSPEND);
        sys_poweroff();
        printf(" Fail: seep mode \n");
    
}

uint8_t  MAIN_HandleCheckFp(uint8_t Source, 
                        uint8_t* PasswordSave,uint8_t* PasswordArray)
{
    uint16_t TempId = 0;
    // if(BatteryPercentValue <= LOW_BATTERY_PERCENT)
    // {   
    //     KEYPAD_Write_Byte(TSM12_REF_RST_1, 0xFF);
    //     KEYPAD_Write_Byte(TSM12_REF_RST_2, 0x0F);
    //     LED_DisPlay(LED_ON, "!");
    //     KEYPAD_Write_Byte(TSM12_REF_RST_1, 0x00);
    //     KEYPAD_Write_Byte(TSM12_REF_RST_2, 0x00);
    // }
    TempId = FINGERPRINT_ShearchID();
    printf("Tan  - 0x%04X\n", TempId);
    return TempId;
    // if(TempId == 0xFFFF)
    // {
    //     TempId = 0x00;
    //     Finger_Flag = 0;
    //     if(BatteryPercentValue <= LOW_BATTERY_PERCENT)
    //     {
    //         KeyPad_flag = 0;
    //         AUDIO_Play_Wait_TimeOut(LOW_BATTERY, Language); // Thay file audio
    //     }
    //     return PsFalse;
    // }else if(TempId == 0xFF)
    // {
    //     return PsFalse;
    // }else if(TempId == 0xFE)
    // {
    //     return PsUnKnown;
    // }else
    // {
    //     if(BatteryPercentValue <= LOW_BATTERY_PERCENT)
    //     {
    //         KeyPad_flag = 0;
    //         AUDIO_Play_Wait_TimeOut(LOW_BATTERY, Language); // Thay file audio
    //     }

    //     if(TempId < 100 && TempId > 0)
    //     {
    //         PasswordSaveSize = EEPROM_I2C_Read_Frame(EEPROM_WRITE_ADDRESS,\
    //                                 FIRST_FP_ADDRESS+PASSWORD_SIZE*(TempId-1),\
    //                                 PASSWORD_SIZE, PasswordSave);

    //         if(PasswordSave[0] == 0xFF) 
    //         {
    //             return PsFalse;

    //         }else
    //         {
    //             if(TempId == PasswordSave[2])
    //             {
    //                 McuSetUnlock_Buff[6] = NcpFpSource;   // Source
    //                 McuSetUnlock_Buff[7] = PasswordSave[PasswordSaveSize+1]; // ID
    //                 McuSetLock_Buff[6]   = NcpFpSource;   // Source
    //                 McuSetLock_Buff[7]   = PasswordSave[PasswordSaveSize+1]; // ID

    //                 McuSetUnlock_Buff[8] = XOR_Caculator(McuSetUnlock_Buff, 2,
    //                                             sizeof(McuSetUnlock_Buff)-1);

    //                 McuSetLock_Buff[8]   = XOR_Caculator(McuSetLock_Buff, 2,
    //                                             sizeof(McuSetLock_Buff)-1);
                                                
    //                 return PsTrue;
    //             }else 
    //             {
    //                 return PsFalse;
    //             }
    //         }

    //     }else
    //     {
    //         return PsFalse;
    //     }
    // }

}


void MAIN_HandlePasswordCorrect(uint8_t Source)
{

    switch (Source)
    {
    case MainFpSource:
    {
        MAIN_HandleFpCorrect();
        break;
    }
    case MainCardSource:
    {
        // MAIN_HandleCardCorrect();
        break;
    }
    case MainPinCodeSource:
    {
        // MAIN_HandlePinCodeCorrect();
        break;
    }
    case MainAppSource:
    {
        break;
    }
    default:
        break;
    }
}


static void MAIN_HandlePasswordIsManager(uint8_t Source)
{
    // switch (Source)
    // {
    // case MainFpSource:
    //     MAIN_HandleFpIsManager();
    //     break;

    // case MainCardSource:
    //     MAIN_HandleCardIsManager();
    //     break;
        
    // case MainPinCodeSource:
    //     MAIN_HandlePinCodeIsManager();
    //     break;

    // case MainAppSource:
    //     MAIN_HandleAppIsManager();
    //     break;

    // default:
    //     break;
    // }
}
static void MAIN_HandleFpIsUser(void)
{
    uint8_t Key = 0;
    uint8_t Buff[3];

    if(IsInSideLock == 0)
    {
        KEYPAD_Write_Byte(TSM12_REF_RST_1, 0xFF);
        KEYPAD_Write_Byte(TSM12_REF_RST_2, 0x0F);
        sprintf((char*)Buff, "%d", CurrentId);
        LED_DisPlay(LED_OFF, ALLLED);
        LED_DisPlay(LED_ON, "*");
        LED_DisPlay(LED_ON, Buff);
        if(IsInSideLock == 1)
        {
            LED_DisPlay(LED_ON, "$");
        }
        KEYPAD_Write_Byte(TSM12_REF_RST_1, 0x00);
        KEYPAD_Write_Byte(TSM12_REF_RST_2, 0x00);
        FINGERPRINT_DisPlay(Green);
        // NCP_SleepMode(NCP_WAKEUP_SLEEP_MODE);    
        // NCP_Send(McuSetUnlock_Buff, sizeof(McuSetUnlock_Buff));
        // MOTOR_HandleOperation(MOTOR_OPEN);
        // rtcDoorState = DOOR_OPEN;
        // MotorState = 1;
        // rtcDetectLockOpen = 1;

        Key = AUDIO_Play_UserScript();

        switch (Key)
        {
        case '*':
            AUDIO_Play_IdNotificationScript();
            // KeyPad_flag = 0;
            break;
        default:
            break;
        }
    }else if(IsInSideLock == 1)
    {
        // KEYPAD_Write_Byte(TSM12_REF_RST_1, 0xFF);
        // KEYPAD_Write_Byte(TSM12_REF_RST_2, 0x0F);
        sprintf((char*)Buff, "%d", CurrentId);
        LED_DisPlay(LED_OFF, ALLLED);
        LED_DisPlay(LED_ON, Buff);
        LED_DisPlay(LED_ON, "$");
        // KEYPAD_Write_Byte(TSM12_REF_RST_1, 0x00);
        // KEYPAD_Write_Byte(TSM12_REF_RST_2, 0x00);
        FINGERPRINT_DisPlay(Green);

        // KeyPad_flag = 0;
        // AUDIO_Play_Wait_TimeOut(SUCCESSFULLY_VERIFIED, Language);
        // AUDIO_Play_Wait_TimeOut(THE_DOOR_HAS_BEEN_LOCKED_FROM_INSIDE, Language);

        return;
    }
}
static void MAIN_HandlePasswordIsUser(uint8_t Source)
{
    switch (Source)
    {
    case MainFpSource:
        MAIN_HandleFpIsUser();
        break;

    // case MainCardSource:
    //     MAIN_HandleCardIsUser();
    //     break;

    // case MainPinCodeSource:
    //     MAIN_HandlePinCodeIsUser();
    //     break;

    // case MainAppSource:
    //     MAIN_HandleAppIsUser();
    //     break;

    default:
        break;
    }
}


void MAIN_HandleFpCorrect(void)
{
    CheckPassWordIsAdminOrUser = PasswordSave[PasswordSaveSize+3];
    CurrentId   =  PasswordSave[PasswordSaveSize+1];
    FpCount = 0;
    CardPinCodeCount = 0;
    FpCheckCountFail = 0;

    if(IsAutoReLock == 1)
    {
        IsAutoReLock = 0;
        // McuAlwayOpenState_Buff[6] = NcpDeviceSource;
        // McuAlwayOpenState_Buff[7] = NcpSafeModeDiable;

        // NCP_SleepMode(NCP_WAKEUP_SLEEP_MODE);    
        // NCP_SendData(McuAlwayOpenState_Buff, sizeof(McuAlwayOpenState_Buff));
        
    }

    if(CheckPassWordIsAdminOrUser == MainManager)
    {
        MAIN_HandlePasswordIsManager(MainFpSource);



    }else if(CheckPassWordIsAdminOrUser == MainUser)
    {
        MAIN_HandlePasswordIsUser(MainFpSource);
    }
}


static void MAIN_HandleUserFpSetting(void)
{
    uint8_t Key = 0;
    uint8_t Count = 0;

    LED_DisPlay(LED_OFF, ALLLED);

    while (Count < NUMBER_OF_REPRETITITONS)
    {
        Key = MAIN_HandleAddNewFp(PasswordArray);

        switch (Key)
        {
        case '*':
            printf("xua hien * \n");
            // MAIN_HandleAddUser();
            // add user
            return;

        case '#':
            printf("xua hien # \n");
            // luu gia tri passs
            // MAIN_HandleEnterPassword(MainFpSource, PasswordArray);
            return;

        case 0:
            break;

        default:
            break;
        }

        Count++;

    }

    if(Count >= 2)
    {
        FINGERPRINT_CancelRegister();
        g_FN_1=0;
    }

}



#define FP_STACK_SIZE 1024
#define FP_PRIORITY 4
K_THREAD_STACK_DEFINE(FP_stack_area, FP_STACK_SIZE);
static struct k_thread FP_thread_data;


void FN_learn(){
	while (1) {
        MAIN_HandleUserFpSetting();
        k_msleep(0.1);
	}
}
void create_task_FN_Task_Manager(void)
{
    k_thread_create(&FP_thread_data, FP_stack_area, K_THREAD_STACK_SIZEOF(FP_stack_area),
                    FN_learn, NULL, NULL, NULL, FP_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&FP_thread_data, "KEYPAD_touch");
}

uint8_t key;
void task_RegisterId(){
    uint16_t tesst_id;
    key = FINGERPRINT_RegisterID();
        if(key){
        tesst_id=  FINGERPRINT_SaveID(data.ID_user);
        if(tesst_id>0){
            data.ID_user++;
            write_data();
            g_FN_1=0;
        }
        }
    }