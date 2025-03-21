#include "door.h"

#define BUFF_MAX_DATA                            49
typedef void (*FP_CommandHandle_t)(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
typedef struct FP_CommandInfor_t
{

    uint8_t* cmdID;
    FP_CommandHandle_t fpHandle;
}FP_CommandInfor_t;

typedef struct  FP_Command_t
{
    // u8 frame_header[8];
    uint8_t data_len[2];
    // u8 check_sum_1;
    uint8_t buffdata[BUFF_MAX_DATA];
}FP_Command_t;


typedef enum{
    NoColor = 0,
    Green = 1,
    Red = 2,
    GreenWithRed = 3,
    Blue = 4,
    RedWithBlue = 5,
    GreenWithBlue = 6,
}TableOfColor;

extern uint8_t button2_pressed;
void FINGERPRINT_RegisterResult(void);
void FINGERPRINT_DisPlay(uint8_t color);
void FINGERPRINT_ClearAllID(void);
void test_FINGERPRINT_Register(uint8_t step_test);
uint16_t FINGERPRINT_ShearchID(void);
void FINGERPRINT_Send(uint8_t* buff, uint8_t length);
uint8_t process_data_cmd(const char *data);
void handleCommand(uint8_t *data);
void FINGERPRINT_Register(uint8_t step);
void FINGERPRINT_SaveFingerPrint(uint16_t ID);
uint16_t FINGERPRINT_ShearchID_new(void);
uint8_t FINGERPRINT_RegisterID(void);
uint8_t FINGERPRINT_SaveID(uint16_t ID);
void FINGERPRINT_ClearAllID(void);
void FINGERPRINT_EnterSleepMode(uint8_t mode);
uint8_t FINGERPRINT_Proc(void);
uint8_t FINGERPRINT_GetQueue(void);
uint8_t FP_CheckQueue(void);
uint8_t MAIN_HandleAddNewFp(uint8_t *PaBuff);
void FINGERPRINT_CancelRegister(void);
