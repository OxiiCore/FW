/**
 ******************************************************************************
 * @file    IroControl.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "IroControl.h"
#include "UART_Handler.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*******************************************************************************
 * Variables
 ******************************************************************************/

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

/*******************************************************************************
 * Code
 ******************************************************************************/
// void Iro_SendOnlineCmd(char *data)
// {
//     char buf_data[60] = "";
//     sprintf((char *)buf_data, "[ONLINE_CMD,%s]", data);
//     printf(buf_data);
//     printf("\n ----------------------\n");
//     UART_sendToQueueToSend((char *)buf_data); //gui sang cho IRO
// }

// void Iro_sendGetWaterCmd(IroWaterType_t type, uint16_t volume, int8_t temp)
// {
//     char buf_data[60] = "";
//     sprintf((char *)buf_data, "%d,%d,%d,%d",ONLINE_CMD_GET_WATER,type,volume,temp);
//     Iro_SendOnlineCmd(buf_data);
// }

// void Iro_sendStartWaterCmd(IroWaterType_t type)
// {
//     char buf_data[60] = "";
//     sprintf((char *)buf_data, "%d,%d",ONLINE_CMD_START_WATER,type);
//     Iro_SendOnlineCmd(buf_data);
// }

// void Iro_sendCancelCmd()
// {
//     char buf_data[60] = "";
//     sprintf((char *)buf_data, "%d",ONLINE_CMD_CANCEL);
//     Iro_SendOnlineCmd(buf_data);
// }

// void Iro_sendGetStatusCmd()
// {
//     char buf_data[60] = "";
//     sprintf((char *)buf_data, "%d",ONLINE_CMD_GET_STATUS);
//     Iro_SendOnlineCmd(buf_data);
// }

/***********************************************/