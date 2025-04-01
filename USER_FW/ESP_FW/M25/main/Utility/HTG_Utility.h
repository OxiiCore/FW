/**
 ******************************************************************************
 * @file    HTG_Utility.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __HTG_UTILITY_H
#define __HTG_UTILITY_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define OXII_GET_BIT(val, bit)           ((val>>bit) & 0x01)
#define OXII_SET_BIT(val, bit)           (val |= (0x01<<bit))
#define OXII_CLEAR_BIT(val, bit)         (val &= ~(0x01<<bit))
#define OXII_TOGGLE_BIT(val, bit)        (val ^= (0x01<<bit))

/* Exported functions ------------------------------------------------------- */
void Oxii_Print_Data(uint8_t *data, uint32_t len);
void Oxii_Print_Binary(uint8_t data);
uint16_t Oxii_check_crc16(uint8_t *data, size_t length);
uint32_t Oxii_check_crc32(uint8_t *data, size_t length);
void Oxii_hmac_sha1(uint8_t *key, size_t key_len, uint8_t *message, size_t message_len, uint8_t *output);
uint32_t Oxii_generate_totp(uint8_t *key, size_t key_len, uint64_t timestamp);

void pubTopicFromProductId(char* product_Id, char* eventType, char* localId, char* propertyCode, char* topicName);
void subTopicFromProductId(char* product_Id, char* topicName);
bool buffer_add(uint8_t *buff, uint16_t *buffLen, uint8_t *newData, uint16_t newDataLen);

void md5_checksum_begin();
void calculate_md5_checksum_multi(uint8_t *data_in, uint32_t data_len, uint8_t step);
void calculate_md5_checksum_single(uint8_t *data_in, uint32_t data_len);
void md5_checksum_finish(char *result);

uint8_t calculateChecksumSendUart(uint8_t *buf, uint32_t len);
bool checkValidFrameGetUart(uint8_t* buf, uint8_t len);

#endif /*__HTG_UTILITY_H*/