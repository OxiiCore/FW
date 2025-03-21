/**
 ******************************************************************************
 * @file    espUart.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "espUart.h"
#include "softDebug.h"
#include "DSpotter/DbgTrace.h"
#include "driver.h"
#include "uartMcu.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
/*Hardware design by SMT*/
#define HARD_VER_NUM  3
#define VERSION_SOFTWARE 6
#define MODEL_NUM MODEL_RA_VOICE_4_NUT_VER2
#define MAX_LEN_CMD_NAME (15)
#define MAX_NUM_CMD (22)
#define MAX_NUM_STR (2)
#define MSG_FIELDS_MAX 5

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern buffer_t g_espUart;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef void(*cmd_ptr_function)(char* , char* );

typedef struct
{
    uint16_t cmd_id;
    const char cmd_name[MAX_LEN_CMD_NAME];
    cmd_ptr_function ptr_fun;
} command_packet_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool g_ioTestEn = false;
static char bufTrim[MAX_NUM_DATA];
uint8_t wifiState = WIFI_STATE_TO_MCU_DISCONNECT;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void uart_handleVersion(char* data_in, char* data_out);
void uart_handle_ControlProperty(char* data_in, char* data_out);
void uart_handle_GetIo(char* data_in, char* data_out);
void uart_handle_wifiState(char* data_in, char* data_out);
void uart_handle_UartRespondCmd(char* data_in, char* data_out);
void uart_handle_handleBleWifi(char* data_in, char* data_out);
void uart_handle_handleSetId(char* data_in, char* data_out);
void uart_handle_handleGetId(char* data_in, char* data_out);
void uart_handle_handleRegStore(char* data_in, char* data_out);
void uart_handle_handleRegStt(char* data_in, char* data_out);
void uart_handle_handleGetPassword(char* data_in, char* data_out);
void uart_handle_handleGetHwFw(char* data_in, char* data_out);
void uart_handle_handleTestReset(char* data_in, char* data_out);
void uart_hanlde_handleTestBootLoader(char* data_in, char* data_out);
void uart_handle_handleBleName(char* data_in, char* data_out);
void uart_handle_voiceCmd(char* data_in, char* data_out);
void uart_handle_voiceCmdOnline(char* data_in, char* data_out);
void uart_hanlde_handleTestCertificate(char* data_in, char* data_out);
void uart_handle_handleBslPassword(char* data_in, char* data_out);
void uart_handle_HandleIoTestEn(char* data_in, char* data_out);
void uart_handle_HandleOutSet(char* data_in, char* data_out);
void uart_handle_HandleInCheck(char* data_in, char* data_out);

/*******************************************************************************
 * Command
 ******************************************************************************/
command_packet_t cmd_user[MAX_NUM_CMD] =
{
    {1,"MCU_INFO",uart_handleVersion},
    {2,"CP", uart_handle_ControlProperty},
    {3,"GET_IO", uart_handle_GetIo},
    {4,"WIFI_STATE", uart_handle_wifiState},
    {5,"RSP", uart_handle_UartRespondCmd},
    {6,"BLE_WIFI",uart_handle_handleBleWifi},
    {7,"SET_ID",uart_handle_handleSetId},
    {8,"GET_ID",uart_handle_handleGetId},
    {9,"REG_STORE",uart_handle_handleRegStore},
    {10,"REG_STT",uart_handle_handleRegStt},
    {11,"GET_PW",uart_handle_handleGetPassword},
    {12,"GET_HW_FW",uart_handle_handleGetHwFw},
    {13,"RQS_RESET",uart_handle_handleTestReset},       //esp reset
    {14,"RQS_BLD", uart_hanlde_handleTestBootLoader},
    {15,"BLE_NAME", uart_handle_handleBleName},
    {16,"VOICE_CMD", uart_handle_voiceCmd},
    {17,"ONLINE_CMD", uart_handle_voiceCmdOnline},
    {18,"RQS_CERTIFI", uart_hanlde_handleTestCertificate},
    {19,"BSL_PW",uart_handle_handleBslPassword},
    {20,"IOTEST_EN", uart_handle_HandleIoTestEn},
    {21,"OUT_SET",uart_handle_HandleOutSet},
    {22,"IN_CHECK",uart_handle_HandleInCheck},
};

/*******************************************************************************
 * Code
 ******************************************************************************/
void espUart_sendMeassage(char* str)
{
    DbgUartTrace(str);
}

void uart_handleVersion(char* data_in, char* data_out)
{
    char buf[50] = "";
    sprintf(buf,"[MCU_INFO,HW-%d,FW-%d,MD-%d]",HARD_VER_NUM,VERSION_SOFTWARE,MODEL_NUM);
    espUart_sendMeassage(buf);
}

void uart_handle_ControlProperty(char* data_in, char* data_out)
{
    //k xu li, vi da forward cho mcu
//    char* property = NULL;
//    char* data = NULL;
//    char* ptok = strtok(data_in,",");
//    if(ptok == NULL)
//    {
//        return;
//    }
//    property = ptok;
//    ptok = strtok(NULL, ",");
//    if(ptok == NULL)
//    {
//        return;
//    }
//    data = ptok;
//
//
//    if(strcmp(property, PRO_SWITCH) == 0)
//    {
//        char *id = NULL;
//        char* state = NULL;
//        ptok = strtok(data,":");
//        if(ptok == NULL) return;
//        id = ptok;
//        ptok = strtok(NULL, ":");
//        if(ptok == NULL) return;
//        state = ptok;
//        uint8_t id_int = (uint8_t)atoi(id);
//        uint8_t state_int = (uint8_t)atoi(state);
//        //control_espSetSwitchState(id_int, state_int);
//    }
//    else if(strcmp(property, PRO_LOCK_TOUCH) == 0)
//    {
//        //btn_setLockTouch((bool)atoi(data));
//    }







}

void uart_handle_GetIo(char* data_in, char* data_out)
{
    //k xu li, vi da forward cho mcu
//    btn_setUpLockTouch();
//    control_setNeedUpAllSwitch();
}

//[WIFI_STATE,%d]
void uart_handle_wifiState(char* data_in, char* data_out)
{
    wifiState = atoi(data_in);
    DEBUG("wifi state: %d\n",wifiState);
}

void uart_handle_UartRespondCmd(char* data_in, char* data_out)
{

}

void uart_handle_handleBleWifi(char* data_in, char* data_out)
{

}

void uart_handle_handleSetId(char* data_in, char* data_out)
{

}

void uart_handle_handleGetId(char* data_in, char* data_out)
{

}

void uart_handle_handleRegStore(char* data_in, char* data_out)
{

}

void uart_handle_handleRegStt(char* data_in, char* data_out)
{

}

void uart_handle_handleGetPassword(char* data_in, char* data_out)
{

}

void uart_handle_handleGetHwFw(char* data_in, char* data_out)
{

}

void uart_handle_handleTestReset(char* data_in, char* data_out)
{
    R_IOPORT_PinWrite(&g_ioport_ctrl, PIN_RST_ESP, BSP_IO_LEVEL_LOW);
    R_BSP_SoftwareDelay(10, BSP_DELAY_UNITS_MILLISECONDS);
    R_IOPORT_PinWrite(&g_ioport_ctrl, PIN_RST_ESP, BSP_IO_LEVEL_HIGH);
}

void uart_hanlde_handleTestBootLoader(char* data_in, char* data_out)
{

}

void uart_handle_handleBleName(char* data_in, char* data_out)
{

}

void uart_handle_voiceCmd(char* data_in, char* data_out)
{

}

void uart_handle_voiceCmdOnline(char* data_in, char* data_out)
{

}

void uart_hanlde_handleTestCertificate(char* data_in, char* data_out)
{

}

void uart_handle_handleBslPassword(char* data_in, char* data_out)
{

}

void uart_handle_HandleIoTestEn(char* data_in, char* data_out)
{
//    espUart_sendMeassage("[IOTEST_EN,1]");
    g_ioTestEn = true;
}

void uart_handle_HandleOutSet(char* data_in, char* data_out)
{

}

void uart_handle_HandleInCheck(char* data_in, char* data_out)
{
    char data[20] = {0};
    //parser data in uart then handle

    char    *msg_field[MSG_FIELDS_MAX];

    char    *msg_token;

    // generic indexers
    int     i;
    //  len  = MIN(19,strlen_s((char*)value));
    strcpy(data,data_in);
    memset( msg_field, 0x00, sizeof(msg_field));
    i               = 0;
    msg_token       = data;
    msg_field[i]    = msg_token;

    while (*msg_token != '\0')
    {
        if ( *msg_token == ':' )
        {
            // terminate string after field separator or end-of-message characters
            *msg_token = '\0';
            // save position of the next token
            msg_field[++i] = msg_token + 1;
        }
        msg_token++;
    }
    if(i<1) return;
    int input = atoi((char*)msg_field[0]);
    int lever = atoi((char*)msg_field[1]);
    bsp_io_level_t pinLevel = 0;
    uint8_t ret = 0;
    switch (input) {
    case 1: // ap thap

        break;
    case 2: // ap cap

        break;
    case 3:
        break;
    default:
        break;
    }
}

void espUart_ProcessFrame(uint8_t* data_in, uint16_t length)
{
    uint16_t i =0;
    uint8_t data_reply[200] = {0};
    uint8_t* ptr_arr[MAX_NUM_STR] = {NULL, NULL};
    uint8_t num_ptr = 0;
    uint8_t num_cmd =0;
    uint8_t* buf_data_in = NULL;
    buf_data_in = data_in;

        if((buf_data_in[0]== '[') && (buf_data_in[length-1]== ']'))
        {
            ptr_arr[num_ptr] = buf_data_in +1;
            while(i < length )
            {
                if(buf_data_in[i] == ',')
                {

                    num_ptr++;
                    if(num_ptr == MAX_NUM_STR) break;
                    buf_data_in[i] = '\0';
                    ptr_arr[num_ptr] = buf_data_in+i+1;
                }
                i++;
            }
                buf_data_in[length-1] = '\0';

            for( num_cmd = 0; num_cmd < MAX_NUM_CMD; num_cmd++)
            {
                if(strcmp((const char*)ptr_arr[0], cmd_user[num_cmd].cmd_name) ==0)
                {
                    cmd_user[num_cmd].ptr_fun((char*)ptr_arr[1], (char*)data_reply);
//                  uartHandle_reply(cmd_user[num_cmd].cmd_id, (uint8_t*)cmd_user[num_cmd].cmd_name,(uint8_t*)data_reply);
                    break;
                }
            }

        }
        else
        {
            //uartHandle_transmitData((uint8_t*)"command not support",19);
        }

}

void espUart_sendResetToEsp()
{
    espUart_sendMeassage("[MCU_RESET,0]");
}

void espUart_sendWifiConfigToEsp()
{
    espUart_sendMeassage("[Wifi_conf,1]");
}

void espUart_sendSwitchState(uint8_t id, uint8_t state)
{
    char buf[100];
    sprintf(buf,"[UP,"PRO_SWITCH",%d:%d]",id,state);
    espUart_sendMeassage(buf);
}

void espUart_sendLockTouch(uint8_t state)
{
    char buf[100];
    sprintf(buf,"[UP,"PRO_LOCK_TOUCH",%d]",state);
    espUart_sendMeassage(buf);
}

uint16_t espUart_trimFrame(char* bufOrigin, char* bufTem)
{
    uint16_t idxStart = 0, idxEnd = 0;
    bool hasStart = false;
    for(uint16_t i = 0; i < strlen(bufOrigin); i++)
    {
        if(bufOrigin[i] == '[')
        {
            idxStart = i;
            hasStart = true;
        }
        if(hasStart && bufOrigin[i] == ']')
        {
            idxEnd = i;
            break;
        }
    }
    if(idxEnd != 0)
    {
        memcpy(bufTem, bufOrigin, (idxEnd - idxStart + 1));
        bufTem[idxEnd - idxStart + 1] = '\0';
//        DEBUG("TRIM UART ESP: %s\n",bufTem);
    }
    return idxEnd;
}

void espUart_Task(void)
{
    if(g_espUart.State > 0)
    {
        if(--g_espUart.State == 0)
        {
            g_espUart.Data[g_espUart.Index] = '\0';
//            UART_MCUUartSendFrame((uint8_t*)g_mcuUartBuf.Data, g_mcuUartBuf.Index);
            DEBUG("RX-ESP: length [%d]: %s\r\n", g_espUart.Index,(char*)(g_espUart.Data));
//            for(uint32_t i = 0; i < g_espUart.Index; i++) DEBUG("%02x ", g_espUart.Data[i]);
//            DEBUG("\n");

            uint16_t offset = 0;

            uint16_t idxEnd = espUart_trimFrame((char*)&(g_espUart.Data[0]) + offset, bufTrim);
//            DEBUG("TRIM: %d %d\n",offset,idxEnd);
            while(idxEnd)
            {
                //forward cho MCU, tuy nhien van xu li cac lenh neu match
                uartMcu_SendMessage(bufTrim);
                espUart_ProcessFrame((uint8_t*)bufTrim, (uint16_t)strlen(bufTrim));
                offset += (idxEnd + 1);
                if(offset == g_espUart.Index)
                {
//                    DEBUG("TRIM: stop\n");
                    break;
                }
                idxEnd = espUart_trimFrame((char*)&(g_espUart.Data[0]) + offset, bufTrim);
//                DEBUG("TRIM: %d %d\n",offset,idxEnd);
            }


            g_espUart.Index = 0;
        }
    }
}

/***********************************************/
