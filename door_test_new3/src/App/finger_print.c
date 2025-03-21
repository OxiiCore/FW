#include "door.h"
QUEUEx_t fpCommandQueue;
FP_Command_t FP_CommandBuff[FP_COMMAND_QUEUE_SIZE];




uint8_t FP_RegisterSuccessFlag;
uint8_t FP_InquireRegisterSuccessFlag;
uint8_t FP_SaveSuccessFlag;
uint8_t FP_InquireSaveSuccessFlag;
uint8_t FP_MatchingSuccessFlag;
uint8_t FP_InquireMatchingSuccessFlag;
uint8_t FP_EnterSleepModeSuccessFlag;
uint8_t FP_RebootSuccessFlag;
uint8_t FP_InquireStateFlag;
uint8_t FP_RemoveSuccessFlag;
uint8_t FP_InquireRemoveFlag;
uint8_t FP_InquireWhetherThereIsFpFlag;
uint8_t FP_DisplayFlag;
uint16_t ID_Result = 0;
uint8_t BuffRxTx[30];
uint8_t t1, t2, t3, t4;
uint8_t FpCheckSleepMode = 1;
// typedef void (*FP_CommandHandle_t)(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
// typedef struct FP_CommandInfor_t
// {
//     uint8_t* cmdID;
//     FP_CommandHandle_t fpHandle;
// }FP_CommandInfor_t;


uint8_t FP_Register[2] = {0x01, 0x11};
uint8_t FP_Inquire_Register_Result[2] = {0x01, 0x12};
uint8_t FP_Save[2] = {0x01, 0x13};
uint8_t FP_Inquire_Save_Result[2] = {0x01, 0x14};
uint8_t FP_Cancel_Fp_Register[2] = {0x01, 0x15};
uint8_t FP_Update_Storage_Charaterist[2] = {0x01, 0x16};
uint8_t FP_Check_FP_Update_Storage_Charaterist[2] = {0x01, 0x17};
uint8_t FP_Matching[2] = {0x01, 0x21};
uint8_t FP_Inquire_Matching_Result[2] = {0x01, 0x22};
uint8_t FP_Remove_FP_Characterist[2] = {0x01, 0x31};
uint8_t FP_Inquire_Clear_Result_FP[2] = {0x01, 0x32};
uint8_t FP_Inquire_Whether_There_Is_FP[2] = {0x01, 0x33};
uint8_t FP_Inquire_State_Of_FP[2] = {0x01, 0x35};
uint8_t FP_Config_Register[2] = {0x01, 0x41};
uint8_t FP_Inquire_Config_Register[2] = {0x01, 0x42};
uint8_t FP_Reboot[2] = {0x02, 0x02};
uint8_t FP_Sleep_Mode[2] = {0x02, 0x0C};
uint8_t FP_Display[2] = {0x02, 0x0F};


static void FP_Register_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Inquire_Register_Result_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Save_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Inquire_Save_Result_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Cancel_Fp_Register_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Update_Storage_Charaterist_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Check_FP_Update_Storage_Charaterist_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Matching_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Inquire_Matching_Result_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Remove_FP_Characterist_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Inquire_Clear_Result_FP_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Inquire_Whether_There_Is_FP_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Inquire_State_Of_FP_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Config_Register_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Inquire_Config_Register_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Reboot_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Sleep_Mode_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
static void FP_Display_Handle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);

static const FP_CommandInfor_t FP_MapFunc[] = 
{
    {FP_Register, FP_Register_Handle},
    {FP_Inquire_Register_Result, FP_Inquire_Register_Result_Handle},
    {FP_Save, FP_Save_Handle},
    {FP_Inquire_Save_Result, FP_Inquire_Save_Result_Handle},
    {FP_Cancel_Fp_Register, FP_Cancel_Fp_Register_Handle},
    {FP_Update_Storage_Charaterist, FP_Update_Storage_Charaterist_Handle},
    {FP_Check_FP_Update_Storage_Charaterist, FP_Check_FP_Update_Storage_Charaterist_Handle},
    {FP_Matching, FP_Matching_Handle},
    {FP_Inquire_Matching_Result, FP_Inquire_Matching_Result_Handle},
    {FP_Remove_FP_Characterist, FP_Remove_FP_Characterist_Handle},
    {FP_Inquire_Clear_Result_FP, FP_Inquire_Clear_Result_FP_Handle},
    {FP_Inquire_Whether_There_Is_FP, FP_Inquire_Whether_There_Is_FP_Handle},
    {FP_Inquire_State_Of_FP, FP_Inquire_State_Of_FP_Handle},
    {FP_Config_Register, FP_Config_Register_Handle},
    {FP_Inquire_Config_Register, FP_Inquire_Config_Register_Handle},
    {FP_Reboot, FP_Reboot_Handle},
    {FP_Sleep_Mode, FP_Sleep_Mode_Handle},
    {FP_Display, FP_Display_Handle}
};

void FINGERPRINT_AppHandle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff)
{
    // printf("FINGERPRINT [0]- 0x%02X - [1] - 0x%02X\n", Cmd_H, Cmd_L);
    for(int i=0;i<sizeof(FP_MapFunc)/sizeof(FP_CommandInfor_t);i++)
    {
        if((Cmd_H==FP_MapFunc[i].cmdID[0])&&(Cmd_L==FP_MapFunc[i].cmdID[1]))
        {
            FP_MapFunc[i].fpHandle(Cmd_H, Cmd_L, Length, buff);
			return;
        }
    }
}

FingerPrint_CallBack_Typedef p_FingerPrint_CallBack = 0;
void FINGERPRINT_CallBack_Init(FingerPrint_CallBack_Typedef FingerPrint_CallBack)
{
    printf(" call back init \n");
    if(FingerPrint_CallBack != 0)
    {
        p_FingerPrint_CallBack = FingerPrint_CallBack;
    }
}

    char main_cmd[16] = {0};     // Chuỗi chính (trước dấu `,`)
    char sub_param[16] = {0};    // Chuỗi phụ (sau dấu `,`)
uint8_t process_data_cmd(const char *data) {

    // // Tách dữ liệu thành phần trước và sau dấu `,`
    // memset(main_cmd, 0, sizeof(main_cmd)); // Xóa sạch bộ nhớ
    // memset(sub_param, 0, sizeof(sub_param)); // Xóa sạch bộ nhớ
    // const char *comma_pos = strchr(data, ',');
    // printk("gia tri can xu ly  \n");
    // if (comma_pos) {
    //     size_t main_cmd_len = comma_pos - data;
    //     strncpy(main_cmd, data + 0, main_cmd_len - 0);  // Bỏ đi dấu '['
    //     strncpy(sub_param, comma_pos + 1, strlen(data) - main_cmd_len - 1);  // Bỏ dấu ']' ở cuối
    // } else {
    //     printk("Du lieu khong dung dinh dang: %s\n", data);
    //     return 0;
    // }
    // // Duyệt qua bảng lệnh và xử lý lệnh nếu khớp
    // for (int i = 0; i < sizeof(FP_MapFunc) / sizeof(FP_CommandInfor_t); i++) {
    //     if (strcmp(main_cmd, FP_MapFunc[i].cmdID) == 0) {
    //         FP_MapFunc[i].fpHandle(sub_param);  // Gọi hàm xử lý với tham số
    //         return 1;
    //     }
    // }
    // printk("Lenh khong hop le: %s\n", data);
    return 0;
}

static void FP_Register_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
    printf("dang ky \n");
    
    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        FP_RegisterSuccessFlag = 1;

    }else if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0x04)
    {
        FP_RegisterSuccessFlag = 2;

    }else 
    {
        FP_RegisterSuccessFlag = 0;
    }
    
}
static void FP_Inquire_Register_Result_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
   printf("Register_Result \n");
    
    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        FP_InquireRegisterSuccessFlag = 1;
        
    }else if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0x0F)
    {
        FP_InquireRegisterSuccessFlag = 2;
        
    }else if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0x04)
    {
        FP_InquireRegisterSuccessFlag = 3;

    }else if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0x05)
    {
        FP_InquireRegisterSuccessFlag = 5;
    }else
    {
        FP_InquireRegisterSuccessFlag = 0;
    }

    
}


static void FP_Save_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
    printf("FP_Save_Handle \n");
    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        FP_SaveSuccessFlag = 1;

    }else if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==4)
    {
        FP_SaveSuccessFlag = 4;
    }else
    {
        FP_SaveSuccessFlag = 0;
    }
}


/* FUNCTION *******************************************************
 *
 * Function Name : FP_Inquire_Save_Result_Handle
 * Description   : 
 *
 * END ***********************************************************/


static void FP_Inquire_Save_Result_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
    printf("FP_Save_Handle 1\n");
    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        FP_InquireSaveSuccessFlag = 1;
        ID_Result = (buff[Length-2]&0xFF + ((buff[Length-3] << 8)&0xFF00));
 
    }else if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==4)
    {
        FP_InquireSaveSuccessFlag = 4;

    }else
    {
        FP_InquireSaveSuccessFlag = 0;
    }
}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Cancel_Fp_Register_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Cancel_Fp_Register_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{

}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Update_Storage_Charaterist_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Update_Storage_Charaterist_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{

}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Check_FP_Update_Storage_Charaterist_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Check_FP_Update_Storage_Charaterist_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{

}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Matching_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Matching_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
    // printf("FP_Matching_Handle \n");
    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        FP_MatchingSuccessFlag = 1;
    }else
    {
        FP_MatchingSuccessFlag = 0;
    }
}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Inquire_Matching_Result_Handle
 * Description   : 
 *
 * END ***********************************************************/

static void FP_Inquire_Matching_Result_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
    // printf("Inquire_Matching_Result \n");
    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        FP_InquireMatchingSuccessFlag = 1;
        ID_Result = buff[Length-3]*256 + buff[Length-2];

    }else
    {
        FP_InquireMatchingSuccessFlag = 0;
    }
}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Remove_FP_Characterist_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Remove_FP_Characterist_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        FP_RemoveSuccessFlag = 1;
    }else
    {
        FP_RemoveSuccessFlag = 0;
    }
}         

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Inquire_Clear_Result_FP_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Inquire_Clear_Result_FP_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{

    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        FP_InquireRemoveFlag = 1;
    }else
    {
        FP_InquireRemoveFlag = 0;
    }

}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Inquire_Whether_There_Is_FP_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Inquire_Whether_There_Is_FP_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0&&buff[10]==0)
    {
        FP_InquireWhetherThereIsFpFlag = 0;
    }else
    {
        FP_InquireWhetherThereIsFpFlag = 1;
    }
}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Inquire_State_Of_FP_Handle
 * Description   : 
 *
 * END ***********************************************************/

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

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Config_Register_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Config_Register_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{

}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Inquire_Config_Register_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Inquire_Config_Register_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{

}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Reboot_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Reboot_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{

}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Sleep_Mode_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Sleep_Mode_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
	if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        FpCheckSleepMode = 0;

    }else
    {
        FpCheckSleepMode = 1;
    }

}

/* FUNCTION *******************************************************
 *
 * Function Name : FP_Display_Handle
 * Description   : 
 *
 * END ***********************************************************/
static void FP_Display_Handle(u8 Cmd_H, u8 Cmd_L, u8 Length, u8* buff)
{
    if(buff[6]==0&&buff[7]==0&&buff[8]==0&&buff[9]==0)
    {
        FP_DisplayFlag = 1;
        
    }else
    {
        FP_DisplayFlag = 0;
    }
}





uint8_t FP_Matching_5[5] = {0x00, 0x01,0x00,0x00,0xDE};

uint8_t FP_Matching_5_15_16[2] = {0x01, 0x13};

uint8_t FP_Inquire_Matching_Result_5[2] = {0x01, 0x22};
uint8_t FP_Register_5[5] = {0x00, 0x00,0x00,0x00,0x00};
uint8_t FP_Register_5_15_16[2] = {0x01, 0x11};

uint8_t FP_Inquire_Register_Result_5[5] = {0x00, 0x00,0x01,0x00,0x00};
uint8_t FP_Save_5[5] = {0x00, 0x00,0x10,0x00,0xEC};
uint8_t FP_Save_5_15_16[2] = {0x01, 0x13};

uint8_t FP_Inquire_Save_Result_5[5] = {0x00, 0x00,0x10,0x00,0x00};
uint8_t FP_Cancel_Fp_Register_5[5] = {0x00, 0x00,0x01,0x00,0x00};

typedef void (*HandleFunc)(uint8_t *);

// Khai báo mảng các con trỏ hàm và dữ liệu
typedef struct {
    uint8_t *data;
    HandleFunc handler;
} Command;

static void FP_Register_Handle_5(uint8_t* data)
{
    // printf("FP_1:");
    //     for (int i = 0; i < 5; i++) {
    //     printf("0x%02X ", data[i]);
    // }
    // printf("\n");
    
    // FP_process_5_byte(data);
}

void FP_Register_Handle_5_15_16(uint8_t* data) {
    // Kiểm tra byte 15 và byte 16 (tức là data[14] và data[15])
    if (data[14] == 0x01 && data[15] == 0x11) {
        printf("Byte 15 và 16 khớp! Thực hiện xử lý tại đây.\n");
    } else {
        printf("Byte 15 và 16 không khớp.\n");
    }
}
static void FP_Inquire_Register_Result_Handle_5(uint8_t* data)
{
        printf("FP_2:");
        for (int i = 0; i < 5; i++) {
        printf("0x%02X ", data[i]);
    }
    printf("\n");
}
static void FP_Save_Handle_5(uint8_t* data)
{
        printf("FP_11:");
        for (int i = 0; i < 5; i++) {
        printf("0x%02X ", data[i]);
    }
    printf("\n");
}
static void FP_Inquire_Save_Result_Handle_5(uint8_t* data)
{
        printf("FP_:");
        for (int i = 0; i < 5; i++) {
        printf("0x%02X ", data[i]);
    }
    printf("\n");
}

Command commands[] = {
    {FP_Register_5, FP_Register_Handle_5},
    {FP_Register_5_15_16, FP_Register_Handle_5_15_16},
    {FP_Inquire_Register_Result_5, FP_Inquire_Register_Result_Handle_5},
    {FP_Save_5, FP_Save_Handle_5},
    {FP_Inquire_Save_Result_5, FP_Inquire_Save_Result_Handle_5}
    // Thêm các mục khác nếu cần
};

// Hàm xử lý mảng dữ liệu
void handleCommand(uint8_t *data) {
    for (int i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        if (memcmp(data, commands[i].data, 3) == 0) {
            // Nếu dữ liệu khớp, gọi hàm xử lý tương ứng
            commands[i].handler(data);
            return;
        }
    }
    printf("lenh ko phu hophop\n");
}

void handleCommand_15_16(uint8_t *data) {
    for (int i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        if (memcmp(data, commands[i].data, 2) == 0) {
            // Nếu dữ liệu khớp, gọi hàm xử lý tương ứng
            commands[i].handler(data);
            return;
        }
    }
    printf("lenh ko phu hophop\n");
}


volatile uint8_t Temper_Flag = 0;
uint8_t FINGERPRINT_RegisterID(void)
{
    uint8_t Step = 1;
    uint8_t SmallsStep = 1;
    uint32_t StartTime = 0;
    uint8_t delaytime = 100;

        while(FP_CheckQueue() == 0)
    {
        FINGERPRINT_GetQueue();
    }

    while((Temper_Flag==0))
    {
        switch (Step)
        {
        case Step_1:
            {
                switch (SmallsStep)
                {
                case 1:
                    {
                        FINGERPRINT_DisPlay(Green);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();
                  

                        if(FP_DisplayFlag == 1)
                        {
                            FP_DisplayFlag = 0;
                            SmallsStep = 2;
                        }else
                        {
                            SmallsStep = 1;
                        }
                    }
                    break;

                case 2:
                    {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();
                     

                        if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                                FP_InquireRegisterSuccessFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }else
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }
                    }
                    break;
                
                case 3:
                    {
                        FINGERPRINT_Register(Step_1);
                        delay_ms(delaytime + 20);
                        FINGERPRINT_Proc();
                      

                        if(FP_RegisterSuccessFlag == 1)
                        {
                            SmallsStep = 4;
                            FP_RegisterSuccessFlag = 0;

                        }else if(FP_RegisterSuccessFlag == 2)
                        {
                            SmallsStep = 3;

                        }else
                        {
                            SmallsStep = 3;
                        }

                    }
                    break;

                case 4:
                    {
                        FINGERPRINT_RegisterResult();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();
                      

                        if(FP_InquireRegisterSuccessFlag == 1)
                        {
                            SmallsStep = 5;
                            FP_InquireRegisterSuccessFlag = 0;

                        }else if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            SmallsStep = 2;

                        }else if(FP_InquireRegisterSuccessFlag == 3)
                        {
                            SmallsStep = 4;

                        }else if(FP_InquireRegisterSuccessFlag == 5)
                        {
                            SmallsStep = 3;
                        }
                        else
                        {
                            SmallsStep = 4;
                        }
                    }
                    break;
                
                case 5:
                    {
                        FINGERPRINT_DisPlay(NoColor);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();
                      

                        if(FP_DisplayFlag == 1)
                        {
                            SmallsStep = 6;
                            FP_DisplayFlag = 0;
                           
                        }else
                        {
                            SmallsStep = 5;
                        }
                    }
                    break;

                case 6:
                    {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();
                     

                        if(FP_InquireStateFlag == 0)
                        {
                            SmallsStep = 1;
                            Step = 2;
                        }else
                        {
                            SmallsStep = 6;
                            FP_InquireStateFlag = 1;
                        }
                    }
                    break;
                
                default:
                    break;
                }

            }
            break;
        case Step_2:
            {
                switch (SmallsStep)
                {
                case 1:
                    {
                        FINGERPRINT_DisPlay(Green);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_DisplayFlag == 1)
                        {
                            FP_DisplayFlag = 0;
                            SmallsStep = 2;
                        }else
                        {
                            SmallsStep = 1;
                        }
                    }
                    break;

                case 2:
                    {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                                FP_InquireRegisterSuccessFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }else
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }
                    }
                    break;
                
                case 3:
                    {
                        FINGERPRINT_Register(Step_2);
                        delay_ms(delaytime + 20);
                
                        FINGERPRINT_Proc();
                        if(FP_RegisterSuccessFlag == 1)
                        {
                            SmallsStep = 4;
                            FP_RegisterSuccessFlag = 0;

                        }else if(FP_RegisterSuccessFlag == 2)
                        {
                            SmallsStep = 3;
                        }else
                        {
                            SmallsStep = 3;
                        }

                    }
                    break;

                case 4:
                    {
                        FINGERPRINT_RegisterResult();
                        delay_ms(delaytime);
                     
                        FINGERPRINT_Proc();
                        if(FP_InquireRegisterSuccessFlag == 1)
                        {
                            SmallsStep = 5;
                            FP_InquireRegisterSuccessFlag = 0;

                        }else if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            SmallsStep = 2;
          
                        }else if(FP_InquireRegisterSuccessFlag == 3)
                        {
                            SmallsStep = 4;

                        }else if(FP_InquireRegisterSuccessFlag == 5)
                        {
                            SmallsStep = 3;
                        }else
                        {
                            SmallsStep = 4;
                        }
                    }
                    break;
                
                case 5:
                    {
                        FINGERPRINT_DisPlay(NoColor);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();           

                        if(FP_DisplayFlag == 1)
                        {
                            SmallsStep = 6;
                            FP_DisplayFlag = 0;
                        
                        }else
                        {
                            SmallsStep = 5;
                        }
                    }
                    break;

                case 6:
                    {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_InquireStateFlag == 0)
                        {
                            SmallsStep = 1;
                            Step = 3;
                        }else
                        {
                            SmallsStep = 6;
                            FP_InquireStateFlag = 1;
                        }
                    }
                    break;
                
                default:
                    break;
                }
            }
            break;
        case Step_3:
            {
                switch (SmallsStep)
                {
                case 1:
                    {
                        FINGERPRINT_DisPlay(Green);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_DisplayFlag == 1)
                        {
                            FP_DisplayFlag = 0;
                            SmallsStep = 2;
                        }else
                        {
                            SmallsStep = 1;
                        }
                    }
                    break;

                case 2:
                    {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                                FP_InquireRegisterSuccessFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }else
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }
                    }
                    break;
                
                case 3:
                    {
                        FINGERPRINT_Register(Step_3);
                        delay_ms(delaytime + 20);
                      
                        FINGERPRINT_Proc();
                        if(FP_RegisterSuccessFlag == 1)
                        {
                            SmallsStep = 4;
                            FP_RegisterSuccessFlag = 0;

                        }else if(FP_RegisterSuccessFlag == 2)
                        {
                            SmallsStep = 3;

                        }else
                        {
                            SmallsStep = 3;
                        }

                    }
                    break;

                case 4:
                    {
                        FINGERPRINT_RegisterResult();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_InquireRegisterSuccessFlag == 1)
                        {
                            SmallsStep = 5;
                            FP_InquireRegisterSuccessFlag = 0;

                        }else if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            SmallsStep = 2;
 
                        }else if(FP_InquireRegisterSuccessFlag == 3)
                        {
                            SmallsStep = 4;

                        }else if(FP_InquireRegisterSuccessFlag == 5)
                        {
                            SmallsStep = 3;
                        }else
                        {
                            SmallsStep = 4;
                        }
                    }
                    break;
                
                case 5:
                    {
                        FINGERPRINT_DisPlay(NoColor);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_DisplayFlag == 1)
                        {
                            SmallsStep = 6;
                            FP_DisplayFlag = 0;
                  
                        }else
                        {
                            SmallsStep = 5;
                        }
                    }
                    break;

                case 6:
                    {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_InquireStateFlag == 0)
                        {
                            SmallsStep = 1;
                            Step = 4;
                        }else
                        {
                            SmallsStep = 6;
                            FP_InquireStateFlag = 1;
                        }
                    }
                    break;
                
                default:
                    break;
                }
            }
            break;
        case Step_4:
            {
                switch (SmallsStep)
                {
                case 1:
                    {
                        FINGERPRINT_DisPlay(Green);
                        delay_ms(delaytime);
                   
                        FINGERPRINT_Proc();
                        if(FP_DisplayFlag == 1)
                        {
                            FP_DisplayFlag = 0;
                            SmallsStep = 2;
                        }else
                        {
                            SmallsStep = 1;
                        }
                    }
                    break;

                case 2:
                    {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                                FP_InquireRegisterSuccessFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }else
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }
                    }
                    break;
                
                case 3:
                    {
                        FINGERPRINT_Register(Step_4);
                        delay_ms(delaytime + 20);
                        FINGERPRINT_Proc();

                        if(FP_RegisterSuccessFlag == 1)
                        {
                            SmallsStep = 4;
                            FP_RegisterSuccessFlag = 0;

                        }else if(FP_RegisterSuccessFlag == 2)
                        {
                            SmallsStep = 3;

                        }else
                        {
                            SmallsStep = 3;
                        }

                    }
                    break;

                case 4:
                    {
                        FINGERPRINT_RegisterResult();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_InquireRegisterSuccessFlag == 1)
                        {
                            SmallsStep = 5;
                            FP_InquireRegisterSuccessFlag = 0;

                        }else if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            SmallsStep = 2;

                        }else if(FP_InquireRegisterSuccessFlag == 3)
                        {
                            SmallsStep = 4;
                        }else if(FP_InquireRegisterSuccessFlag == 5)
                        {
                            SmallsStep = 3;
                        }else
                        {
                            SmallsStep = 4;
                        }

                    }
                    break;
                
                case 5:
                    {
                        FINGERPRINT_DisPlay(NoColor);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_DisplayFlag == 1)
                        {
                            SmallsStep = 6;
                            FP_DisplayFlag = 0;
                   
                        }else
                        {
                            SmallsStep = 5;
                        }
                    }
                    break;

                case 6:
                    {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
              
                        FINGERPRINT_Proc();
                        if(FP_InquireStateFlag == 0)
                        {
                            SmallsStep = 1;
                            Step = 5;
                        }else
                        {
                            SmallsStep = 6;
                            FP_InquireStateFlag = 1;
                        }
                    }

                    break;
                
                default:
                    break;
                }
            }
            break;
        case Step_5:
            {
                switch (SmallsStep)
                {
                case 1:
                    {
                        FINGERPRINT_DisPlay(Green);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_DisplayFlag == 1)
                        {
                            FP_DisplayFlag = 0;
                            SmallsStep = 2;
                        }else
                        {
                            SmallsStep = 1;
                        }
                    }
                    break;

                case 2:
                    {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
      
                        FINGERPRINT_Proc();
                        if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                                FP_InquireRegisterSuccessFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }else
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }
                    }
                    break;
                
                case 3:
                    {
                        FINGERPRINT_Register(Step_5);
                        delay_ms(delaytime + 20);
             
                        FINGERPRINT_Proc();
                        if(FP_RegisterSuccessFlag == 1)
                        {
                            SmallsStep = 4;
                            FP_RegisterSuccessFlag = 0;

                        }else if(FP_RegisterSuccessFlag == 2)
                        {
                            SmallsStep = 3;

                        }else
                        {
                            SmallsStep = 3;
                        }

                    }
                    break;

                case 4:
                    {
                        FINGERPRINT_RegisterResult();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();
                        if(FP_InquireRegisterSuccessFlag == 1)
                        {
                            SmallsStep = 5;
                            FP_InquireRegisterSuccessFlag = 0;

                        }else if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            SmallsStep = 2;

                        }else if(FP_InquireRegisterSuccessFlag == 3)
                        {
                            SmallsStep = 4;

                        }else if(FP_InquireRegisterSuccessFlag == 5)
                        {
                            SmallsStep = 3;
                        }else
                        {
                            SmallsStep = 4;
                        }
                    }
                    break;
                
                case 5:
                    {
                        FINGERPRINT_DisPlay(NoColor);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_DisplayFlag == 1)
                        {
                            SmallsStep = 6;
                            FP_DisplayFlag = 0;
                          
                        }else
                        {
                            SmallsStep = 5;
                        }
                    }
                    break;

                case 6:
                   {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
                   
                        FINGERPRINT_Proc();
                        if(FP_InquireStateFlag == 0)
                        {
                            SmallsStep = 1;
                            Step = 6;
                        }else
                        {
                            SmallsStep = 6;
                            FP_InquireStateFlag = 1;
                        }
                    }
                    break;
                
                default:
                    break;
                }
            }
            break;
        case Step_6:
            {
                switch (SmallsStep)
                {
                case 1:
                    {
                        FINGERPRINT_DisPlay(Green);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_DisplayFlag == 1)
                        {
                            FP_DisplayFlag = 0;
                            SmallsStep = 2;
                        }else
                        {
                            SmallsStep = 1;
                        }
                    }
                    break;

                case 2:
                    {
                        FINGERPRINT_FingerprintState();
                        delay_ms(delaytime);
                    
                        FINGERPRINT_Proc();
                        if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                                FP_InquireRegisterSuccessFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }else
                        {
                            if(FP_InquireStateFlag == 1)
                            {
                                SmallsStep = 3;
                                FP_InquireStateFlag = 0;
                            }else
                            {
                                SmallsStep = 2;
                            }
                        }
                    }
                    break;
                
                case 3:
                    {
                        FINGERPRINT_Register(Step_6);
                        delay_ms(delaytime + 20);
                    
                        FINGERPRINT_Proc();
                        if(FP_RegisterSuccessFlag == 1)
                        {
                            SmallsStep = 4;
                            FP_RegisterSuccessFlag = 0;

                        }else if(FP_RegisterSuccessFlag == 2)
                        {
                            SmallsStep = 3;

                        }else
                        {
                            SmallsStep = 3;
                        }

                    }
                    break;

                case 4:
                    {
                        FINGERPRINT_RegisterResult();
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();

                        if(FP_InquireRegisterSuccessFlag == 1)
                        {
                            SmallsStep = 5;
                            FP_InquireRegisterSuccessFlag = 0;

                        }else if(FP_InquireRegisterSuccessFlag == 2)
                        {
                            SmallsStep = 2;
          
                        }else if(FP_InquireRegisterSuccessFlag == 3)
                        {
                            SmallsStep = 4;

                        }else if(FP_InquireRegisterSuccessFlag == 5)
                        {
                            SmallsStep = 3;
                        }else
                        {
                            SmallsStep = 4;
                        }

                    }
                    break;
                
                case 5:
                    {
                        FINGERPRINT_DisPlay(NoColor);
                        delay_ms(delaytime);
                        FINGERPRINT_Proc();
                        FP_DisplayFlag = 0;
                        SmallsStep = 1;
                        Step = 1;
                     
                        return Success;

                    }
                    break;
                
                default:
                    break;
                }
            }
            break;
        }
    }

    return Failure;
}

uint8_t FINGERPRINT_SaveID(uint16_t ID)
{
    uint8_t SmallsStep = 1;
    uint32_t StartTime = 0; 
    ID_Result = 0;
    while((Temper_Flag==0))
    {
        while(FP_CheckQueue() == 0)
        {
            FINGERPRINT_Proc();
        }
        switch (SmallsStep)
        {
        case 1:
            {
                FINGERPRINT_SaveFingerPrint(ID);

                if(FP_SaveSuccessFlag == 1)
                {
                    FP_SaveSuccessFlag = 0;
                    SmallsStep = 2;
                }else
                {
                    SmallsStep = 1;
                }
            }
            break;
        
        case 2:
            {
                FINGERPRINT_SaveFingerPrintResult();

                if(FP_InquireSaveSuccessFlag == 1)
                {
                    if(ID_Result >= 100)
                    {
                        return Failure;
                    }else
                    {
                        FP_InquireSaveSuccessFlag = 0;
                        SmallsStep = 3;
                    }
                }else
                {
                    SmallsStep = 2;
                }
            }
            break;

        case 3:
            {
                FINGERPRINT_DisPlay(GreenWithBlue);

                if(FP_DisplayFlag == 1)
                {
                    FP_DisplayFlag = 0;
                    SmallsStep = 1;
                    return Success;
                }else
                {
                    SmallsStep = 3;
                }
            }
            break;

        default:
            break;
        }
    }
    return Failure;

}


uint8_t FINGERPRINT_Proc(void)
{
    FP_Command_t fpCommand;
    if(!QUEUE_Empty(&fpCommandQueue))
    {
        QUEUE_Get(&fpCommandQueue, (u8*)&fpCommand);
        if(p_FingerPrint_CallBack != 0)
        {
            p_FingerPrint_CallBack(fpCommand.buffdata[4], 
                fpCommand.buffdata[5], fpCommand.data_len[1], &fpCommand.buffdata[0]);   
            return 1;
        }
    }
    return 0;
}



uint8_t FINGERPRINT_GetQueue(void)
{
    FP_Command_t fpCommand;
    if(!QUEUE_Empty(&fpCommandQueue))
    {
        QUEUE_Get(&fpCommandQueue, (u8*)&fpCommand);
        return 1;
    }
    return 0;
}
uint8_t FP_CheckQueue(void)
{
    if(QUEUE_Empty(&fpCommandQueue) == 1)   return 1;
    else    return 0;
}
uint8_t FP_DeleteQueue(void)
{
    QUEUE_Delete(&fpCommandQueue);
    return 0;
}

uint8_t MAIN_HandleAddNewFp(uint8_t *PaBuff)
{
    uint8_t Key = 0;
        
    Key = FINGERPRINT_RegisterID();

    switch (Key)
    {
    case '*':
        return '*';

    case Success:
   
        return '#';

    case Failure:
        return 0;
    
    default:
        break;
    }

    return 0;
}



