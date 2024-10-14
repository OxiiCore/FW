/**
 ******************************************************************************
 * @file    HTG_Utility.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "HTG_Utility.h"
#include <esp_err.h>
#include <nvs.h>
#include <esp_wifi.h>
#include <math.h>       
#include <string.h>
#include "stdlib.h"
#include "mbedtls/md5.h"
#include "mbedtls/md.h"
#include "esp_system.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern char g_product_Id[PRODUCT_ID_LEN];
extern char g_macDevice[6];

/*******************************************************************************
 * Variables
 ******************************************************************************/
char oxii_md5_sn[34] = "";
char oxii_identify_otp[100] = "";
mbedtls_md5_context oxii_md5_ctx;

/*******************************************************************************
 * Common Functions
 ******************************************************************************/
uint32_t random_uint32_t(uint32_t min, uint32_t max) 
{
    if (min > max) 
	{
        uint32_t temp = min;
        min = max;
        max = temp;
    }

    uint32_t random_num = esp_random();
    uint32_t result = (random_num % (max - min + 1)) + min;
    
    return result;
}

void Oxii_Delay_Ms_Random(uint32_t min, uint32_t max)
{
	uint32_t time_delay = random_uint32_t(min, max);
	vTaskDelay(time_delay/portTICK_PERIOD_MS);
}

const char* Error_To_String(esp_err_t errCode) 
{
	switch (errCode) 
	{
		case ESP_OK:
			return "OK";
		case ESP_FAIL:
			return "Fail";
		case ESP_ERR_NO_MEM:
			return "No memory";
		case ESP_ERR_INVALID_ARG:
			return "Invalid argument";
		case ESP_ERR_INVALID_SIZE:
			return "Invalid state";
		case ESP_ERR_INVALID_STATE:
			return "Invalid state";
		case ESP_ERR_NOT_FOUND:
			return "Not found";
		case ESP_ERR_NOT_SUPPORTED:
			return "Not supported";
		case ESP_ERR_TIMEOUT:
			return "Timeout";
		case ESP_ERR_NVS_NOT_INITIALIZED:
			return "ESP_ERR_NVS_NOT_INITIALIZED";
		case ESP_ERR_NVS_NOT_FOUND:
			return "ESP_ERR_NVS_NOT_FOUND";
		case ESP_ERR_NVS_TYPE_MISMATCH:
			return "ESP_ERR_NVS_TYPE_MISMATCH";
		case ESP_ERR_NVS_READ_ONLY:
			return "ESP_ERR_NVS_READ_ONLY";
		case ESP_ERR_NVS_NOT_ENOUGH_SPACE:
			return "ESP_ERR_NVS_NOT_ENOUGH_SPACE";
		case ESP_ERR_NVS_INVALID_NAME:
			return "ESP_ERR_NVS_INVALID_NAME";
		case ESP_ERR_NVS_INVALID_HANDLE:
			return "ESP_ERR_NVS_INVALID_HANDLE";
		case ESP_ERR_NVS_REMOVE_FAILED:
			return "ESP_ERR_NVS_REMOVE_FAILED";
		case ESP_ERR_NVS_KEY_TOO_LONG:
			return "ESP_ERR_NVS_KEY_TOO_LONG";
		case ESP_ERR_NVS_PAGE_FULL:
			return "ESP_ERR_NVS_PAGE_FULL";
		case ESP_ERR_NVS_INVALID_STATE:
			return "ESP_ERR_NVS_INVALID_STATE";
		case ESP_ERR_NVS_INVALID_LENGTH:
			return "ESP_ERR_NVS_INVALID_LENGTH";
		case ESP_ERR_WIFI_NOT_INIT:
			return "ESP_ERR_WIFI_NOT_INIT";
		case ESP_ERR_WIFI_NOT_STARTED:
			return "ESP_ERR_WIFI_NOT_STARTED";
		case ESP_ERR_WIFI_NOT_STOPPED:
			return "ESP_ERR_WIFI_NOT_STOPPED";
		case ESP_ERR_WIFI_IF:
			return "ESP_ERR_WIFI_IF";
		case ESP_ERR_WIFI_MODE:
			return "ESP_ERR_WIFI_MODE";
		case ESP_ERR_WIFI_STATE:
			return "ESP_ERR_WIFI_STATE";
		case ESP_ERR_WIFI_CONN:
			return "ESP_ERR_WIFI_CONN";
		case ESP_ERR_WIFI_NVS:
			return "ESP_ERR_WIFI_NVS";
		case ESP_ERR_WIFI_MAC:
			return "ESP_ERR_WIFI_MAC";
		case ESP_ERR_WIFI_SSID:
			return "ESP_ERR_WIFI_SSID";
		case ESP_ERR_WIFI_PASSWORD:
			return "ESP_ERR_WIFI_PASSWORD";
		case ESP_ERR_WIFI_TIMEOUT:
			return "ESP_ERR_WIFI_TIMEOUT";
		case ESP_ERR_WIFI_WAKE_FAIL:
			return "ESP_ERR_WIFI_WAKE_FAIL";
	}
	return "Unknown ESP_ERR error";
}

const char* Reason_Reset_String(RESET_REASON reason_reset) 
{
	switch (reason_reset) 
	{
		case NO_MEAN:
			return "NO_MEAN";
		case POWERON_RESET:
			return "POWERON_RESET";
		case SW_RESET:
			return "SW_RESET";
		case OWDT_RESET:
			return "OWDT_RESET";
		case DEEPSLEEP_RESET:
			return "DEEPSLEEP_RESET";
		case SDIO_RESET:
			return "SDIO_RESET";
		case TG0WDT_SYS_RESET:
			return "TG0WDT_SYS_RESET";
		case TG1WDT_SYS_RESET:
			return "TG1WDT_SYS_RESET";
		case RTCWDT_SYS_RESET:
			return "RTCWDT_SYS_RESET";
		case INTRUSION_RESET:
			return "INTRUSION_RESET";
		case TGWDT_CPU_RESET:
			return "TGWDT_CPU_RESET";
		case SW_CPU_RESET:
			return "SW_CPU_RESET";
		case RTCWDT_CPU_RESET:
			return "RTCWDT_CPU_RESET";
		case EXT_CPU_RESET:
			return "EXT_CPU_RESET";
		case RTCWDT_BROWN_OUT_RESET:
			return "RTCWDT_BROWN_OUT_RESET";
		case RTCWDT_RTC_RESET:
			return "RTCWDT_RTC_RESET";
	}
	return "UNKNOWN_REASON";
}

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

uint32_t Oxii_check_crc16_mac_device()
{
	char mac_device_string[20] = "";
	sprintf(mac_device_string, "%02x%02x%02x%02x%02x%02x", g_macDevice[0], g_macDevice[1], g_macDevice[2], g_macDevice[3], g_macDevice[4], g_macDevice[5]);
	uint32_t result = Oxii_check_crc16((uint8_t*)mac_device_string, strlen(mac_device_string));
	return result;
}

uint32_t Oxii_check_crc32_mac_device()
{
	char mac_device_string[20] = "";
	sprintf(mac_device_string, "%02x%02x%02x%02x%02x%02x", g_macDevice[0], g_macDevice[1], g_macDevice[2], g_macDevice[3], g_macDevice[4], g_macDevice[5]);
	uint32_t result = Oxii_check_crc32((uint8_t*)mac_device_string, strlen(mac_device_string));
	return result;
}

/*******************************************************************************
 * Flash Functions
 ******************************************************************************/
uint8_t DecodeCheckSum(uint8_t high, uint8_t low)
{
	if (high > 0x40) high = high - 0x37;
	else high = high - 0x30;

	if (low > 0x40) low = low - 0x37;
	else low = low - 0x30;

	return ((high << 4) + low);
}

/*******************************************************************************
 * Ble Mesh Functions
 ******************************************************************************/
uint8_t oxii_read_uint8_t(const uint8_t *buffer, uint8_t pos)
{
    return 	(((uint8_t)*(buffer+pos)));
}

uint16_t oxii_read_uint16_t(const uint8_t *buffer, uint8_t pos)
{
    return 	(((uint16_t)*(buffer+pos+1)) << 8) 	| 		\
			(((uint16_t)*(buffer+pos)));
}

uint32_t oxii_read_uint32_t(const uint8_t *buffer, uint8_t pos)
{
    return 	(((uint32_t)*(buffer+pos+3)) << 24) | 		\
			(((uint32_t)*(buffer+pos+2)) << 16) |		\
			(((uint32_t)*(buffer+pos+1)) << 8) 	|		\
			(((uint32_t)*(buffer+pos)));
}

uint64_t oxii_read_uint64_t(const uint8_t *buffer, uint8_t pos)
{
    return 	(((uint64_t)*(buffer+pos+7)) << 56) | 		\
			(((uint64_t)*(buffer+pos+6)) << 48) |		\
			(((uint64_t)*(buffer+pos+5)) << 40) |		\
			(((uint64_t)*(buffer+pos+4)) << 32) | 		\
			(((uint64_t)*(buffer+pos+3)) << 24) |		\
			(((uint64_t)*(buffer+pos+2)) << 16) |		\
			(((uint64_t)*(buffer+pos+1)) << 8) 	|		\
			(((uint64_t)*(buffer+pos)));
}

void uint8_to_hex_string(uint8_t data_in, char *data_out)
{
	sprintf(data_out, "0x%X", data_in);
}

void uint16_to_hex_string(uint16_t data_in, char *data_out)
{
	sprintf(data_out, "0x%X", data_in);
}

void uint32_to_hex_string(uint32_t data_in, char *data_out)
{
	sprintf(data_out, "0x%X", data_in);
}

void uint64_to_hex_string(uint64_t data_in, char *data_out)
{
	sprintf(data_out, "0x%llX", data_in);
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
        printf("data_in %p, data_len %d, step %d\n", data_in+(data_len*i), data_len, i);
		mbedtls_md5_update(&oxii_md5_ctx, data_in+(data_len*i), data_len);
		vTaskDelay(100/portTICK_PERIOD_MS);
	}
}

void calculate_md5_checksum_single(uint8_t *data_in, uint32_t data_len)
{
    printf("data_in %p, data_len %d\n", data_in, data_len);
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

void md5_checksum_serial_number() 
{
	md5_checksum_begin();
    calculate_md5_checksum_single((uint8_t*)g_product_Id, strlen(g_product_Id));
    md5_checksum_finish(oxii_md5_sn);
}

/***********************************************/