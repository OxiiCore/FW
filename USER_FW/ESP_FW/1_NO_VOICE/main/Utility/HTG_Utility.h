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
#include "esp32/rom/rtc.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define OXII_GET_BIT(val, bit)           ((val>>bit) & 0x01)
#define OXII_SET_BIT(val, bit)           (val |= (0x01<<bit))
#define OXII_CLEAR_BIT(val, bit)         (val &= ~(0x01<<bit))
#define OXII_TOGGLE_BIT(val, bit)        (val ^= (0x01<<bit))

/* Exported functions ------------------------------------------------------- */
uint32_t random_uint32_t(uint32_t min, uint32_t max);
void Oxii_Delay_Ms_Random(uint32_t min, uint32_t max);
const char* Error_To_String(esp_err_t errCode);
const char* Reason_Reset_String(RESET_REASON reason_reset);
void Oxii_Print_Data(uint8_t *data, uint32_t len);
void Oxii_Print_Binary(uint8_t data);

uint16_t Oxii_check_crc16(uint8_t *data, uint16_t length);
uint32_t Oxii_check_crc32(uint8_t *data, uint16_t length);
void Oxii_hmac_sha1(uint8_t *key, uint16_t key_len, uint8_t *message, uint16_t message_len, uint8_t *output);
uint32_t Oxii_generate_totp(uint8_t *key, uint16_t key_len, uint64_t timestamp);
uint16_t Oxii_check_crc16_sn_device();
uint32_t Oxii_check_crc32_sn_device();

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
bool buffer_add(uint8_t *buff, uint16_t *buffLen, uint8_t *newData, uint16_t newDataLen);

void md5_checksum_begin();
void calculate_md5_checksum_multi(uint8_t *data_in, uint32_t data_len, uint8_t step);
void calculate_md5_checksum_single(uint8_t *data_in, uint32_t data_len);
void md5_checksum_finish(char *result);
void md5_checksum_serial_number();

}

#endif /*__HTG_UTILITY_H*/