#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_LEN_COMMON 					12
#define MIN_LEN_COMMON 					9
#define MAX_LEN_ESP 					10
#define MIN_LEN_ESP 					8
#define MAX_LEN_RA 						7
#define MIN_LEN_RA 						4 
#define MAX_LEN_MSP 					11
#define MIN_LEN_MSP 					5

// Struct để lưu thông tin version cũ
typedef struct
{
	uint16_t old_version_esp;
	uint16_t old_version_ra;
	uint16_t old_version_msp;
	uint16_t old_version_common;
	int8_t caseUpdateFw;
} versionFwOld;

// Struct để lưu trạng thái OTA
typedef struct 
{
	bool state;
	char dataSend[100];
} confirmEndOta;

typedef enum
{
    PHASE_OTA_NONE = 0,
    PHASE_OTA_MCU_MAIN = 1,
    PHASE_OTA_MCU_TOUCH = 2,
    PHASE_OTA_MCU_VOICE = 3,
} phase_ota_mcu;

#define MAX_TIME_OTA_FOR_ESP 			(5*60000)
#define MAX_BLOCK_WRITE_OTA_ESP 		(1024)

/**
 * @brief Khởi tạo OTA manager
 */
void oxii_ota_init(void);

/**
 * @brief Tạo task OTA
 */
void oxii_ota_create_ota_task(void);

/**
 * @brief Parse JSON OTA command từ MQTT (format mới với nhiều URL)
 * @param json_str Chuỗi JSON đầu vào
 * @param esp_url Buffer để lưu ESP URL
 * @param mcu_url Buffer để lưu MCU URL  
 * @param mcu2_url Buffer để lưu MCU2 URL
 * @param esp_md5 Buffer để lưu ESP MD5
 * @param mcu_md5 Buffer để lưu MCU MD5
 * @param mcu2_md5 Buffer để lưu MCU2 MD5
 * @return true nếu parse thành công, false nếu thất bại
 */
bool oxii_ota_parse_command(const char *json_str, char *esp_url, char *mcu_url, char *mcu2_url,
                                char *esp_md5, char *mcu_md5, char *mcu2_md5);

/**
 * @brief Kiểm tra điều kiện OTA
 * @return true nếu điều kiện OTA được thỏa mãn, false nếu không
 */
bool oxii_ota_check_condition(char* linkFileEsp, char* linkFileRa, char* linkFileMsp, char* valueMd5Esp, char* valueMd5Ra, char* valueMd5Msp);

/**
 * @brief Kiểm tra link file OTA
 * @param link Chuỗi link file OTA
 * @param mcu_name Tên MCU
 * @return true nếu link file OTA hợp lệ, false nếu không
 */
bool oxii_ota_check_link_file(char* link, char* mcu_name);

/**
 * @brief Thực hiện OTA update qua HTTP
 * @param phase Pha OTA
 */
void oxii_ota_http_do_ota(uint8_t phase);

/**
 * @brief Thực hiện OTA update qua HTTP
 * @param phase Pha OTA
 */
void oxii_ota_program_esp(void);


#ifdef __cplusplus
}
#endif
