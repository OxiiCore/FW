/**
 ******************************************************************************
 * @file    HTG_Utility.h
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/

#ifndef __HTG_UTILITY_H
#define __HTG_UTILITY_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
const char* Utils_errorToString(esp_err_t errCode);
uint8_t DecodeCheckSum(uint8_t high, uint8_t low);

uint8_t oxii_read_uint8_t(const uint8_t *buffer, uint8_t pos);
uint16_t oxii_read_uint16_t(const uint8_t *buffer, uint8_t pos);
uint32_t oxii_read_uint32_t(const uint8_t *buffer, uint8_t pos);
uint64_t oxii_read_uint64_t(const uint8_t *buffer, uint8_t pos);

void uint8_to_hex_string(uint8_t data_in, char *data_out);
void uint16_to_hex_string(uint16_t data_in, char *data_out);
void uint32_to_hex_string(uint32_t data_in, char *data_out);
void uint64_to_hex_string(uint64_t data_in, char *data_out);

void pubTopicFromProductId(char* product_Id, char* eventType, char* localId, char* propertyCode, char* topicName);
void subTopicFromProductId(char* product_Id, char* topicName);
bool Buffer_add(uint8_t *buff, uint16_t *buffLen, uint8_t *newData, uint16_t newDataLen);
void ESP_resetChip();

#endif /*__HTG_UTILITY_H*/