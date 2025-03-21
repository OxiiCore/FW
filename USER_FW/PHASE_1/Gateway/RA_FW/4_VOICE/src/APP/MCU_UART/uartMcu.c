/**
 ******************************************************************************
 * @file    uartMcu.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "uartMcu.h"
#include "hal_data.h"
#include "espUart.h"
#include "softDebug.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern volatile bool g_bUartSendFirmHard;

/*******************************************************************************
 * Variables
 ******************************************************************************/
static char mcuUARTBufSend[256];
static char bufTrimMcu[MAX_NUM_DATA];
volatile buffer_t g_mcuUartBuf;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void myUart_waitWriteReady(void);

/*******************************************************************************
 * Code
 ******************************************************************************/
void uartMcu_Init(void)
{
    R_SCI_UART_Open(&g_uartMcu_ctrl, &g_uartMcu_cfg);
    g_mcuUartBuf.Index = 0;
    g_mcuUartBuf.bUartDataWriting = false;
    R_SCI_UART_Read(&g_uartMcu_ctrl, (uint8_t*)&g_mcuUartBuf.Byte, 1);
    R_SCI_UART_Write(&g_uartMcu_ctrl, (uint8_t const*)"MCU_UART\r\n", 10);
}

void uartMcu_SendMessage(char* str)
{
    uartMcu_SendFrame((uint8_t*)str, (uint16_t)strlen(str));
}

void uartMcu_SendFrame(uint8_t *frame, uint16_t len)
{
    myUart_waitWriteReady(); //do dung ngat truyen nen tranh lan sau ghi de lan truoc
    g_mcuUartBuf.bUartDataWriting = true;
    memcpy(mcuUARTBufSend, frame, len);
    R_SCI_UART_Write(&g_uartMcu_ctrl, (uint8_t const*)mcuUARTBufSend, len);
}

#ifndef uartMcu_callback
void uartMcu_callback(uart_callback_args_t *p_args)
{
    switch (p_args->event)
    {
        case UART_EVENT_RX_COMPLETE:
            if(g_mcuUartBuf.Index < MAX_NUM_DATA)
            {
                g_mcuUartBuf.Data[g_mcuUartBuf.Index++] = g_mcuUartBuf.Byte;
            }
            g_mcuUartBuf.State = 3;
            R_SCI_UART_Read(&g_uartMcu_ctrl, (uint8_t*)&g_mcuUartBuf.Byte, 1);
            break;
        case UART_EVENT_TX_COMPLETE:
            g_mcuUartBuf.bUartDataWriting = false;
            break;
        case UART_EVENT_RX_CHAR:
            //rx_char_1 = (char)p_args->data;
            /*neu khong truyen buffer (api read()) thi mac dinh buffer null
             * co ngat thi rx_char receive la p_args->data
             * neu truyen thi
             *   p_ctrl->p_rx_dest     = p_dest;
                 p_ctrl->rx_dest_bytes = bytes;
             * se duoc xu li o event RX_COMPLETE khi nhan du bytes
             *
             * */
            break;
        default:
            break;
    }
}
#endif

static void myUart_waitWriteReady(void)
{
    int nCount = 10000;
    while (g_mcuUartBuf.bUartDataWriting && nCount-- > 0)
    {
        R_BSP_SoftwareDelay(10U, BSP_DELAY_UNITS_MICROSECONDS);
    }
}

uint16_t uartMcu_trimFrame(char* bufOrigin, char* bufTem)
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

void uartMcu_Task(void)
{
    if(g_mcuUartBuf.State > 0)
    {
        if(g_mcuUartBuf.State > 0)
        {
            if(--g_mcuUartBuf.State == 0)
            {
                g_mcuUartBuf.Data[g_mcuUartBuf.Index] = '\0';
    //            UART_MCUUartSendFrame((uint8_t*)g_mcuUartBuf.Data, g_mcuUartBuf.Index);
                DEBUG("RX-MCU: length [%d]: %s\r\n", g_mcuUartBuf.Index,(char*)(g_mcuUartBuf.Data));
    //            for(uint32_t i = 0; i < g_mcuUartBuf.Index; i++) DEBUG("%02x ", g_mcuUartBuf.Data[i]);
    //            DEBUG("\n");

                uint16_t offset = 0;

                uint16_t idxEnd = uartMcu_trimFrame((char*)&(g_mcuUartBuf.Data[0]) + offset, bufTrimMcu);
    //            DEBUG("TRIM: %d %d\n",offset,idxEnd);
                while(idxEnd)
                {
                    //chi forward cho esp
                    espUart_sendMeassage(bufTrimMcu);
                    offset += (idxEnd + 1);
                    if(offset == g_mcuUartBuf.Index)
                    {
    //                    DEBUG("TRIM: stop\n");
                        break;
                    }
                    idxEnd = uartMcu_trimFrame((char*)&(g_mcuUartBuf.Data[0]) + offset, bufTrimMcu);
    //                DEBUG("TRIM: %d %d\n",offset,idxEnd);
                }


                g_mcuUartBuf.Index = 0;
            }
        }
    }
}

void uartMcu_sendCallSwitch(uint8_t state)
{
    char buf[100];
    sprintf(buf,"[CP,"PRO_CALL_SWITCH",%d]",state);
    uartMcu_SendMessage(buf);
}

/***********************************************/