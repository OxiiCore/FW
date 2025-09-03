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
#define HARD_VER_NUM            4
#define VERSION_SOFTWARE        9
#define MODEL_NUM               MODEL_RA_VOICE_4_NUT_VER_4
#define MAX_LEN_CMD_NAME        (15)
#define MAX_NUM_CMD             (10)
#define MAX_NUM_STR             (2)
#define MSG_FIELDS_MAX          5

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
static char bufTrim[MAX_NUM_DATA];

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void uart_handleVersion(char* data_in, char* data_out);
// void uart_handle_handleTestReset(char* data_in, char* data_out);

/*******************************************************************************
 * Command
 ******************************************************************************/
command_packet_t cmd_user[MAX_NUM_CMD] =
{
    {1, "MCU_INFO", uart_handleVersion},
    // {2, "RQS_RESET", uart_handle_handleTestReset},  // Reset Esp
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
    sprintf(buf,"[MCU_INFO,HW-%d,FW-%d,MD-%d]", HARD_VER_NUM, VERSION_SOFTWARE, MODEL_NUM);
    espUart_sendMeassage(buf);
}

// void uart_handle_handleTestReset(char* data_in, char* data_out)
// {
//     R_IOPORT_PinWrite(&g_ioport_ctrl, PIN_RST_ESP, BSP_IO_LEVEL_LOW);
//     R_BSP_SoftwareDelay(10, BSP_DELAY_UNITS_MILLISECONDS);
//     R_IOPORT_PinWrite(&g_ioport_ctrl, PIN_RST_ESP, BSP_IO_LEVEL_HIGH);
// }

void espUart_ProcessFrame(uint8_t* data_in, uint16_t length)
{
    uint16_t i = 0;
    uint8_t data_reply[200] = {0};
    uint8_t* ptr_arr[MAX_NUM_STR] = {NULL, NULL};
    uint8_t num_ptr = 0;
    uint8_t num_cmd = 0;
    uint8_t* buf_data_in = NULL;
    buf_data_in = data_in;

    if ((buf_data_in[0] == '[') && (buf_data_in[length-1] == ']'))
    {
        ptr_arr[num_ptr] = buf_data_in + 1;
        while (i < length)
        {
            if (buf_data_in[i] == ',')
            {
                num_ptr++;
                if (num_ptr == MAX_NUM_STR) break;
                buf_data_in[i] = '\0';
                ptr_arr[num_ptr] = buf_data_in+i+1;
            }
            i++;
        }
            
        buf_data_in[length-1] = '\0';
        for (num_cmd = 0; num_cmd < MAX_NUM_CMD; num_cmd++)
        {
            if (strcmp((const char*)ptr_arr[0], cmd_user[num_cmd].cmd_name) == 0)
            {
                cmd_user[num_cmd].ptr_fun((char*)ptr_arr[1], (char*)data_reply);
                // uartHandle_reply(cmd_user[num_cmd].cmd_id, (uint8_t*)cmd_user[num_cmd].cmd_name,(uint8_t*)data_reply);
                break;
            }
        }
    }
    else
    {
        // uartHandle_transmitData((uint8_t*)"command not support",19);
    }

}

void espUart_sendResetToEsp()
{
    espUart_sendMeassage("[MCU_RESET,0]");
}

uint16_t espUart_trimFrame(char* bufOrigin, char* bufTem)
{
    uint16_t idxStart = 0, idxEnd = 0;
    bool hasStart = false;

    for (uint16_t i = 0; i < strlen(bufOrigin); i++)
    {
        if (bufOrigin[i] == '[')
        {
            idxStart = i;
            hasStart = true;
        }
        if (hasStart && bufOrigin[i] == ']')
        {
            idxEnd = i;
            break;
        }
    }
    if (idxEnd != 0)
    {
        memcpy(bufTem, bufOrigin, (idxEnd - idxStart + 1));
        bufTem[idxEnd - idxStart + 1] = '\0';
        // DEBUG("TRIM UART ESP: %s\n", bufTem);
    }
    return idxEnd;
}

void espUart_Task(void)
{
    if (g_espUart.State > 0)
    {
        if (--g_espUart.State == 0)
        {
            g_espUart.Data[g_espUart.Index] = '\0';
            // UART_MCUUartSendFrame((uint8_t*)g_mcuUartBuf.Data, g_mcuUartBuf.Index);
            DEBUG("RX-ESP: length [%d]: %s\r\n", g_espUart.Index, (char*)(g_espUart.Data));
            // for(uint32_t i = 0; i < g_espUart.Index; i++) DEBUG("%02x ", g_espUart.Data[i]);
            // DEBUG("\n");

            uint16_t offset = 0;
            uint16_t idxEnd = espUart_trimFrame((char*)&(g_espUart.Data[0]) + offset, bufTrim);
            // DEBUG("TRIM: %d %d\n", offset, idxEnd);
            while (idxEnd)
            {
                // uartMcu_SendMessage(bufTrim);    // không cần fw cho mcu touch
                espUart_ProcessFrame((uint8_t*)bufTrim, (uint16_t)strlen(bufTrim));
                offset += (idxEnd + 1);
                if (offset == g_espUart.Index)
                {
                    // DEBUG("TRIM: stop\n");
                    break;
                }
                idxEnd = espUart_trimFrame((char*)&(g_espUart.Data[0]) + offset, bufTrim);
                // DEBUG("TRIM: %d %d\n", offset, idxEnd);
            }

            g_espUart.Index = 0;
        }
    }
}

/***********************************************/
