/**
 ******************************************************************************
 * @file    OTA_http.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __OTA_HTTP_H
#define __OTA_HTTP_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    PHASE_OTA_NONE = 0,
    PHASE_OTA_MCU_MAIN = 1,
    PHASE_OTA_MCU_TOUCH = 2,
    PHASE_OTA_MCU_VOICE = 3,
} phase_ota_mcu;

/* Exported constants --------------------------------------------------------*/
#define MAX_TIME_OTA_FOR_ESP 			(5*60000)
#define MAX_BLOCK_WRITE_OTA_ESP 		(1024)

/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
bool Init_Ota();
void End_Ota();
void OTA_Program_Esp();

bool OTA_binDataReadFromPartition(size_t offset, void* dst, size_t size);
bool OTA_binDataWriteToPartition(size_t offset, void* dst, size_t size);
bool OTA_createGetPartitionFileDownload(uint8_t phase);
esp_err_t OTA_Esp_Execute(uint8_t *data, uint32_t len, uint32_t info);
bool OTA_Md5_Checksum_File(char *linkFile, uint8_t phase);
void OTA_Http_Do_Ota(uint8_t phase);

}

#endif /*__OTA_HTTP_H*/
