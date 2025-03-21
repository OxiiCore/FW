/**
 ******************************************************************************
 * @file    HTG_Utility.h
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/

#ifndef __HTG_UTILITY_H
#define __HTG_UTILITY_H

/* Includes ------------------------------------------------------------------*/
#include <stdio.h>
#include <stdlib.h>
#include "esp_system.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
const char* Utils_errorToString(esp_err_t errCode);
uint8_t DecodeCheckSum(uint8_t high, uint8_t low);
/* -> for mqtt */
void pubTopicFromProductId(char* product_Id, char *eventType, char *localId, char *propertyCode, char* topicName);
void subTopicFromProductId(char* product_Id,char* topicName);
bool Buffer_add(uint8_t *buff,uint16_t *buffLen,uint8_t *newData,uint16_t newDataLen);

#endif /*__HTG_UTILITY_H*/