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
#include "BLD_mcu.h"
#include "FlashHandler.h"
#include "BLD_mcuVoice.h"
#include "MqttHandler.h"
#include "BLE_handler.h"
#include "wifi_repeater.h"
#include "SMT_Protocol.h"
#include "BLE_Mesh_handler.h"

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
extern bool checkStateOtaMcu;
extern bool g_mcuOtaRunning;
extern bool g_mcuVoiceOtaRunning;
extern uint8_t g_newFirmMcuOta;
extern dataInfoWifiRepeater_t infoWifiRepeater;
extern ble_mesh_info_active info_active;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool hasOtaTaskV2 = false;
char s_linkDownLoad[210];
char s_linkDownLoadMcu[210];
uint8_t otaPhase = PHASE_OTA_NONE;
uint32_t cntDelay_s = 0;
uint32_t s_otaMcuRx130Offset = 0; // dung cho ca RA6M1
esp_ota_handle_t update_handle = 0;
const esp_partition_t *update_partition = NULL;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void initOTA();
void endOTA();

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
esp_err_t downloadUpdateFile_callback(esp_http_client_event_t *evt)
{
    switch(evt->event_id) 
    {
        case HTTP_EVENT_ERROR:
            log_info( "HTTP_EVENT_ERROR");
            break;
        case HTTP_EVENT_ON_CONNECTED:
            log_info( "HTTP_EVENT_ON_CONNECTED");
            break;
        case HTTP_EVENT_HEADER_SENT:
            // log_info( "HTTP_EVENT_HEADER_SENT");
            break;
        case HTTP_EVENT_ON_HEADER:
            // log_info( "HTTP_EVENT_ON_HEADER, key=%s, value=%s", evt->header_key, evt->header_value);
            break;
        case HTTP_EVENT_ON_DATA:
            // log_info( "HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
            // printf("0");
            if (!esp_http_client_is_chunked_response(evt->client)) 
            {
                // printf("1");
                // Write out data
                // printf("%.*s", evt->data_len, (char*)evt->data);
                if (otaPhase == PHASE_OTA_ESP)
                {
                    esp_ota_write(update_handle, (const void *)evt->data, (size_t)evt->data_len);
                    vTaskDelay(2/portTICK_PERIOD_MS);
                }
                else if (otaPhase == PHASE_OTA_MCU)
                {
                    bld_binDataWriteToPartition(s_otaMcuRx130Offset, (void*)evt->data, (size_t)evt->data_len);
                    s_otaMcuRx130Offset += evt->data_len;
                    printf(" %d\n",s_otaMcuRx130Offset);
                }  
                else if (otaPhase == PHASE_OTA_MCU_VOICE)
                {
                    bldVoice_binDataWriteToPartition(s_otaMcuRx130Offset, (void*)evt->data, (size_t)evt->data_len);
                    s_otaMcuRx130Offset += evt->data_len;
                    printf(" %d\n",s_otaMcuRx130Offset);
                }   
            }

            break;
        case HTTP_EVENT_ON_FINISH:
            log_info( "HTTP_EVENT_ON_FINISH");
            break;
        case HTTP_EVENT_DISCONNECTED:
            log_info( "HTTP_EVENT_DISCONNECTED");
            // int mbedtls_err = 0;
            // esp_err_t err = esp_tls_get_and_clear_last_error(evt->data, &mbedtls_err, NULL);
            // if (err != 0) {
            //     log_info( "Last esp error code: 0x%x", err);
            //     log_info( "Last mbedtls failure: 0x%x", mbedtls_err);
            // }
            break;
    }
    return ESP_OK;
}

bool downloadUpdateFile(char *linkFile)
{
    if (otaPhase == PHASE_OTA_ESP)
    {
        initOTA();    
    }
    else if (otaPhase == PHASE_OTA_MCU || otaPhase == PHASE_OTA_MCU_VOICE)
    {
        bld_createGetPartitionFileDownload(otaPhase);
        s_otaMcuRx130Offset = 0;
    }
    else 
    {
        return false;
    }
    
    log_info("start download file: %s", linkFile);
    bool result = false;

    esp_http_client_config_t config = {
        .url = linkFile,
        .event_handler = downloadUpdateFile_callback,
        .transport_type = HTTP_TRANSPORT_OVER_TCP,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) 
    {
        log_info( "downloadUpdateFile Status = %d, content_length = %d", esp_http_client_get_status_code(client), esp_http_client_get_content_length(client));
        if (esp_http_client_get_status_code(client) == 200 || esp_http_client_get_status_code(client) == 201)
        {
            if(otaPhase == PHASE_OTA_ESP)  
            {
                endOTA();
            } 
            result = true;
        }
    } 
    else 
    {
        log_warning( "downloadUpdateFile request failed: %s", esp_err_to_name(err));
    }
    esp_http_client_cleanup(client);

    return result;
}

void initOTA()
{
    esp_err_t err;
    /* update handle : set by esp_ota_begin(), must be freed via esp_ota_end() */

    log_info("Starting OTA ...");

    const esp_partition_t *configured = esp_ota_get_boot_partition();
    const esp_partition_t *running = esp_ota_get_running_partition();

    if (configured != running)
    {
        log_info("Configured OTA boot partition at offset 0x%08x, but running from offset 0x%08x", configured->address, running->address);
        log_info("(This can happen if either the OTA boot data or preferred boot image become corrupted somehow.)");
    }
    log_info("Running partition type %d subtype %d (offset 0x%08x)", running->type, running->subtype, running->address);

    update_partition = esp_ota_get_next_update_partition(NULL);
    log_info("Writing to partition subtype %d at offset 0x%x", update_partition->subtype, update_partition->address);
    assert(update_partition != NULL);

    err = esp_ota_begin(update_partition, OTA_SIZE_UNKNOWN, &update_handle);
    if (err != ESP_OK)
    {
        log_info("esp_ota_begin failed, error=%d", err);
        ESP_resetChip();
    }
    log_info("esp_ota_begin succeeded");
}

void endOTA()
{
    if (esp_ota_end(update_handle) != ESP_OK)
    {
        log_info("esp_ota_end failed!");
        ESP_resetChip();
    }
    esp_err_t err = esp_ota_set_boot_partition(update_partition);
    if (err != ESP_OK)
    {
        log_info("esp_ota_set_boot_partition failed! err=0x%x", err);
        ESP_resetChip();
    }
    log_info("Prepare to restart system!");
    ESP_resetChip();
    return;
}

static void otaTask_v2(void *arg)
{
    hasOtaTaskV2 = true;

    if (!infoWifiRepeater.check_wifiRepeater) WIFI_HANDLER_WAIT_CONECTED_NOMAL_FOREVER;
    else WIFI_REPEATER_HANDLER_WAIT_CONECTED_NOMAL_FOREVER;

    if (info_active.checkBleMesh) BLE_Mesh_releaseBleMesh();
	else BLE_releaseBle();

    uint8_t retryTime = 0;
    for (retryTime = 0; retryTime < 3; retryTime++)
    {
        if (otaPhase == PHASE_OTA_ESP)
        {
            if (downloadUpdateFile(s_linkDownLoad))
            {
                break;
            }
        }
        else if (otaPhase == PHASE_OTA_MCU || otaPhase == PHASE_OTA_MCU_VOICE)
        {
            if (g_mcuOtaRunning || g_mcuVoiceOtaRunning)
            {
                printf("ota busy....\n");
                break;
            }   
            if (downloadUpdateFile(s_linkDownLoadMcu))
            {
                //set state HAVE_NEW_FIRM_MCU
                g_newFirmMcuOta = HAD_NEW_FIRM_MCU;
                if (FlashHandler_saveMcuOtaStt() == true)
                {
                    if (otaPhase == PHASE_OTA_MCU_VOICE)
                    {
                        bldMcuVoice_taskUpdate();
                    }
                    else if(otaPhase == PHASE_OTA_MCU) {
                        bldMcu_taskUpdate();
                    }
                }
                //create task ota mcu
                break;
            }
        }
        
        vTaskDelay(10000 / portTICK_RATE_MS);
    }
    if ((retryTime >= 3) && (otaPhase == PHASE_OTA_MCU || otaPhase == PHASE_OTA_MCU_VOICE || otaPhase == PHASE_OTA_ESP))
    {
        if (otaPhase == PHASE_OTA_ESP)
        {
            checkUpdateVerFwEsp();
        }
        else if (otaPhase == PHASE_OTA_MCU_VOICE)
        {
            bldMcuVoice_updateStatusMqtt(BLD_VOICE_STT_DOWNLOAD_FAIL);
            checkStateOtaMcu = false;
        }
        else if (otaPhase == PHASE_OTA_MCU)
        {
            bldMcu_updateStatusMqtt(BLD_STT_DOWNLOAD_FAIL);
        }
    }
    hasOtaTaskV2 = false;
    vTaskDelete(NULL);
}

bool OtaHttp_createDoOtaTask()
{
    if(!hasOtaTaskV2)
    {
        xTaskCreatePinnedToCore(otaTask_v2, "otaTask_v2", 4*1024, (void *)CPU_CORE_1, 3, NULL, CPU_CORE_1);
        return true;
    }
    return false;
}

void OTA_http_DoOTA(char *linkFile, uint8_t phase)
{
    if (hasOtaTaskV2) 
    {
        log_warning("Task OTA is running");
        return;
    }

    log_info("DoOTA link: %s",linkFile);
    if (phase == PHASE_OTA_ESP)
    {
        s_linkDownLoad[0] = '\0';
	    strcpy(s_linkDownLoad,linkFile); 
    }
    else if (phase == PHASE_OTA_MCU)
    {
        s_linkDownLoadMcu[0] = '\0';
	    strcpy(s_linkDownLoadMcu,linkFile); 
    }
    else if (phase == PHASE_OTA_MCU_VOICE)
    {
        s_linkDownLoadMcu[0] = '\0';
	    strcpy(s_linkDownLoadMcu,linkFile); 
    }
    else
    {
       return;
    }
    
    otaPhase = phase;   
    OtaHttp_createDoOtaTask();
}

/***********************************************/