/**
 ******************************************************************************
 * @file    HTG_Utility.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "HTG_Utility.h"

/*******************************************************************************
 * Variables
 ******************************************************************************/
mbedtls_md5_context oxii_md5_ctx;

/*******************************************************************************
 * Common Functions
 ******************************************************************************/
void Oxii_Print_Data(uint8_t *data, uint32_t len) 
{
	printf("\n/**********************************************/\n");
	for (uint32_t i = 0; i < len; i++) 
    {
        printf("%02x ", data[i]);
    }
	printf("\n/**********************************************/\n");
}

void Oxii_Print_Binary(uint8_t data) 
{
	uint8_t bit[8];
	for (uint8_t i = 0; i < 8; i++) 
    {
		bit[i] = (data>>i) & 0x01;
    }
	printf(" => Hex: 0x%02x, Dec: %d, Bin: 0b%d%d%d%d%d%d%d%d\n", data, data, bit[7], bit[6], bit[5], bit[4], bit[3], bit[2], bit[1], bit[0]);
}

uint16_t Oxii_check_crc16(uint8_t *data, size_t length) 
{
    uint16_t crc = 0xFFFF;
    uint16_t polynomial = 0x04C1;

    for (size_t i = 0; i < length; i++) 
	{
        crc ^= ((uint16_t)data[i] << 8);
        for (uint8_t bit = 0; bit < 8; bit++) 
		{
            if (crc & 0x8000) {
                crc = (crc << 1) ^ polynomial;
            } 
			else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

uint32_t Oxii_check_crc32(uint8_t *data, size_t length)
{
    uint32_t crc = 0xFFFFFFFF;
    uint32_t polynomial = 0x04C11DB7;

    for (size_t i = 0; i < length; i++) 
    {
        crc ^= ((uint32_t)data[i] << 24);
        for (uint8_t bit = 0; bit < 8; bit++) 
        {
            if (crc & 0x80000000) {
                crc = (crc << 1) ^ polynomial;
            } 
            else {
                crc <<= 1;
            }
        }
    }
    return crc ^ 0xFFFFFFFF;
}

void Oxii_hmac_sha1(uint8_t *key, size_t key_len, uint8_t *message, size_t message_len, uint8_t *output) 
{
    mbedtls_md_context_t ctx;
    const mbedtls_md_info_t *info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA1);
    mbedtls_md_init(&ctx);
    mbedtls_md_setup(&ctx, info, 1);
    mbedtls_md_hmac_starts(&ctx, key, key_len);
    mbedtls_md_hmac_update(&ctx, message, message_len);
    mbedtls_md_hmac_finish(&ctx, output);
    mbedtls_md_free(&ctx);
}

uint32_t Oxii_generate_totp(uint8_t *key, size_t key_len, uint64_t timestamp)
{
    uint64_t time_counter = timestamp/300;
    uint8_t message[8];

    for (int i = 7; i >= 0; i--) 
    {
        message[i] = time_counter & 0xFF;
        time_counter >>= 8;
    }

    uint8_t hmac_result[20];
    Oxii_hmac_sha1(key, key_len, message, sizeof(message), hmac_result);

    int offset = hmac_result[19] & 0x0F;
    uint32_t otp = (hmac_result[offset] & 0x7F) << 24 | (hmac_result[offset + 1] & 0xFF) << 16 | (hmac_result[offset + 2] & 0xFF) << 8 | (hmac_result[offset + 3] & 0xFF);

    otp = otp % 1000000;
    
    return otp;
}

/*******************************************************************************
 * MQTT Functions
 ******************************************************************************/
void pubTopicFromProductId(char* product_Id, char* eventType, char* localId, char* propertyCode, char* topicName)
{
	sprintf(topicName,"d/%s/p/%s/%s/%s/smarthiz", product_Id, eventType, localId, propertyCode);
}

void subTopicFromProductId(char* product_Id, char* topicName)
{
	sprintf(topicName,"d/%s/s/smarthiz/#",product_Id);
}

bool buffer_add(uint8_t *buff, uint16_t *buffLen, uint8_t *newData, uint16_t newDataLen)
{
	memcpy(buff + *buffLen, newData, newDataLen);
	*buffLen += newDataLen;

	return true;
}

/*******************************************************************************
 * OTA Functions
 ******************************************************************************/
void md5_checksum_begin()
{
    mbedtls_md5_init(&oxii_md5_ctx);
    mbedtls_md5_starts(&oxii_md5_ctx);
}

void calculate_md5_checksum_multi(uint8_t *data_in, uint32_t data_len, uint8_t step)
{
	for (uint8_t i = 0; i < step; i++)
	{
        printf("data_in %p, data_len %lu, step %d\n", data_in+(data_len*i), data_len, i);
		mbedtls_md5_update(&oxii_md5_ctx, data_in+(data_len*i), data_len);
		vTaskDelay(100/portTICK_PERIOD_MS);
	}
}

void calculate_md5_checksum_single(uint8_t *data_in, uint32_t data_len)
{
    printf("data_in %p, data_len %lu\n", data_in, data_len);
    mbedtls_md5_update(&oxii_md5_ctx, data_in, data_len);
	vTaskDelay(100/portTICK_PERIOD_MS);
}

void md5_checksum_finish(char *result) 
{
	uint8_t data_out[16];
    mbedtls_md5_finish(&oxii_md5_ctx, data_out);
    mbedtls_md5_free(&oxii_md5_ctx);

    char buf[10];
	for (uint8_t i = 0; i < 16; i++) 
    {
        sprintf(buf, "%02x", data_out[i]);
        strncat(result, buf, 2);
    }
    printf(" (-_-) --> Oxii_Md5_Check_Sum: \"%s\" --> (^_^) \n", result);
}

/*******************************************************************************
 * RX & RA Functions
 ******************************************************************************/
uint8_t decodeCheckSum(uint8_t high, uint8_t low)
{
	if (high > 0x40) high = high - 0x37;
	else high = high - 0x30;

	if (low > 0x40) low = low - 0x37;
	else low = low - 0x30;

	return ((high << 4) + low);
}

uint8_t calculateChecksumSendUart(uint8_t *buf, uint32_t len) 
{
	uint8_t chk = 0;
	uint32_t i = 0;
	for (i = 0; i < len; i++) 
    {
		chk ^= buf[i];
	}
	return chk;
}

bool checkValidFrameGetUart(uint8_t* buf, uint8_t len)
{
	uint8_t cks = calculateChecksumSendUart(buf, len - 2);
	uint8_t cks_rsp = decodeCheckSum(buf[len-2], buf[len-1]);
	if (cks != cks_rsp) return false;
	else return true;
}

/***********************************************/