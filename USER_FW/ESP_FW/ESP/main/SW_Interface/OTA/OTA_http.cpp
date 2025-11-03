/**
 ******************************************************************************
 * @file    OTA_http.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "OTA_http.h"
#include <cJSON.h>
#include "Wifi_handler.h"
#include "esp_ota_ops.h"
#include "nvs.h"
#include "HttpHandler.h"
#include "WatchDog.h"
#include "esp_http_client.h"
#include "esp_tls.h"
#include "BLD_mcuTouch.h"
#include "FlashHandler.h"
#include "BLD_mcuVoice.h"
#include "MqttHandler.h"
#include "BLE_handler.h"
#include "wifi_repeater.h"
#include "SMT_Protocol.h"
#include "BLE_Mesh_handler.h"
#include "UartTouch.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "OTA_HTTP"

#ifndef DISABLE_LOG_ALL
#define HTTP_LOG_INFO_ON
#endif

#ifdef HTTP_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool checkStateOtaMsp;
extern bool checkStateOtaRa;
extern bool g_mcuTouchOtaRunning;
extern bool g_mcuVoiceOtaRunning;
extern char *valueMd5Esp, *valueMd5Ra, *valueMd5Msp;
extern info_repeater_t info_repeater;
extern ble_mesh_info_active info_active;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool s_hasOtaTask = false;
bool s_init_ota_esp = false;
uint8_t otaPhase = PHASE_OTA_NONE;
uint32_t cntDelay_s = 0;
uint32_t s_otaMcuOffset = 0;
esp_ota_handle_t update_handle = 0;
const esp_partition_t *update_partition = NULL;
const esp_partition_t *partition = NULL;

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
bool OTA_binDataReadFromPartition(size_t offset, void* dst, size_t size)
{
    uint32_t offset_max = (2656*1024);
    if ((offset > offset_max) || (((uint32_t)offset + size) > offset_max)) 
    {
        log_error("Offset Fail: %d Size %d", offset, size);
        return false;
    }

    if (esp_partition_read(partition, offset, dst, size) != ESP_OK) return false;
    else vTaskDelay(1/portTICK_PERIOD_MS);
    return true;
}

bool OTA_binDataWriteToPartition(size_t offset, void* dst, size_t size)
{
    uint32_t offset_max = (2656*1024);
    if ((offset > offset_max) || (((uint32_t)offset + size) > offset_max)) 
    {
        log_error("Offset Fail: %d Size %d", offset, size);
        return false;
    }

    if (esp_partition_write(partition, offset, dst, size) == ESP_OK) 
    {
        vTaskDelay(1/portTICK_PERIOD_MS);
        return true;
    }
    else return false;
}

bool OTA_createGetPartitionFileDownload(uint8_t phase)
{
    esp_err_t err = ESP_OK;

    // Find the partition map in the partition table
    partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "storage");
    assert(partition != NULL);
    
    printf("Partition Info: %s, %d, %d, %x, %d, Enrypted: %d\n", partition->label, partition->type, partition->subtype, partition->address, partition->size, partition->encrypted);
    printf("Prepare Erase Partiton....\n");
    
    printf(" --> time \"begin\" erase partition: %s, %d\n", partition->label, xTaskGetTickCount());
    err = esp_partition_erase_range(partition, 0, partition->size);

    if (err == ESP_OK)
    {
        log_warning("Erase Phase %d Done!", phase);
        printf(" --> time \"end\" erase partition: %s, %d\n", partition->label, xTaskGetTickCount());
        return true;
    }
    else
    {
        log_error("Erase Phase %d Err %d", phase, err);
        printf(" --> time \"end\" erase partition: %s, %d\n", partition->label, xTaskGetTickCount());
        return false;
    }

    return false;
}

esp_err_t downloadUpdateFile_callback(esp_http_client_event_t *evt)
{
    switch (evt->event_id) 
    {
        case HTTP_EVENT_ERROR:
            log_error("HTTP_EVENT_ERROR");
            break;
        case HTTP_EVENT_ON_CONNECTED:
            log_warning("HTTP_EVENT_ON_CONNECTED");
            break;
        case HTTP_EVENT_HEADER_SENT:
            // log_info("HTTP_EVENT_HEADER_SENT");
            break;
        case HTTP_EVENT_ON_HEADER:
            // log_info("HTTP_EVENT_ON_HEADER, key=%s, value=%s", evt->header_key, evt->header_value);
            break;
        case HTTP_EVENT_ON_DATA:
            // log_info("HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
            if (!esp_http_client_is_chunked_response(evt->client)) 
            {
                // Write out data
                // printf("%.*s", evt->data_len, (char*)evt->data);
                if (otaPhase == PHASE_OTA_MCU_MAIN)
                {
                    OTA_binDataWriteToPartition(s_otaMcuOffset, (void*)evt->data, (size_t)evt->data_len);
                    s_otaMcuOffset += evt->data_len;
                    // printf(" %d\n", s_otaMcuOffset);
                }
                else if (otaPhase == PHASE_OTA_MCU_TOUCH)
                {
                    OTA_binDataWriteToPartition(s_otaMcuOffset, (void*)evt->data, (size_t)evt->data_len);
                    s_otaMcuOffset += evt->data_len;
                    // printf(" %d\n", s_otaMcuOffset);
                }  
                else if (otaPhase == PHASE_OTA_MCU_VOICE)
                {
                    OTA_binDataWriteToPartition(s_otaMcuOffset, (void*)evt->data, (size_t)evt->data_len);
                    s_otaMcuOffset += evt->data_len;
                    // printf(" %d\n", s_otaMcuOffset);
                }   
            }

            break;
        case HTTP_EVENT_ON_FINISH:
            log_warning("HTTP_EVENT_ON_FINISH");
            break;
        case HTTP_EVENT_DISCONNECTED:
            log_warning("HTTP_EVENT_DISCONNECTED");
            // int mbedtls_err = 0;
            // esp_err_t err = esp_tls_get_and_clear_last_error(evt->data, &mbedtls_err, NULL);
            // if (err != 0) 
            // {
            //     log_info("Last esp error code: 0x%x", err);
            //     log_info("Last mbedtls failure: 0x%x", mbedtls_err);
            // }
            break;
    }
    return ESP_OK;
}

bool downloadUpdateFile(char *linkFile, uint8_t phase)
{
    if ((phase == PHASE_OTA_MCU_MAIN) || (phase == PHASE_OTA_MCU_TOUCH) || (phase == PHASE_OTA_MCU_VOICE))
    {
        if (OTA_createGetPartitionFileDownload(phase) == true)
        {
            log_warning("create partition for ota success!");
            s_otaMcuOffset = 0;
        }
        else
        {
            log_error("create partition for ota failure!");
            return false;
        }
    }
    else 
    {
        log_error("Phase OTA Invalid: %d", phase);
        return false;
    }
    
    log_warning("start download file: %s", linkFile);
    bool result = false;
    otaPhase = phase;

    esp_http_client_config_t config = {
        .url = linkFile,
        .event_handler = downloadUpdateFile_callback,
        .transport_type = HTTP_TRANSPORT_OVER_TCP,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) 
    {
        uint32_t len_get_client = esp_http_client_get_content_length(client);
        uint32_t status_get_client = esp_http_client_get_status_code(client);

        log_warning(" -> download_file_status = %d, content_length = %lu, s_otaMcuOffset = %lu", status_get_client, len_get_client, s_otaMcuOffset);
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
        log_error("download file request failed: %s", esp_err_to_name(err));
    }
    esp_http_client_cleanup(client);

    return result;
}

bool Init_Ota()
{
    esp_err_t err;
    bool result = false;
    /* update handle : set by esp_ota_begin(), must be freed via esp_ota_end() */

    log_warning(" --> Starting OTA ESP...");

    const esp_partition_t *configured = esp_ota_get_boot_partition();
    const esp_partition_t *running = esp_ota_get_running_partition();

    if (configured != running)
    {
        log_error("Configured OTA boot partition at offset 0x%08x, but running from offset 0x%08x", configured->address, running->address);
        log_error("(This can happen if either the OTA boot data or preferred boot image become corrupted somehow.)");
    }
    printf(" ->> Running partition type %d subtype %d (offset 0x%08x)\n", running->type, running->subtype, running->address);

    update_partition = esp_ota_get_next_update_partition(NULL);
    printf(" -->> Writing to partition subtype %d at offset 0x%x\n", update_partition->subtype, update_partition->address);
    assert(update_partition != NULL);

    err = esp_ota_begin(update_partition, OTA_SIZE_UNKNOWN, &update_handle);
    if (err != ESP_OK)
    {
        log_error("esp_ota_begin failed, error=%d", err);
        result = false;
        ESP_resetChip();
    }
    else 
    {
        result = true;
        log_warning(" ->> esp_ota_begin success");
    }
    return result;
}

void End_Ota()
{
    if (esp_ota_end(update_handle) != ESP_OK)
    {
        log_error("esp_ota_end failed!");
        ESP_resetChip();
    }

    esp_err_t err = esp_ota_set_boot_partition(update_partition);
    if (err != ESP_OK)
    {
        log_error("esp_ota_set_boot_partition failed! err=0x%x", err);
        ESP_resetChip();
    }

    log_warning(" --->>>> Prepare to restart system..........");
    ESP_resetChip();
}

esp_err_t OTA_Esp_Execute(uint8_t *data, uint32_t len, uint32_t info)
{
    printf(" >>> info %d, len %d\n", info, len);
    esp_err_t s_write = esp_ota_write(update_handle, data, len);
    vTaskDelay(2/portTICK_PERIOD_MS);
    return s_write;
}

void OTA_Program_Esp()
{
    bool result_final_ota_esp = true;
    esp_err_t s_write_ota_esp = ESP_OK;
    uint32_t maxTimeOtaForEsp = 0;

    uint8_t block_read_ota_esp[MAX_BLOCK_WRITE_OTA_ESP] = {0};

    uint32_t temp_1 = (s_otaMcuOffset / MAX_BLOCK_WRITE_OTA_ESP);
    uint32_t temp_2 = (s_otaMcuOffset % MAX_BLOCK_WRITE_OTA_ESP);
    
    printf(" ->> esp_block_info: 1.%d - 2.%d - 3.%d\n", temp_1, temp_2, MAX_BLOCK_WRITE_OTA_ESP);
    log_warning(" --> Updating Firmware Mcu ESP...");

    while (true)
    {
        if (s_init_ota_esp == true) 
        {
            for (uint32_t read_esp = 0; read_esp < temp_1; read_esp++)
            {
                OTA_binDataReadFromPartition(read_esp * MAX_BLOCK_WRITE_OTA_ESP, block_read_ota_esp, MAX_BLOCK_WRITE_OTA_ESP);
                s_write_ota_esp = OTA_Esp_Execute(block_read_ota_esp, MAX_BLOCK_WRITE_OTA_ESP, read_esp);

                if (s_write_ota_esp != ESP_OK) {
                    log_error("esp_ota_write fail");
                    result_final_ota_esp = false;
                    break;
                }
            }

            if (temp_2 != 0) 
            {
                OTA_binDataReadFromPartition(temp_1 * MAX_BLOCK_WRITE_OTA_ESP, block_read_ota_esp, temp_2);
                s_write_ota_esp = OTA_Esp_Execute(block_read_ota_esp, temp_2, temp_1);

                if (s_write_ota_esp != ESP_OK) {
                    log_error("esp_ota_write fail");
                    result_final_ota_esp = false;
                }
            }

            if (result_final_ota_esp == true) 
            {
                log_warning(" --> end of progress ota for esp <-- ");
                End_Ota();
            }
            else 
            {
                log_error(" --> ota for esp failure <-- ");
                reportOtaFailure();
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
            log_warning(" --> timeout ota for esp, restart...");
            ESP_resetChip();
        }
    }
}

bool OTA_Md5_Checksum_File(char *linkFile, uint8_t phase)
{
    if (info_repeater.check_wifiRepeater == false) WIFI_HANDLER_WAIT_CONECTED_NOMAL_FOREVER;
    else WIFI_REPEATER_HANDLER_WAIT_CONECTED_NOMAL_FOREVER;

    uint32_t size_read_block = 0;
    if ((phase == PHASE_OTA_MCU_MAIN) || (phase == PHASE_OTA_MCU_TOUCH) || (phase == PHASE_OTA_MCU_VOICE))
    {
        if (phase == PHASE_OTA_MCU_MAIN) size_read_block = (32*1024);
        else if (phase == PHASE_OTA_MCU_TOUCH) size_read_block = (8*1024);
        else if (phase == PHASE_OTA_MCU_VOICE) size_read_block = (16*1024);
    }
    log_warning(" ==> Initialize size_read_block: %lu bytes", size_read_block);

    uint8_t *data_read_storage = (uint8_t*) heap_caps_malloc(size_read_block, MALLOC_CAP_SPIRAM);
    if (data_read_storage == NULL)
    {
        log_error("heap_caps_malloc fail");
        return false;
    }
    else
    {
        printf(" -> heap_caps_malloc ok: %lu bytes, adr: %p\n", size_read_block, data_read_storage);

        if ((phase == PHASE_OTA_MCU_MAIN) || (phase == PHASE_OTA_MCU_TOUCH) || (phase == PHASE_OTA_MCU_VOICE)) {

            if (downloadUpdateFile(linkFile, phase) == true) {
                log_warning(" --> download file phase %d complete -> len: %lu", phase, s_otaMcuOffset);

                if ((phase == PHASE_OTA_MCU_MAIN) || (phase == PHASE_OTA_MCU_VOICE)) {

                    uint32_t temp_a = (s_otaMcuOffset / size_read_block);
                    uint32_t temp_b = (s_otaMcuOffset % size_read_block);
                    printf(" ==> temp_a -> %lu, temp_b -> %lu\n", temp_a, temp_b);

                    if ((temp_a == 0) && (temp_b == 0)) {

                        log_error("dowload file invalid");
                        heap_caps_free(data_read_storage);
                        return false;
                    }
                    else if ((temp_a == 0) && (temp_b != 0)) {

                        if (OTA_binDataReadFromPartition(0, data_read_storage, temp_b) == true) {

                            char oxii_md5_result[32] = "";
                            md5_checksum_begin();
                            calculate_md5_checksum_single(data_read_storage, temp_b);
                            md5_checksum_finish(oxii_md5_result);

                            if (strncmp(oxii_md5_result, (phase == PHASE_OTA_MCU_MAIN) ? valueMd5Esp : valueMd5Ra, 32) == 0) {
                                printf(" --> md5 check sum file %s duplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                                heap_caps_free(data_read_storage);
                                return true;
                            }
                            else {
                                log_error(" --> md5 check sum file %s unduplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                                heap_caps_free(data_read_storage);
                                return false;
                            }
                        }
                        else {
                            log_error("read data from storage fail");
                            heap_caps_free(data_read_storage);
                            return false;
                        }
                    }
                    else if ((temp_a != 0) && (temp_b == 0)) {

                        char oxii_md5_result[32] = "";
                        md5_checksum_begin();
                        for (uint8_t read = 0; read < temp_a; read++)
                        {
                            if (OTA_binDataReadFromPartition(size_read_block * read, data_read_storage, size_read_block) == true) {
                                calculate_md5_checksum_single(data_read_storage, size_read_block);
                            }
                            else {
                                log_error("read data from storage fail");
                                heap_caps_free(data_read_storage);
                                md5_checksum_finish(oxii_md5_result);
                                return false;
                            }
                        }
                        md5_checksum_finish(oxii_md5_result);

                        if (strncmp(oxii_md5_result, (phase == PHASE_OTA_MCU_MAIN) ? valueMd5Esp : valueMd5Ra, 32) == 0) {
                            printf(" --> md5 check sum file %s duplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                            heap_caps_free(data_read_storage);
                            return true;
                        }
                        else {
                            log_error(" --> md5 check sum file %s unduplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                            heap_caps_free(data_read_storage);
                            return false;
                        }
                    }
                    else if ((temp_a != 0) && (temp_b != 0)) {

                        char oxii_md5_result[32] = "";
                        md5_checksum_begin();
                        for (uint8_t read = 0; read < temp_a; read++)
                        {
                            if (OTA_binDataReadFromPartition(size_read_block * read, data_read_storage, size_read_block) == true) {
                                calculate_md5_checksum_single(data_read_storage, size_read_block);
                            }
                            else {
                                log_error("read data from storage fail");
                                heap_caps_free(data_read_storage);
                                md5_checksum_finish(oxii_md5_result);
                                return false;
                            }
                        }
                        if (OTA_binDataReadFromPartition(size_read_block * temp_a, data_read_storage, temp_b) == true) {
                            calculate_md5_checksum_single(data_read_storage, temp_b);
                        }
                        else {
                            log_error("read data from storage fail");
                            heap_caps_free(data_read_storage);
                            md5_checksum_finish(oxii_md5_result);
                            return false;
                        }
                        md5_checksum_finish(oxii_md5_result);

                        if (strncmp(oxii_md5_result, (phase == PHASE_OTA_MCU_MAIN) ? valueMd5Esp : valueMd5Ra, 32) == 0) {
                            printf(" --> md5 check sum file %s duplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                            heap_caps_free(data_read_storage);
                            return true;
                        }
                        else {
                            log_error(" --> md5 check sum file %s unduplicate\n", (phase == PHASE_OTA_MCU_MAIN) ? "esp" : "ra");
                            heap_caps_free(data_read_storage);
                            return false;
                        }
                    }
                }
                else if (phase == PHASE_OTA_MCU_TOUCH) {

                    if (OTA_binDataReadFromPartition(0, data_read_storage, s_otaMcuOffset) == true) {

                        char oxii_md5_result[32] = "";
                        md5_checksum_begin();
                        calculate_md5_checksum_single(data_read_storage, s_otaMcuOffset);
                        md5_checksum_finish(oxii_md5_result);

                        if (strncmp(oxii_md5_result, valueMd5Msp, 32) == 0) {
                            printf(" --> md5 check sum file msp duplicate\n");
                            heap_caps_free(data_read_storage);
                            return true;
                        }
                        else {
                            log_error(" --> md5 check sum file msp unduplicate\n");
                            heap_caps_free(data_read_storage);
                            return false;
                        }
                    }
                    else {
                        log_error("read data from storage fail");
                        heap_caps_free(data_read_storage);
                        return false;
                    }
                }
            }
            else {
                log_error("dowload file fail");
                heap_caps_free(data_read_storage);
                return false;
            }
        }
        else {
            log_error("phase ota invalid");
            heap_caps_free(data_read_storage);
            return false;
        }
    }
    return false;
}

static void otaTask(void *arg)
{
    s_hasOtaTask = true;

    if ((otaPhase == PHASE_OTA_MCU_MAIN) || (otaPhase == PHASE_OTA_MCU_TOUCH) || (otaPhase == PHASE_OTA_MCU_VOICE))
    {
        if (otaPhase == PHASE_OTA_MCU_MAIN)
        {
            s_init_ota_esp = Init_Ota();
        }
        // Voice feature removed
        // else if (otaPhase == PHASE_OTA_MCU_VOICE)
        // {
        //     bldMcuVoice_taskUpdate();
        // }
        if (otaPhase == PHASE_OTA_MCU_TOUCH) 
        {
            bldMcu_taskUpdate();
        }
    }

    vTaskDelay(1000/portTICK_PERIOD_MS);
    s_hasOtaTask = false;
    vTaskDelete(NULL);
}

static void OTA_createDoOtaTask()
{
    if (!s_hasOtaTask)
    {
        xTaskCreatePinnedToCore(otaTask, "otaTask", 7*1024, (void *)CPU_CORE_0, 3, NULL, CPU_CORE_0);
    }
    else
    {
        log_error("s_hasOtaTask is running");
    }
}

void OTA_Http_Do_Ota(uint8_t phase)
{
    if (s_hasOtaTask) 
    {
        log_error("Task OTA is running");
        return;
    }

    if ((phase == PHASE_OTA_MCU_MAIN) || (phase == PHASE_OTA_MCU_TOUCH) || (phase == PHASE_OTA_MCU_VOICE))
    {
        otaPhase = phase;
        log_warning("OTA for phase: %d", otaPhase);
    }
    else
    {
        log_error("Phase OTA Invalid: %d", otaPhase);
        return;
    }
    
    OTA_createDoOtaTask();
}

/***********************************************/