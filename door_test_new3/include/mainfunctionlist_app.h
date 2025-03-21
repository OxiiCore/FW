
#ifndef MAIN_FUNCTIONLIST_APP__
#define MAIN_FUNCTIONLIST_APP__
#include "door.h"

enum
{
    PsFalse = 0,
    PsTrue = 1,
    PsUnKnown = 2
};
enum
{
    MainFpSource = 1,
    MainCardSource = 2,
    MainPinCodeSource = 3,
    MainAppSource = 4,
    MainAllFpSource = 5,
    MainAllCardSource = 6,
    MainAllPinCodeSource = 7,
    MainOneTimePinCode = 8
};

enum
{
    MainDisableTamper = 0,
    MainEnableTamper  = 1
};
enum
{
    MainManager   = 1,
    MainUser      = 2,
    MainError     = 3,
    MainHasData   = 4,
    MainEmptyData = 5,
    MainCommon    = 6
};

#define _VIETNAMESE              0
#define _ENGLISH                 1
#define PASSWORD_SIZE            24
#define NUMBER_OF_REPRETITITONS  2
#define FRAME_HEADER             6
uint8_t MAIN_HandleAlreadyHasData(uint8_t Source);
static void MAIN_HandlePasswordIsUser(uint8_t Source);
static void MAIN_HandlePasswordIsManager(uint8_t Source);
void MAIN_HandlePasswordCorrect(uint8_t Source);
void MAIN_HandleFpCorrect(void);
static uint8_t  MAIN_HandleCheckFp(uint8_t Source, 
                        uint8_t* PasswordSave,uint8_t* PasswordArray);
static void MAIN_HandleUserFpSetting(void);
uint8_t MAIN_HandleAlreadyHasData(uint8_t Source);
void create_task_FN_Task_Manager(void);
void task_RegisterId();
void process_main();


void MAIN_Init();
void Main_sleep_mode();




#endif /* MAIN_FUNCTIONLIST_APP__ */