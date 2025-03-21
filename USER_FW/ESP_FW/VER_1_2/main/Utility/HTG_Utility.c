/**
 ******************************************************************************
 * @file    HTG_Utility.c
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "HTG_Utility.h"
#include "timeCheck.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool begin_active_device;

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
const char* Utils_errorToString(esp_err_t errCode) 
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

uint8_t DecodeCheckSum(uint8_t high, uint8_t low)
{
	if (high > 0x40) high = high - 0x37;
	else high = high - 0x30;

	if (low > 0x40) low = low - 0x37;
	else low = low - 0x30;

	return ((high << 4) + low);
}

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

void pubTopicFromProductId(char* product_Id, char* eventType, char* localId, char* propertyCode, char* topicName)
{
	sprintf(topicName,"d/%s/p/%s/%s/%s/smarthiz", product_Id, eventType, localId, propertyCode);
}

void subTopicFromProductId(char* product_Id, char* topicName)
{
	sprintf(topicName,"d/%s/s/smarthiz/#",product_Id);
}

bool Buffer_add(uint8_t *buff, uint16_t *buffLen, uint8_t *newData, uint16_t newDataLen)
{
	memcpy(buff + *buffLen, newData, newDataLen);
	*buffLen += newDataLen;

	return true;
}

void ESP_resetChip()
{
    if (!begin_active_device) Flash_saveWaitTimeActive();
    printf("Reset Chip After 10ms...\n");
    vTaskDelay(10/ portTICK_RATE_MS);
    esp_restart();
}

/***********************************************/