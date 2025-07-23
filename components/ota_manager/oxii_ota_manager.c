#include "oxii_ota_manager.h"
#include "esp_http_client.h"
#include "esp_tls.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_partition.h"
#include "cJSON.h"
#include "oxii_version.h"
#include "oxii_database.h"
#include "oxii_mqtt_manager.h"
#include "oxii_voice.h"
#include "esp_ota_ops.h"
#include "mbedtls/md5.h"

// Tag cho ESP_LOG
static const char *TAG = "OTA_MANAGER";

// Khởi tạo versionFwOld_t
versionFwOld versionFwOld_t = {0, 0, 0, 0,-1};
confirmEndOta confirmEndOta_t;

uint16_t ra_mcu_firm = 0;
uint16_t ra_mcu_hard = 0;
uint16_t ra_mcu_model = 0;

uint16_t msp_mcu_firm = 0;
uint16_t msp_mcu_hard = 0;
uint16_t msp_mcu_model = 0;

uint32_t s_otaMcuOffset = 0;

bool s_taskUpdateFirmware = false;
bool checkStateOtaEsp = false;
bool checkStateOtaRa = false;
bool checkStateOtaMsp = false;

bool g_mcuVoiceOtaRunning = false;
bool g_mcuTouchOtaRunning = false;

char *linkFileEsp = NULL, *linkFileRa = NULL, *linkFileMsp = NULL;
char *valueMd5Esp = NULL, *valueMd5Ra = NULL, *valueMd5Msp = NULL;

bool s_hasOtaTask = false;
bool s_init_ota_esp = false;
uint8_t otaPhase = PHASE_OTA_NONE;

esp_ota_handle_t update_handle = 0;
const esp_partition_t *update_partition = NULL;
const esp_partition_t *partition = NULL;

// MD5 CHECKSUM
mbedtls_md5_context oxii_md5_ctx;


static void oxii_ota_save_state_end_ota(void);
static void oxii_ota_save_old_version_firmware(void);
static versionFwOld oxii_ota_get_old_version_firmware(void);
static void oxii_ota_save_state_ota_esp(void);

static void oxii_ota_create_do_ota_task(void);
static void oxii_ota_manager_task(void *arg);
static void oxii_ota_task(void *arg);
static void oxii_ota_report_ota_failure(void);
static void oxii_ota_report_ota_success(void);
static void oxii_ota_update_version_firmware(uint16_t hardver, uint16_t commonVer, uint16_t firmver, uint16_t mcuFirmver, uint16_t mcu2Firmver);

static bool oxii_ota_init_ota(void);
static bool oxii_ota_bin_data_read_from_partition(size_t offset, void* dst, size_t size);
static bool oxii_ota_bin_data_write_to_partition(size_t offset, void* dst, size_t size);
static esp_err_t oxii_ota_esp_execute(uint8_t *data, uint32_t len, uint32_t info);
static void oxii_ota_end_ota(void);
static bool oxii_ota_check_md5_file(char *linkFile, uint8_t phase);
static bool oxii_ota_download_update_file(char *linkFile, uint8_t phase);
static esp_err_t oxii_ota_download_update_file_callback(esp_http_client_event_t *evt);
static bool oxii_ota_create_get_partition_file_download(uint8_t phase);

static void oxii_ota_mcu_voice_task(void);
static void oxii_ota_mcu_touch_task(void);

static void oxii_ota_mcu_voice_task_handle(void *arg);
static void oxii_ota_mcu_touch_task_handle(void *arg);

// MD5 CHECKSUM
static void oxii_ota_md5_checksum_begin(void);
static void oxii_ota_calculate_md5_checksum_single(uint8_t *data_in, uint32_t data_len);
static void oxii_ota_md5_checksum_finish(char *result);

/**
 * @brief Khởi tạo OTA manager
 */
void oxii_ota_init(void)
{
    versionFwOld versionFwOldTemp = oxii_ota_get_old_version_firmware();

    if (versionFwOldTemp.old_version_esp == 0) versionFwOld_t.old_version_esp = DEFAULT_MAIN_VERSION;
    else versionFwOld_t.old_version_esp = versionFwOldTemp.old_version_esp;
    if (versionFwOldTemp.old_version_ra == 0) versionFwOld_t.old_version_ra = DEFAULT_TOUCH_VERSION;
    else versionFwOld_t.old_version_ra = versionFwOldTemp.old_version_ra;
    if (versionFwOldTemp.old_version_msp == 0) versionFwOld_t.old_version_msp = DEFAULT_VOICE_VERSION;
    else versionFwOld_t.old_version_msp = versionFwOldTemp.old_version_msp;
    if (versionFwOldTemp.old_version_common == 0) versionFwOld_t.old_version_common = DEFAULT_COMMON_VERSION;
    else versionFwOld_t.old_version_common = versionFwOldTemp.old_version_common;
	
    oxii_ota_save_old_version_firmware();

    ESP_LOGI(TAG, "✅ Khởi tạo OTA manager thành công");
    ESP_LOGI(TAG, "✅ Version common: %d", versionFwOld_t.old_version_common);
    ESP_LOGI(TAG, "✅ Version esp: %d", versionFwOld_t.old_version_esp);
    ESP_LOGI(TAG, "✅ Version ra: %d", versionFwOld_t.old_version_ra);
    ESP_LOGI(TAG, "✅ Version msp: %d", versionFwOld_t.old_version_msp);
}


/**
 * @brief Tạo task OTA manager
 */
void oxii_ota_create_ota_task(void)
{
    // Kiểm tra task OTA manager đã chạy chưa
    if (s_taskUpdateFirmware) {
		ESP_LOGE(TAG, "Task process update firmware is running"); return;
	}

    // Tạo task OTA manager
    xTaskCreatePinnedToCore(oxii_ota_manager_task, "oxii_ota_manager_task", 1024*6, NULL, 3, NULL, 1);
}


/**
 * @brief Task OTA manager
 */
static void oxii_ota_manager_task(void *arg)
{   
    // Khởi tạo trạng thái OTA
    confirmEndOta_t.state = false;
    strcpy(confirmEndOta_t.dataSend, "");
    oxii_ota_save_state_end_ota();

    char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data\"}";
    oxii_mqtt_publish_state_update_firmware(data_send);

    s_taskUpdateFirmware = true;
    ESP_LOGW(TAG, "🔄 Begin task process update firmware"); 
    
    // switch (versionFwOld_t.caseUpdateFw)
	// {
	// 	// case 1: // OTA ESP
    //     // {
            ESP_LOGW(TAG, " --> OTA For ESP");
            if (oxii_ota_check_md5_file(linkFileEsp, PHASE_OTA_MCU_MAIN) == true)
            {
            	char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
            	oxii_mqtt_publish_state_update_firmware(data_send);

            	checkStateOtaEsp = true;
            	oxii_ota_save_state_ota_esp();
                
            	oxii_ota_http_do_ota(PHASE_OTA_MCU_MAIN);
            	oxii_ota_program_esp();
            }
            else 
            {
            	char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Fail\"}";
            	oxii_mqtt_publish_state_update_firmware(data_send);
            	oxii_ota_report_ota_failure();
            }
    //     // }

    //     break;
	// }

	vTaskDelay(1000/portTICK_PERIOD_MS);
	ESP_LOGW(TAG, "Delete task process update firmware");
	s_taskUpdateFirmware = false;
    vTaskDelete(NULL);
}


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
                                char *esp_md5, char *mcu_md5, char *mcu2_md5)
{
    if (!json_str || !esp_url || !mcu_url || !mcu2_url || 
        !esp_md5 || !mcu_md5 || !mcu2_md5) {
        ESP_LOGE(TAG, "❌ Tham số đầu vào null");
        oxii_ota_report_ota_failure();
        return false;
    }
    
    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ Parse JSON root thất bại");
        oxii_ota_report_ota_failure();
        return false;
    }
    
    // Parse linkOTAesp
    cJSON *linkOTAesp = cJSON_GetObjectItem(root, "linkOTAesp");
    if (cJSON_IsString(linkOTAesp) && linkOTAesp->valuestring) {
        strncpy(esp_url, linkOTAesp->valuestring, 255);
        esp_url[255] = '\0';
    }
    
    // Parse linkOTAmcu
    cJSON *linkOTAmcu = cJSON_GetObjectItem(root, "linkOTAmcu");
    if (cJSON_IsString(linkOTAmcu) && linkOTAmcu->valuestring) {
        strncpy(mcu_url, linkOTAmcu->valuestring, 255);
        mcu_url[255] = '\0';
    }
    
    // Parse linkOTAmcu2
    cJSON *linkOTAmcu2 = cJSON_GetObjectItem(root, "linkOTAmcu2");
    if (cJSON_IsString(linkOTAmcu2) && linkOTAmcu2->valuestring) {
        strncpy(mcu2_url, linkOTAmcu2->valuestring, 255);
        mcu2_url[255] = '\0';
    }
    
    // Parse md5Esp
    cJSON *md5Esp = cJSON_GetObjectItem(root, "md5Esp");
    if (cJSON_IsString(md5Esp) && md5Esp->valuestring) {
        strncpy(esp_md5, md5Esp->valuestring, 63);
        esp_md5[63] = '\0';
    }
    
    // Parse md5Mcu
    cJSON *md5Mcu = cJSON_GetObjectItem(root, "md5Mcu");
    if (cJSON_IsString(md5Mcu) && md5Mcu->valuestring) {
        strncpy(mcu_md5, md5Mcu->valuestring, 63);
        mcu_md5[63] = '\0';
    }
    
    // Parse md5Mcu2
    cJSON *md5Mcu2 = cJSON_GetObjectItem(root, "md5Mcu2");
    if (cJSON_IsString(md5Mcu2) && md5Mcu2->valuestring) {
        strncpy(mcu2_md5, md5Mcu2->valuestring, 63);
        mcu2_md5[63] = '\0';
    }
    
    cJSON_Delete(root);
    
    ESP_LOGI(TAG, "✅ Parse OTA command mới thành công:");
    ESP_LOGI(TAG, "   ESP URL: %s", esp_url);
    ESP_LOGI(TAG, "   MCU URL: %s", mcu_url);
    ESP_LOGI(TAG, "   MCU2 URL: %s", mcu2_url);
    ESP_LOGI(TAG, "   ESP MD5: %s", esp_md5);
    ESP_LOGI(TAG, "   MCU MD5: %s", mcu_md5);
    ESP_LOGI(TAG, "   MCU2 MD5: %s", mcu2_md5);

    // Lưu link và md5 vào biến global
    linkFileEsp = strdup(esp_url);
    linkFileRa = strdup(mcu_url);
    linkFileMsp = strdup(mcu2_url);
    valueMd5Esp = strdup(esp_md5);
    valueMd5Ra = strdup(mcu_md5);
    valueMd5Msp = strdup(mcu2_md5);
    
    return true;
}

/**
 * @brief Kiểm tra điều kiện OTA
 * @return true nếu điều kiện OTA được thỏa mãn, false nếu không
 */
bool oxii_ota_check_condition(char* linkFileEsp, char* linkFileRa, char* linkFileMsp, char* valueMd5Esp, char* valueMd5Ra, char* valueMd5Msp) 
{
    char linkFileEsp_t[250], linkFileRa_t[250], linkFileMsp_t[250];
	bool checkLinkFileEsp = false, checkLinkFileRa = false, checkLinkFileMsp = false;

	if ((linkFileEsp == NULL) || (linkFileRa == NULL) || (linkFileMsp == NULL) || (valueMd5Esp == NULL) || (valueMd5Ra == NULL) || (valueMd5Msp == NULL)) 
	{
		versionFwOld_t.caseUpdateFw = -1;
	}
	else if (strcmp(linkFileEsp, "none") == 0) 
	{
		versionFwOld_t.caseUpdateFw = -1; // nếu gửi không có link esp thì không hợp lệ
	}
	else 
	{
		if ((strcmp(linkFileRa, "none") == 0) && (strcmp(linkFileMsp, "none") == 0)) versionFwOld_t.caseUpdateFw = 1; // update mình esp
		else if ((strcmp(linkFileRa, "none") != 0) && (strcmp(linkFileMsp, "none") == 0)) versionFwOld_t.caseUpdateFw = 2; // update esp và ra
		else if ((strcmp(linkFileRa, "none") == 0) && (strcmp(linkFileMsp, "none") != 0)) versionFwOld_t.caseUpdateFw = 3; // update esp và msp
		else if ((strcmp(linkFileRa, "none") != 0) && (strcmp(linkFileMsp, "none") != 0)) versionFwOld_t.caseUpdateFw = 4; // update cả esp,ra,msp
		else versionFwOld_t.caseUpdateFw = -1;
	}

	if (versionFwOld_t.caseUpdateFw == -1) 
	{
		ESP_LOGE(TAG, "Link file invalid");
        oxii_ota_report_ota_failure();
		return false;
	}
	else if (versionFwOld_t.caseUpdateFw == 1) 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = oxii_ota_check_link_file(linkFileEsp_t, "ESP-");
        if (checkLinkFileEsp) return true;
        else {
            oxii_ota_report_ota_failure();
            return false;
        }
	}
	else if (versionFwOld_t.caseUpdateFw == 2) 
	{
		// strcpy(linkFileEsp_t, linkFileEsp);
		// checkLinkFileEsp = oxii_ota_check_link_file(linkFileEsp_t, "ESP-");

		// strcpy(linkFileRa_t, linkFileRa);
		// checkLinkFileRa = oxii_ota_check_link_file(linkFileRa_t, "RA-");

		// if (checkLinkFileEsp && checkLinkFileRa) return true;
		// else {
        //     oxii_ota_report_ota_failure();
        //     return false;
        // }
        strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = oxii_ota_check_link_file(linkFileEsp_t, "ESP-");
        if (checkLinkFileEsp) return true;
        else {
            oxii_ota_report_ota_failure();
            return false;
        }
	}
	else if (versionFwOld_t.caseUpdateFw == 3) 
	{
		// strcpy(linkFileEsp_t, linkFileEsp);
		// checkLinkFileEsp = oxii_ota_check_link_file(linkFileEsp_t, "ESP-");

		// strcpy(linkFileMsp_t, linkFileMsp);
		// checkLinkFileMsp = oxii_ota_check_link_file(linkFileMsp_t, "MSP-");

		// if (checkLinkFileEsp && checkLinkFileMsp) return true;
		// else {
        //     oxii_ota_report_ota_failure();
        //     return false;
        // }
        strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = oxii_ota_check_link_file(linkFileEsp_t, "ESP-");
        if (checkLinkFileEsp) return true;
        else {
            oxii_ota_report_ota_failure();
            return false;
        }
	}
	else if (versionFwOld_t.caseUpdateFw == 4) 
	{
		// strcpy(linkFileEsp_t, linkFileEsp);
		// checkLinkFileEsp = oxii_ota_check_link_file(linkFileEsp_t, "ESP-");

		// strcpy(linkFileRa_t, linkFileRa);
		// checkLinkFileRa = oxii_ota_check_link_file(linkFileRa_t, "RA-");

		// strcpy(linkFileMsp_t, linkFileMsp);
		// checkLinkFileMsp = oxii_ota_check_link_file(linkFileMsp_t, "MSP-");

		// if (checkLinkFileEsp && checkLinkFileRa && checkLinkFileMsp) return true;
		// else {
        //     oxii_ota_report_ota_failure();
        //     return false;
        // }
        strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = oxii_ota_check_link_file(linkFileEsp_t, "ESP-");
        if (checkLinkFileEsp) return true;
        else {
            oxii_ota_report_ota_failure();
            return false;
        }
	}

    oxii_ota_report_ota_failure();
	return false;
}

/**
 * @brief Kiểm tra link file OTA
 * @param link Chuỗi link file OTA
 * @param mcu_name Tên MCU
 * @return true nếu link file OTA hợp lệ, false nếu không
 */
bool  oxii_ota_check_link_file(char* link, char* mcu_name)
{
	char *findStrMcu = NULL;
	char *infoMcu = NULL, *infoModel = NULL, *infoVersionCommon = NULL, *infoVersionEsp = NULL, *infoVersionRa = NULL, *infoVersionMSP = NULL;

	findStrMcu = strstr(link, mcu_name);
	if (findStrMcu == NULL) 
	{
		ESP_LOGE(TAG, "Link file %s invalid", mcu_name);
		return false;
	}
	else 
	{
		ESP_LOGI(TAG, "Name file: %s", findStrMcu);
		
		infoMcu = strtok(findStrMcu, "-");
		ESP_LOGI(TAG, "MCU name: %s", infoMcu);

		infoModel = strtok(NULL, "-");
		if (infoModel == NULL) {
			ESP_LOGE(TAG, "Link file %s invalid", mcu_name);
			return false;
		}
		else {
			if (strcmp(infoModel, MODEL_NAME) == 0) {
				ESP_LOGI(TAG, "Model: %s", infoModel);

				infoVersionCommon = strtok(NULL, "-");
				if ((infoVersionCommon == NULL) || (strlen(infoVersionCommon) < MIN_LEN_COMMON) || (strlen(infoVersionCommon) > MAX_LEN_COMMON)) {
					ESP_LOGE(TAG, "Link file %s invalid", mcu_name);
					return false;
				}
				infoVersionEsp = strtok(NULL, "-");
				if ((infoVersionEsp == NULL) || (strlen(infoVersionEsp) < MIN_LEN_ESP) || (strlen(infoVersionEsp) > MAX_LEN_ESP)) {
					ESP_LOGE(TAG, "Link file %s invalid", mcu_name);
					return false;
				}
				infoVersionRa = strtok(NULL, "-");
				if ((infoVersionRa == NULL) || (strlen(infoVersionRa) < MIN_LEN_RA) || (strlen(infoVersionRa) > MAX_LEN_RA)) {
					ESP_LOGE(TAG, "Link file %s invalid", mcu_name);
					return false;
				}
				infoVersionMSP = strtok(NULL, "-");
				if ((infoVersionMSP == NULL) || (strlen(infoVersionMSP) < MIN_LEN_MSP) || (strlen(infoVersionMSP) > MAX_LEN_MSP)) {
					ESP_LOGE(TAG, "Link file %s invalid", mcu_name);
					return false;
				}
				else {
					ESP_LOGW(TAG, "Common verion name: %s", infoVersionCommon);
					ESP_LOGW(TAG, "ESP verion name: %s", infoVersionEsp);
					ESP_LOGW(TAG, "RA verion name: %s", infoVersionRa);
					ESP_LOGW(TAG, "MSP verion name: %s", infoVersionMSP);

                    // Kiểm tra version cũ
                    {
                        // Kiểm tra version common
                        char* version_temp = strtok(infoVersionCommon, "_"); // "CVER"
                        version_temp = strtok(NULL, "_"); // "4010"
                        if (version_temp != NULL) {
                            int checkVerCommon_Temp = atoi(version_temp);
                            if (checkVerCommon_Temp > versionFwOld_t.old_version_common) {
                                versionFwOld_t.old_version_common = checkVerCommon_Temp;
                                ESP_LOGI(TAG, "Common version: %d", versionFwOld_t.old_version_common);
                            }
                            else {
                                ESP_LOGE(TAG, "Common version %d <= %d", checkVerCommon_Temp, versionFwOld_t.old_version_common);
                                return false;
                            }
                        }
                        else {
                            ESP_LOGE(TAG, "Common version invalid");
                            return false;
                        }

                        // Kiểm tra version esp
                        version_temp = strtok(infoVersionEsp, "_");
                        version_temp = strtok(NULL, "_");
                        if (version_temp != NULL) {
                            int checkVerEsp_Temp = atoi(version_temp);
                            if (checkVerEsp_Temp > versionFwOld_t.old_version_esp) {
                                versionFwOld_t.old_version_esp = checkVerEsp_Temp;
                                ESP_LOGI(TAG, "ESP version: %d", versionFwOld_t.old_version_esp);
                            }
                            else {
                                ESP_LOGE(TAG, "ESP version %d <= %d", checkVerEsp_Temp, versionFwOld_t.old_version_esp);
                                return false;
                            }
                        }
                        else {
                            ESP_LOGE(TAG, "ESP version invalid");
                            return false;
                        }

                        // Kiểm tra version ra
                        version_temp = strtok(infoVersionRa, "_");
                        version_temp = strtok(NULL, "_");
                        if (version_temp != NULL) {
                            int checkVerRa_Temp = atoi(version_temp);
                            versionFwOld_t.old_version_ra = checkVerRa_Temp;
                            ESP_LOGI(TAG, "RA version: %d", versionFwOld_t.old_version_ra);
                        }
                        else {
                            ESP_LOGE(TAG, "RA version invalid");
                            return false;
                        }

                        // Kiểm tra version msp
                        version_temp = strtok(infoVersionMSP, "_");
                        version_temp = strtok(NULL, "_");
                        if (version_temp != NULL) {
                            int checkVerMSP_Temp = atoi(version_temp);
                            versionFwOld_t.old_version_msp = checkVerMSP_Temp;
                            ESP_LOGI(TAG, "MSP version: %d", versionFwOld_t.old_version_msp);
                        }
                        else {
                            ESP_LOGE(TAG, "MSP version invalid");
                            return false;
                        }
                    }
				}
			}
			else {
				ESP_LOGE(TAG, "Model invalid");
				return false;
			}
		}
	}

    return true;
}

/**
 * @brief Thực hiện OTA update qua HTTP
 * @param phase Pha OTA
 */
void oxii_ota_http_do_ota(uint8_t phase) 
{
    if (s_hasOtaTask) 
    {
        ESP_LOGE(TAG, "Task OTA is running");
        return;
    }

    if ((phase == PHASE_OTA_MCU_MAIN) || (phase == PHASE_OTA_MCU_TOUCH) || (phase == PHASE_OTA_MCU_VOICE))
    {
        otaPhase = phase;
        ESP_LOGW(TAG, "OTA for phase: %d", (int)otaPhase);
    }
    else
    {
        ESP_LOGE(TAG, "Phase OTA Invalid: %d", (int)otaPhase);
        return;
    }
    
    oxii_ota_create_do_ota_task();
}

/**
 * @brief Thực hiện OTA update qua HTTP
 * @param phase Pha OTA
 */
void oxii_ota_program_esp(void)
{
    bool result_final_ota_esp = true;
    esp_err_t s_write_ota_esp = ESP_OK;
    uint32_t maxTimeOtaForEsp = 0;

    uint8_t block_read_ota_esp[MAX_BLOCK_WRITE_OTA_ESP] = {0};

    uint32_t temp_1 = (s_otaMcuOffset / MAX_BLOCK_WRITE_OTA_ESP);
    uint32_t temp_2 = (s_otaMcuOffset % MAX_BLOCK_WRITE_OTA_ESP);
    
    ESP_LOGW(TAG, " ->> esp_block_info: 1.%u - 2.%u - 3.%u\n", (unsigned int)temp_1, (unsigned int)temp_2, (unsigned int)MAX_BLOCK_WRITE_OTA_ESP);
    ESP_LOGW(TAG, " --> Updating Firmware Mcu ESP...");

    if (s_otaMcuOffset == 0) {
        ESP_LOGE(TAG, "Không có dữ liệu firmware để ghi OTA (s_otaMcuOffset = 0)");
        oxii_ota_report_ota_failure();
        return;
    }

    while (true)
    {
        if (s_init_ota_esp == true) 
        {
            for (uint32_t read_esp = 0; read_esp < temp_1; read_esp++)
            {
                oxii_ota_bin_data_read_from_partition(read_esp * MAX_BLOCK_WRITE_OTA_ESP, block_read_ota_esp, MAX_BLOCK_WRITE_OTA_ESP);
                s_write_ota_esp = oxii_ota_esp_execute(block_read_ota_esp, MAX_BLOCK_WRITE_OTA_ESP, read_esp);

                if (s_write_ota_esp != ESP_OK) {
                    ESP_LOGE(TAG, "❌ esp_ota_write fail");
                    result_final_ota_esp = false;
                    break;
                }
            }

            if (temp_2 != 0) 
            {
                oxii_ota_bin_data_read_from_partition(temp_1 * MAX_BLOCK_WRITE_OTA_ESP, block_read_ota_esp, temp_2);
                s_write_ota_esp = oxii_ota_esp_execute(block_read_ota_esp, temp_2, temp_1);

                if (s_write_ota_esp != ESP_OK) {
                    ESP_LOGE(TAG, "❌ esp_ota_write fail");
                    result_final_ota_esp = false;
                }
            }

            if (result_final_ota_esp == true) 
            {
                ESP_LOGW(TAG, "✔️ --> end of progress ota for esp <-- ");
                oxii_ota_end_ota();
            }
            else 
            {
                ESP_LOGE(TAG, "❌ --> ota for esp failure <-- ");
                oxii_ota_report_ota_failure();
            }
            break;
        }
        else 
        {
            vTaskDelay(100/portTICK_PERIOD_MS);
        }
        
        if (maxTimeOtaForEsp == 0) maxTimeOtaForEsp = xTaskGetTickCount();
        if (xTaskGetTickCount() - maxTimeOtaForEsp > MAX_TIME_OTA_FOR_ESP) 
        {
            ESP_LOGW(TAG, "⏰ --> timeout ota for esp, restart...");
            esp_restart();
        }
    }
}

/**
 * @brief Tạo task OTA
 */
static void oxii_ota_create_do_ota_task(void)
{
    if (!s_hasOtaTask)
    {
        xTaskCreatePinnedToCore(oxii_ota_task, 
                                "oxii_ota_task", 6*1024, 
                                NULL, 3, NULL, 1);
    }
    else
    {
        ESP_LOGE(TAG, "s_hasOtaTask is running");
    }
}

static void oxii_ota_task(void *arg)
{
    s_hasOtaTask = true;

    if ((otaPhase == PHASE_OTA_MCU_MAIN) || (otaPhase == PHASE_OTA_MCU_TOUCH) || (otaPhase == PHASE_OTA_MCU_VOICE))
    {
        if (otaPhase == PHASE_OTA_MCU_MAIN)
        {
            ESP_LOGW(TAG, "OTA for MCU Main");
            s_init_ota_esp = oxii_ota_init_ota();
        }
        else if (otaPhase == PHASE_OTA_MCU_VOICE)
        {
            ESP_LOGW(TAG, "OTA for MCU Voice");
            oxii_ota_mcu_voice_task();
        }
        else if (otaPhase == PHASE_OTA_MCU_TOUCH) 
        {
            ESP_LOGW(TAG, "OTA for MCU Touch");
            oxii_ota_mcu_touch_task();
        }
    }

    vTaskDelay(1000/portTICK_PERIOD_MS);
    s_hasOtaTask = false;
    vTaskDelete(NULL);
}

/**
 * @brief Báo cáo lỗi OTA
 */
static void oxii_ota_report_ota_failure(void)
{
	char data_send[100] = "{\"Begin\":0,\"End\":1,\"Status\":\"Fail\"}";
	oxii_mqtt_publish_state_update_firmware(data_send);

    vTaskDelay(500/portTICK_PERIOD_MS);

	confirmEndOta_t.state = true;
	strcpy(confirmEndOta_t.dataSend, data_send);
	oxii_ota_save_state_end_ota();

	checkStateOtaEsp = false;
	oxii_ota_save_state_ota_esp();
	esp_restart();
}

/**
 * @brief Báo cáo thành công OTA
 */
static void oxii_ota_report_ota_success(void)
{
    char data_send[100] = "{\"Begin\":0,\"End\":1,\"Status\":\"Success\"}";
    oxii_mqtt_publish_state_update_firmware(data_send);

    confirmEndOta_t.state = true;
    oxii_ota_save_state_end_ota();

    oxii_ota_save_old_version_firmware();

    checkStateOtaEsp = false;
    oxii_ota_save_state_ota_esp();
}


/**
 * @brief Cập nhật version firmware
 */
static void oxii_ota_update_version_firmware(uint16_t hardver, uint16_t commonVer, uint16_t firmver, uint16_t mcuFirmver, uint16_t mcu2Firmver)
{
    oxii_mqtt_publish_version_firmware(hardver, commonVer, firmver, mcuFirmver, mcu2Firmver);
    oxii_mqtt_publish_model(1, MODEL_VER_NUMBER);

}


/**
 * @brief Lưu trạng thái OTA
 */
static void oxii_ota_save_state_end_ota(void) 
{
    oxii_database_write_blob(OXII_DATABASE_NAME_CONFIRM_END_OTA, 
                            OXII_DATABASE_KEY_UPDATE_FW_OLD, 
                            &confirmEndOta_t, sizeof(confirmEndOta_t));
}

/**
 * @brief Lưu version cũ
 */
static void oxii_ota_save_old_version_firmware(void)
{
    oxii_database_write_blob(OXII_DATABASE_NAME_VERSION_FW_OLD, 
                            OXII_DATABASE_KEY_UPDATE_FW_OLD, 
                            &versionFwOld_t, sizeof(versionFwOld_t));
}

static versionFwOld oxii_ota_get_old_version_firmware(void)
{
    versionFwOld versionFwOldTemp = {0};
    oxii_database_read_blob(OXII_DATABASE_NAME_VERSION_FW_OLD, 
                            OXII_DATABASE_KEY_UPDATE_FW_OLD, 
                            &versionFwOldTemp);
    return versionFwOldTemp;
}

/**
 * @brief Lưu trạng thái OTA ESP
 */
static void oxii_ota_save_state_ota_esp(void)
{
    oxii_database_write_blob(OXII_DATABASE_NAME_VERSION_FW_ESP, 
                            OXII_DATABASE_KEY_UPDATE_FW_OLD, 
                            &checkStateOtaEsp, sizeof(checkStateOtaEsp));
}


static bool oxii_ota_init_ota(void)
{
    esp_err_t err;
    bool result = false;
    /* update handle : set by esp_ota_begin(), must be freed via esp_ota_end() */

    ESP_LOGW(TAG, " --> Starting OTA ESP...");

    const esp_partition_t *configured = esp_ota_get_boot_partition();
    const esp_partition_t *running = esp_ota_get_running_partition();

    if (configured != running)
    {
        ESP_LOGE(TAG, "Configured OTA boot partition at offset 0x%08x, but running from offset 0x%08x", (unsigned int)configured->address, (unsigned int)running->address);
        ESP_LOGE(TAG, "(This can happen if either the OTA boot data or preferred boot image become corrupted somehow.)");
    }
    ESP_LOGW(TAG, " ->> Running partition type %d subtype %d (offset 0x%08x)\n", (int)running->type, (int)running->subtype, (unsigned int)running->address);

    update_partition = esp_ota_get_next_update_partition(NULL);
    ESP_LOGW(TAG, " -->> Writing to partition subtype %d at offset 0x%x\n", (int)update_partition->subtype, (unsigned int)update_partition->address);

    assert(update_partition != NULL);

    err = esp_ota_begin(update_partition, OTA_SIZE_UNKNOWN, &update_handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "esp_ota_begin failed, error=%d", err);
        result = false;
        esp_restart();
    }
    else 
    {
        result = true;
        ESP_LOGW(TAG, " ->> esp_ota_begin success");
    }
    return result;
}

static bool oxii_ota_bin_data_read_from_partition(size_t offset, void* dst, size_t size)
{
    uint32_t offset_max = (2656*1024);
    if ((offset > offset_max) || (((uint32_t)offset + size) > offset_max)) 
    {
        ESP_LOGE(TAG, "Offset Fail: %d Size %d", offset, size);
        return false;
    }

    if (esp_partition_read(partition, offset, dst, size) != ESP_OK) return false;
    else vTaskDelay(1/portTICK_PERIOD_MS);
    return true;
}

static bool oxii_ota_bin_data_write_to_partition(size_t offset, void* dst, size_t size)
{
    uint32_t offset_max = (2656*1024);
    if ((offset > offset_max) || (((uint32_t)offset + size) > offset_max)) 
    {
        ESP_LOGE(TAG, "Offset Fail: %d Size %d", offset, size);
        return false;
    }

    if (esp_partition_write(partition, offset, dst, size) == ESP_OK) 
    {
        vTaskDelay(1/portTICK_PERIOD_MS);
        return true;
    }
    else return false;
}

static esp_err_t oxii_ota_esp_execute(uint8_t *data, uint32_t len, uint32_t info)
{
    printf("\r>>> info %d, len %d", (int)info, (int)len);
    fflush(stdout);
    esp_err_t s_write = esp_ota_write(update_handle, data, len);
    vTaskDelay(2/portTICK_PERIOD_MS);
    return s_write;
}

static void oxii_ota_end_ota(void)
{
    if (esp_ota_end(update_handle) != ESP_OK)
    {
        ESP_LOGE(TAG, "❌ esp_ota_end failed!");
        esp_restart();
    }

    esp_err_t err = esp_ota_set_boot_partition(update_partition);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "❌ esp_ota_set_boot_partition failed! err=0x%x", err);
        esp_restart();
    }

    oxii_ota_report_ota_success();

    vTaskDelay(100/portTICK_PERIOD_MS);

    oxii_ota_update_version_firmware(HW_VERSION, versionFwOld_t.old_version_common, versionFwOld_t.old_version_esp, versionFwOld_t.old_version_ra, versionFwOld_t.old_version_msp);

    vTaskDelay(1000/portTICK_PERIOD_MS);

    ESP_LOGW(TAG, "🔄 --->>>> OTA SUCCESS");
    ESP_LOGW(TAG, "🔄 --->>>> Prepare to restart device..........");
    esp_restart();
}

static bool oxii_ota_check_md5_file(char *linkFile, uint8_t phase)
{
    uint32_t size_read_block = 0;
    if ((phase == PHASE_OTA_MCU_MAIN) || (phase == PHASE_OTA_MCU_TOUCH) || (phase == PHASE_OTA_MCU_VOICE))
    {
        if (phase == PHASE_OTA_MCU_MAIN) size_read_block = (32*1024);
        else if (phase == PHASE_OTA_MCU_TOUCH) size_read_block = (8*1024);
        else if (phase == PHASE_OTA_MCU_VOICE) size_read_block = (16*1024);
    }
    ESP_LOGW(TAG, " ==> Initialize size_read_block: %d bytes", (unsigned int)size_read_block);

    uint8_t *data_read_storage = (uint8_t*) heap_caps_malloc(size_read_block, MALLOC_CAP_SPIRAM);
    if (data_read_storage == NULL)
    {
        ESP_LOGE(TAG, "heap_caps_malloc fail");
        return false;
    }
    else
    {
        ESP_LOGW(TAG, " -> heap_caps_malloc ok: %d bytes, adr: %p\n", (unsigned int)size_read_block, data_read_storage);

        if ((phase == PHASE_OTA_MCU_MAIN) || (phase == PHASE_OTA_MCU_TOUCH) || (phase == PHASE_OTA_MCU_VOICE)) {

            if (oxii_ota_download_update_file(linkFile, phase) == true) {
                ESP_LOGW(TAG, " --> download file phase %d complete -> len: %d", (unsigned int)phase, (unsigned int)s_otaMcuOffset);

                if ((phase == PHASE_OTA_MCU_MAIN) || (phase == PHASE_OTA_MCU_VOICE)) {

                    uint32_t temp_a = (s_otaMcuOffset / size_read_block);
                    uint32_t temp_b = (s_otaMcuOffset % size_read_block);
                    ESP_LOGW(TAG, " ==> temp_a -> %d, temp_b -> %d\n", (unsigned int)temp_a, (unsigned int)temp_b);

                    if ((temp_a == 0) && (temp_b == 0)) {

                        ESP_LOGE(TAG, "dowload file invalid");
                        heap_caps_free(data_read_storage);
                        return false;
                    }
                    else if ((temp_a == 0) && (temp_b != 0)) {

                        if (oxii_ota_bin_data_read_from_partition(0, data_read_storage, temp_b) == true) {

                            char oxii_md5_result[32] = "";
                            oxii_ota_md5_checksum_begin();
                            oxii_ota_calculate_md5_checksum_single(data_read_storage, temp_b);
                            oxii_ota_md5_checksum_finish(oxii_md5_result);

                            if (strncmp(oxii_md5_result, (phase == PHASE_OTA_MCU_MAIN) ? valueMd5Esp : valueMd5Ra, 32) == 0) {
                                ESP_LOGW(TAG, " --> md5 check sum file %s duplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                                heap_caps_free(data_read_storage);
                                return true;
                            }
                            else {
                                ESP_LOGE(TAG, " --> md5 check sum file %s unduplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                                heap_caps_free(data_read_storage);
                                return false;
                            }
                        }
                        else {
                            ESP_LOGE(TAG, "read data from storage fail");
                            heap_caps_free(data_read_storage);
                            return false;
                        }
                    }
                    else if ((temp_a != 0) && (temp_b == 0)) {

                        char oxii_md5_result[32] = "";
                        oxii_ota_md5_checksum_begin();
                        for (uint8_t read = 0; read < temp_a; read++)
                        {
                            if (oxii_ota_bin_data_read_from_partition(size_read_block * read, data_read_storage, size_read_block) == true) {
                                oxii_ota_calculate_md5_checksum_single(data_read_storage, size_read_block);
                            }
                            else {
                                ESP_LOGE(TAG, "read data from storage fail");
                                heap_caps_free(data_read_storage);
                                oxii_ota_md5_checksum_finish(oxii_md5_result);
                                return false;
                            }
                        }
                        oxii_ota_md5_checksum_finish(oxii_md5_result);

                        if (strncmp(oxii_md5_result, (phase == PHASE_OTA_MCU_MAIN) ? valueMd5Esp : valueMd5Ra, 32) == 0) {
                            ESP_LOGW(TAG, " --> md5 check sum file %s duplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                            heap_caps_free(data_read_storage);
                            return true;
                        }
                        else {
                            ESP_LOGE(TAG, " --> md5 check sum file %s unduplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                            heap_caps_free(data_read_storage);
                            return false;
                        }
                    }
                    else if ((temp_a != 0) && (temp_b != 0)) {

                        char oxii_md5_result[32] = "";
                        oxii_ota_md5_checksum_begin();
                        for (uint8_t read = 0; read < temp_a; read++)
                        {
                            if (oxii_ota_bin_data_read_from_partition(size_read_block * read, data_read_storage, size_read_block) == true) {
                                oxii_ota_calculate_md5_checksum_single(data_read_storage, size_read_block);
                            }
                            else {
                                ESP_LOGE(TAG, "read data from storage fail");
                                heap_caps_free(data_read_storage);
                                oxii_ota_md5_checksum_finish(oxii_md5_result);
                                return false;
                            }
                        }
                        if (oxii_ota_bin_data_read_from_partition(size_read_block * temp_a, data_read_storage, temp_b) == true) {
                            oxii_ota_calculate_md5_checksum_single(data_read_storage, temp_b);
                        }
                        else {
                            ESP_LOGE(TAG, "read data from storage fail");
                            heap_caps_free(data_read_storage);
                            oxii_ota_md5_checksum_finish(oxii_md5_result);
                            return false;
                        }
                        oxii_ota_md5_checksum_finish(oxii_md5_result);

                        if (strncmp(oxii_md5_result, (phase == PHASE_OTA_MCU_MAIN) ? valueMd5Esp : valueMd5Ra, 32) == 0) {
                            ESP_LOGW(TAG, " --> md5 check sum file %s duplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                            heap_caps_free(data_read_storage);
                            return true;
                        }
                        else {
                            ESP_LOGE(TAG, " --> md5 check sum file %s unduplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                            heap_caps_free(data_read_storage);
                            return false;
                        }
                    }
                }
                else if (phase == PHASE_OTA_MCU_TOUCH) {

                    if (oxii_ota_bin_data_read_from_partition(0, data_read_storage, s_otaMcuOffset) == true) {

                        char oxii_md5_result[32] = "";
                        oxii_ota_md5_checksum_begin();
                        oxii_ota_calculate_md5_checksum_single(data_read_storage, s_otaMcuOffset);
                        oxii_ota_md5_checksum_finish(oxii_md5_result);

                        if (strncmp(oxii_md5_result, valueMd5Msp, 32) == 0) {
                            ESP_LOGW(TAG, " --> md5 check sum file msp duplicate\n");
                            heap_caps_free(data_read_storage);
                            return true;
                        }
                        else {
                            ESP_LOGE(TAG, " --> md5 check sum file msp unduplicate\n");
                            heap_caps_free(data_read_storage);
                            return false;
                        }
                    }
                    else {
                        ESP_LOGE(TAG, "read data from storage fail");
                        heap_caps_free(data_read_storage);
                        return false;
                    }
                }
            }
            else {
                ESP_LOGE(TAG, "dowload file fail");
                heap_caps_free(data_read_storage);
                return false;
            }
        }
        else {
            ESP_LOGE(TAG, "phase ota invalid");
            heap_caps_free(data_read_storage);
            return false;
        }
    }
    return false;
}


// MD5 Utils
static void oxii_ota_md5_checksum_begin(void)
{
    mbedtls_md5_init(&oxii_md5_ctx);
    mbedtls_md5_starts(&oxii_md5_ctx);
}

static void oxii_ota_calculate_md5_checksum_single(uint8_t *data_in, uint32_t data_len)
{
    // ESP_LOGW(TAG, "data_in %p, data_len %d\n", data_in, (unsigned int)data_len);
    mbedtls_md5_update(&oxii_md5_ctx, data_in, data_len);
	vTaskDelay(100/portTICK_PERIOD_MS);
}

static void oxii_ota_md5_checksum_finish(char *result) 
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
    ESP_LOGW(TAG, " (-_-) --> Oxii_Md5_Check_Sum: \"%s\" --> (^_^) \n", result);
}

// DOWNLOAD UPDATE FILE
static bool oxii_ota_download_update_file(char *linkFile, uint8_t phase)
{
    if ((phase == PHASE_OTA_MCU_MAIN) || (phase == PHASE_OTA_MCU_TOUCH) || (phase == PHASE_OTA_MCU_VOICE))
    {
        if (oxii_ota_create_get_partition_file_download(phase) == true)
        {
            ESP_LOGW(TAG, "create partition for ota success!");
            s_otaMcuOffset = 0;
        }
        else
        {
            ESP_LOGE(TAG, "create partition for ota failure!");
            return false;
        }
    }
    else 
    {
        ESP_LOGE(TAG, "Phase OTA Invalid: %d", (unsigned int)phase);
        return false;
    }
    
    ESP_LOGW(TAG, "start download file: %s", linkFile);
    bool result = false;
    otaPhase = phase;

    // Convert https to http if needed
    char http_link[300];
    if (strncmp(linkFile, "https://", 8) == 0) {
        snprintf(http_link, sizeof(http_link), "http://%s", linkFile + 8);
    } else {
        strncpy(http_link, linkFile, sizeof(http_link));
        http_link[sizeof(http_link) - 1] = '\0';
    }

    esp_http_client_config_t config = {
        .url = http_link,
        .event_handler = oxii_ota_download_update_file_callback,
        .transport_type = HTTP_TRANSPORT_OVER_TCP,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) 
    {
        uint32_t len_get_client = esp_http_client_get_content_length(client);
        uint32_t status_get_client = esp_http_client_get_status_code(client);

        ESP_LOGW(TAG, " -> download_file_status = %d, content_length = %d, s_otaMcuOffset = %d", 
                (unsigned int)status_get_client, (unsigned int)len_get_client, (unsigned int)s_otaMcuOffset);
        if (status_get_client == 200 || status_get_client == 201)
        {
            if (phase == PHASE_OTA_MCU_MAIN)
            {
                if ((len_get_client > (2656*1024)) || (s_otaMcuOffset > (2656*1024))) result = false;
            }
            else if (phase == PHASE_OTA_MCU_TOUCH)
            {
                if ((len_get_client > (8*1024)) || (s_otaMcuOffset > (8*1024))) result = false;
            }
            else if (phase == PHASE_OTA_MCU_VOICE)
            {
                if ((len_get_client > (512*1024)) || (s_otaMcuOffset > (512*1024))) result = false;
            }
            result = true;
        }
    } 
    else 
    {
        ESP_LOGE(TAG, "download file request failed: %s", esp_err_to_name(err));
    }
    esp_http_client_cleanup(client);

    return result;
}

// DOWNLOAD UPDATE FILE CALLBACK
static esp_err_t oxii_ota_download_update_file_callback(esp_http_client_event_t *evt)
{
    switch (evt->event_id) 
    {
        case HTTP_EVENT_REDIRECT:
            ESP_LOGW(TAG, "HTTP_EVENT_REDIRECT");
            break;
        case HTTP_EVENT_ERROR:
            ESP_LOGE(TAG, "HTTP_EVENT_ERROR");
            break;
        case HTTP_EVENT_ON_CONNECTED:
            // ESP_LOGW(TAG, "HTTP_EVENT_ON_CONNECTED");
            break;
        case HTTP_EVENT_HEADER_SENT:
            // ESP_LOGW(TAG, "HTTP_EVENT_HEADER_SENT");
            break;
        case HTTP_EVENT_ON_HEADER:
            // ESP_LOGW(TAG, "HTTP_EVENT_ON_HEADER, key=%s, value=%s", evt->header_key, evt->header_value);
            break;
        case HTTP_EVENT_ON_DATA:
            // ESP_LOGW(TAG, "HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
            if (!esp_http_client_is_chunked_response(evt->client)) 
            {
                // Write out data
                // ESP_LOGW(TAG, "%.*s", evt->data_len, (char*)evt->data);
                if (otaPhase == PHASE_OTA_MCU_MAIN)
                {
                    oxii_ota_bin_data_write_to_partition(s_otaMcuOffset, (void*)evt->data, (size_t)evt->data_len);
                    s_otaMcuOffset += evt->data_len;
                    // Báo tiến trình OTA
                    int total_len = esp_http_client_get_content_length(evt->client);
                    if (total_len > 0) {
                        int percent = (s_otaMcuOffset * 100) / total_len;
                        printf("\rOTA Progress: %d (%d/%d bytes)", percent, (unsigned int)s_otaMcuOffset, (unsigned int)total_len);
                        fflush(stdout);
                    }
                }
                else if (otaPhase == PHASE_OTA_MCU_TOUCH)
                {
                    oxii_ota_bin_data_write_to_partition(s_otaMcuOffset, (void*)evt->data, (size_t)evt->data_len);
                    s_otaMcuOffset += evt->data_len;
                    // ESP_LOGW(TAG, " s_otaMcuOffset %d\n", (unsigned int)s_otaMcuOffset);
                }  
                else if (otaPhase == PHASE_OTA_MCU_VOICE)
                {
                    oxii_ota_bin_data_write_to_partition(s_otaMcuOffset, (void*)evt->data, (size_t)evt->data_len);
                    s_otaMcuOffset += evt->data_len;
                    // ESP_LOGW(TAG, " s_otaMcuOffset %d\n", (unsigned int)s_otaMcuOffset);
                }   
            }

            break;
        case HTTP_EVENT_ON_FINISH:
            ESP_LOGW(TAG, "HTTP_EVENT_ON_FINISH");
            break;
        case HTTP_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "HTTP_EVENT_DISCONNECTED");
            // int mbedtls_err = 0;
            // esp_err_t err = esp_tls_get_and_clear_last_error(evt->data, &mbedtls_err, NULL);
            // if (err != 0) 
            // {
            //     ESP_LOGW(TAG, "Last esp error code: 0x%x", err);
            //     ESP_LOGW(TAG, "Last mbedtls failure: 0x%x", mbedtls_err);
            // }
            break;
    }
    return ESP_OK;
}

// CREATE GET PARTITION FILE DOWNLOAD
static bool oxii_ota_create_get_partition_file_download(uint8_t phase)
{
    esp_err_t err = ESP_OK;

    // Find the partition map in the partition table
    partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "storage");
    assert(partition != NULL);
    
    ESP_LOGW(TAG, "Partition Info: %s, %d, %d, %x, %d, Enrypted: %d\n", partition->label, (unsigned int)partition->type, (unsigned int)partition->subtype, (unsigned int)partition->address, (unsigned int)partition->size, (unsigned int)partition->encrypted);
    ESP_LOGW(TAG, "Prepare Erase Partiton....\n");
    
    ESP_LOGW(TAG, " --> time \"begin\" erase partition: %s, %d\n", partition->label, (unsigned int)xTaskGetTickCount());
    err = esp_partition_erase_range(partition, 0, partition->size);

    if (err == ESP_OK)
    {
        ESP_LOGW(TAG, "Erase Phase %d Done!", (unsigned int)phase);
        ESP_LOGW(TAG, " --> time \"end\" erase partition: %s, %d\n", partition->label, (unsigned int)xTaskGetTickCount());
        return true;
    }
    else
    {
        ESP_LOGE(TAG, "Erase Phase %d Err %d", (unsigned int)phase, (unsigned int)err);
        ESP_LOGW(TAG, " --> time \"end\" erase partition: %s, %d\n", partition->label, (unsigned int)xTaskGetTickCount());
        return false;
    }

    return false;
}

// OTA FOR MCU VOICE
static void oxii_ota_mcu_voice_task(void)
{
    if (g_mcuVoiceOtaRunning) 
    {
        ESP_LOGE(TAG, "Task OTA for mcu voice is running");
        return;
    }
    xTaskCreatePinnedToCore(oxii_ota_mcu_voice_task_handle, "oxii_ota_mcu_voice_task_handle", 4*1024, NULL, 3, NULL, 1);
}

// OTA FOR MCU TOUCH
static void oxii_ota_mcu_touch_task(void)
{
    if (g_mcuTouchOtaRunning) 
    {
        ESP_LOGE(TAG, "Task OTA for mcu touch is running");
        return;
    }
    xTaskCreatePinnedToCore(oxii_ota_mcu_touch_task_handle, "oxii_ota_mcu_touch_task_handle", 4*1024, NULL, 3, NULL, 1);
}

#define OK (1)
#define NG (0)
static void oxii_ota_mcu_voice_task_handle(void *arg)
{
    vTaskDelay(500/portTICK_PERIOD_MS);
    g_mcuVoiceOtaRunning = true;
    vTaskDelay(500/portTICK_PERIOD_MS);

    oxii_voice_pin_init();
    oxii_voice_change_to(9600, true);

    while(1)
    {       
        oxii_voice_boot_mode_entry();
        oxii_voice_uart_flush_input();
        ESP_LOGW(TAG, "Synchonous Prepare...");
        vTaskDelay(100/portTICK_PERIOD_MS);

        if (oxii_voice_synchonous() == true)
        {
            ESP_LOGW(TAG, "Synchonous Ok");
        }
        else
        {
            ESP_LOGE(TAG, "Synchonous Fail");
            oxii_voice_boot_mode_release(NG);
            goto ota_done1;
        }

        if (oxii_voice_inquiry() == true)
        {
            ESP_LOGW(TAG, "Inquiry Ok");
        }
        else
        {
            ESP_LOGE(TAG, "Inquiry Fail");
            oxii_voice_boot_mode_release(NG);
            goto ota_done1;
        }

        if (oxii_voice_change_baud(115200) == true)
        {
            vTaskDelay(3/portTICK_PERIOD_MS);
            oxii_voice_change_to(115200, true);
            ESP_LOGW(TAG, "Change Baud Ok");
        }
        else 
        {
            ESP_LOGE(TAG, "Change Baud Fail");
            oxii_voice_boot_mode_release(NG);
            goto ota_done1;
        }

        if (oxii_voice_get_signature() == true)
        {
            ESP_LOGW(TAG, "Get Signature Ok");
        }
        else 
        {
            ESP_LOGE(TAG, "Get Signature Fail");
            oxii_voice_boot_mode_release(NG);
            goto ota_done1;
        }

        if (oxii_voice_get_area_info() == true)
        {
            ESP_LOGW(TAG, "Get Info Areas Ok");
        }
        else 
        {
            ESP_LOGE(TAG, "Get Info Areas Fail");
            oxii_voice_boot_mode_release(NG);
            goto ota_done1;
        }

        if (oxii_voice_erase_command() == true)
        {
            ESP_LOGW(TAG, "Erase Ok");
        }
        else 
        {
            ESP_LOGE(TAG, "Erase Fail");
            oxii_voice_boot_mode_release(NG);
            goto ota_done1;
        }

        if (oxii_voice_command_send_data() == true)
        {
            ESP_LOGW(TAG, "Program Ok");
        }
        else 
        {
            ESP_LOGE(TAG, "Program Fail");
            oxii_voice_boot_mode_release(NG);
            goto ota_done1;
        }

        if (oxii_voice_check_data() == true)
        {
            ESP_LOGW(TAG, "Check Data Ok");
        }
        else 
        {
            ESP_LOGE(TAG, "Check Data Fail");
            oxii_voice_boot_mode_release(NG);
            goto ota_done1;
        }
       
        oxii_voice_boot_mode_release(OK);

    ota_done1:
        ESP_LOGW(TAG, "Done");
        checkStateOtaRa = false;
        vTaskDelay(100/portTICK_PERIOD_MS);
        vTaskDelete(NULL);  
    }
}

static void oxii_ota_mcu_touch_task_handle(void *arg)
{
    while(1)
    {
        vTaskDelay(5000/portTICK_PERIOD_MS);
    }
}   