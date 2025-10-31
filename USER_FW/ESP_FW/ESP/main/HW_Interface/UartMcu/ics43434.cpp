/**
 ******************************************************************************
 * @file    ics43434.cpp
 * @author  Sharitek Co.,LTD.
 * @date    September 15, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "ics43434.h"
#include "UartVoice.h"
#include "UartTouch.h"
#include "voiceAuto.h"
#include "MqttHandler.h"
#include "SMT_Protocol.h"
#include "BLE_handler.h"
#include "BLE_Mesh_handler.h"
#include "Global.h"
#include "OTA_http.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "ICS_43434"

#ifndef DISABLE_LOG_ALL
#define ICS_43434_LOG_INFO_ON
#endif

#ifdef ICS_43434_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define PARTITION_NAME              "storage"

#define URL_DATA_VOICE              "http://18.143.54.167:9999/api/voice/recognize"

#define BYTE_RATE                   (16000)     // tốc độ lấy mẫu -> 16khz
#define MAX_SAMPLES                 (160)       // số mẫu cho phép lấy -> 160 mẫu <=> lấy mẫu trong 10ms
#define SIZE_HEADER_WAV             (44)        // size của header file định dạng .wav
#define MAX_TIME_RECORD             (250)       // thời gian lấy mẫu = time * 10ms

#define FREE_HEAP_SAFETY_ICS        (10*1024)   // mức RAM tối thiểu cho phép

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool ble_inited;
extern bool bleMesh_inited;
extern bool g_isMqttConnected;
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint8_t otaPhase;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool ics_i2s_init = false;
bool begin_record_samples = false;
bool end_record_samples = true;
int count_samples = 0;
uint16_t time_record = MAX_TIME_RECORD;
const esp_partition_t *data_partition = NULL;

/*******************************************************************************
 * Process Partition Storage Functions
 ******************************************************************************/
void ICS_initPartitionStorage()
{
    data_partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, PARTITION_NAME);
    if (data_partition != NULL) 
    {
        log_info("Partiton address: 0x%08lx, size: %lu bytes, label: \"%s\"", data_partition->address, data_partition->size, data_partition->label);
        // ESP_ERROR_CHECK(esp_partition_erase_range(data_partition, 0, data_partition->size));
    } 
    else 
    {
        log_error("Partition error: can't find partition name: %s", PARTITION_NAME);
    }
}

bool ICS_writePartitionStorage(size_t offset, void* dst, size_t size)
{
    if (esp_partition_write(data_partition, offset, dst, size) == ESP_OK) return true;
    else return false;
}

bool ICS_readPartitionStorage(size_t offset, void* dst, size_t size)
{
    if (esp_partition_read(data_partition, offset, dst, size) == ESP_OK) return true;
    else return false;
}

/*******************************************************************************
 * Process HTTP Functions
 ******************************************************************************/
static esp_err_t voice_http_event_handler(esp_http_client_event_t *evt)
{
    switch(evt->event_id) 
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
            // log_info("HTTP_EVENT_ON_DATA, len=%d, data=%s", evt->data_len, (char*)evt->data);
            break;
        case HTTP_EVENT_ON_FINISH:
            // log_info("HTTP_EVENT_ON_FINISH");
            break;
        case HTTP_EVENT_DISCONNECTED:
            log_warning("HTTP_EVENT_DISCONNECTED");
            break;
        case HTTP_EVENT_REDIRECT:
            log_info("HTTP_EVENT_REDIRECT");
            break;
    }
    return ESP_OK;
}

void ICS_postRawDataVoice(char *data, int len)
{
    esp_err_t err;
    esp_http_client_config_t config = {
        .url = URL_DATA_VOICE,
        .event_handler = voice_http_event_handler,
        .transport_type = HTTP_TRANSPORT_OVER_TCP,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);

    esp_http_client_set_method(client, HTTP_METHOD_POST);
    esp_http_client_set_header(client, "x-api-key", "NnAsq85tXjiOAx7tDneVTlFHMZvPYJ98");
    esp_http_client_set_header(client, "x-serinumber", g_product_Id);
    esp_http_client_set_header(client, "Content-Type", "application/octet-stream");

    err = esp_http_client_set_post_field(client, data, len);
    if (err == ESP_OK) {
        log_info("Post data ok, len = %d", len);
    }
    else {
        log_error("Post data failed");
    }

    err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        log_warning("Http post Status = %d, content_length = %lld", esp_http_client_get_status_code(client), esp_http_client_get_content_length(client));
    } 
    else {
        log_error("Http post request failed: %s", esp_err_to_name(err));
    }

    err = esp_http_client_cleanup(client);
    if (err == ESP_OK) {
        log_warning("Client cleanup ok");
    }
    else {
        log_error("Client cleanup failed");
    }
}

/*******************************************************************************
 * Process I2S Functions
 ******************************************************************************/
void ICS_i2sInit()
{
    if (!ics_i2s_init)
    {
        i2s_config_t i2s_config;
        i2s_config.mode = (i2s_mode_t)(I2S_MODE_SLAVE | I2S_MODE_RX);
        i2s_config.sample_rate = BYTE_RATE;
        i2s_config.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
        i2s_config.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
        i2s_config.communication_format = I2S_COMM_FORMAT_I2S;
        i2s_config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL2;
        i2s_config.dma_buf_count = 4;
        i2s_config.dma_buf_len = 1024;
        i2s_config.use_apll = false;
        i2s_config.tx_desc_auto_clear = false;
        i2s_config.fixed_mclk = 0;

        i2s_pin_config_t pin_config;
        pin_config.bck_io_num = I2S_BCK_IO;
        pin_config.ws_io_num = I2S_WS_IO;
        pin_config.data_out_num = I2S_DO_IO;
        pin_config.data_in_num = I2S_DI_IO;

        i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
        i2s_set_pin(I2S_NUM_0, &pin_config);

        ics_i2s_init = true;
    }
}

void ICS_addHeaderFileWav(uint32_t data_len, char *param)
{
    // xem chi tiết định dạng file .wav http://soundfile.sapp.org/doc/WaveFormat/

    char header_file_wav[SIZE_HEADER_WAV] = {0x52, 0x49, 0x46, 0x46, 0x00, 0x00, 0x00, 0x00, 0x57, 0x41, 0x56, 0x45, 0x66, 0x6d, 0x74, 0x20, 
                                             0x10, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x80, 0x3e, 0x00, 0x00, 0x00, 0x7d, 0x00, 0x00, 
                                             0x02, 0x00, 0x10, 0x00, 0x64, 0x61, 0x74, 0x61, 0x00, 0x00, 0x00, 0x00};

    uint32_t chunk_size_1, chunk_size_2;

    chunk_size_2 = data_len;
    chunk_size_1 = chunk_size_2 + 36;

    // chunk size 1
    header_file_wav[4] = (chunk_size_1) & 0xff;
    header_file_wav[5] = (chunk_size_1 >> 8) & 0xff;
    header_file_wav[6] = (chunk_size_1 >> 16) & 0xff;
    header_file_wav[7] = (chunk_size_1 >> 24) & 0xff;

    // chunk size 2
    header_file_wav[40] = (chunk_size_2) & 0xff;
    header_file_wav[41] = (chunk_size_2 >> 8) & 0xff;
    header_file_wav[42] = (chunk_size_2 >> 16) & 0xff;
    header_file_wav[43] = (chunk_size_2 >> 24) & 0xff;

    char buf_data = 0;
    for (int i = 0; i < SIZE_HEADER_WAV; i++)
    {
        // lưu header file .wav vào bộ nhớ động
        buf_data = header_file_wav[i];
        *(param + i) = buf_data;
    }
}

int ICS_readDataSamples(char *param)
{
    // read from i2s
    int32_t *raw_samples = (int32_t*) malloc(sizeof(int32_t) * MAX_SAMPLES);
    size_t bytes_read = 0;
    
    i2s_read(I2S_NUM_0, raw_samples, sizeof(int32_t) * MAX_SAMPLES, &bytes_read, portMAX_DELAY);

    int samples_read = bytes_read / sizeof(int32_t);
    int16_t samples_write;

    for (int i = 0; i < samples_read; i++)
    {
        // nếu số mẫu thu được lơn hơn số mẫu cho phép thì bỏ qua
        if (count_samples > (MAX_SAMPLES * MAX_TIME_RECORD)) continue;

        // xử lý mẫu raw từ dma buffer
        samples_write = (raw_samples[i] & 0xFFFFFFF0) >> 11;
        *(param + SIZE_HEADER_WAV + (count_samples*2)) = (samples_write) & 0xff;
        *(param + SIZE_HEADER_WAV + (count_samples*2) + 1) = (samples_write >> 8) & 0xff;
        count_samples++;
    }

    time_record--;
    free(raw_samples);
    return samples_read;
}

void ICS_processSamples(int number_samples, char *param)
{
    // số mẫu thu đc là 2 bytes, chuyển sang 1 byte để xử lý
    int single_samples = number_samples * 2;

    ICS_addHeaderFileWav(single_samples, param);
    ICS_postRawDataVoice(param, SIZE_HEADER_WAV + single_samples);

    count_samples = 0;
    time_record = MAX_TIME_RECORD;
}

static void ICS_taskReadDataVoice(void *arg)
{
    log_warning("Create task app_taskReadVoice");

    char *raw_data_voice = NULL;
    uint32_t free_heap_temp = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    uint32_t free_heap_safety_ics = SIZE_HEADER_WAV + (MAX_SAMPLES * time_record * sizeof(int16_t)) + (MAX_SAMPLES * sizeof(int32_t)) + FREE_HEAP_SAFETY_ICS;

    if (free_heap_temp < free_heap_safety_ics) {
        // nếu bộ nhớ động bé hơn mức an toàn thì delete task
        log_warning("free heap less than minimum: %lu bytes", free_heap_safety_ics);
        goto end_task;
    }
    else {
        // cấp phát bộ nhớ động cho file .wav
        uint32_t size_file_wav = SIZE_HEADER_WAV + (MAX_SAMPLES * time_record * sizeof(int16_t));
        raw_data_voice = (char*) heap_caps_malloc(size_file_wav, MALLOC_CAP_SPIRAM);
        // nếu cấp phát bộ nhớ động không thành công thì delete task
        if (raw_data_voice == NULL) {
            log_error("heap_caps_malloc fail, return...");
            goto end_task;
        }
        else {
            log_info("heap_caps_malloc ok: %lu bytes, adr: %p", size_file_wav, raw_data_voice);
            vTaskDelay(500/portTICK_PERIOD_MS);
        }
    }

    while (begin_record_samples)
    {
        ICS_readDataSamples(raw_data_voice);
        if (time_record == 0) begin_record_samples = false;
    }

    log_info("count samples: %d", count_samples);
    ICS_processSamples(count_samples, raw_data_voice);
    heap_caps_free(raw_data_voice);

end_task:
    begin_record_samples = false;
    end_record_samples = true;

    log_warning("Delete task app_taskReadVoice");
    vTaskDelay(200/ portTICK_PERIOD_MS);
    vTaskDelete(NULL);
}

void ICS_creatTaskReadDataVoice()
{
    if (!ics_i2s_init)
    {
        return;
    }
    else if (otaPhase != PHASE_OTA_NONE)
    {
        log_error("OTA is running, return...");
        return;
    }
    else if (begin_record_samples || !end_record_samples) 
    {
        log_warning("Task app_taskReadVoice is running, return...");
        return;
    }
    else if (!g_isMqttConnected)
    {
        log_warning("Disconnect to server, return...");
        return;
    }
        
    // Task disabled to save memory (6KB stack) - Voice recording feature not used
    log_warning("ICS_taskReadDataVoice is disabled to save memory. Voice recording feature not available.");
    begin_record_samples = false;
    end_record_samples = true;
    // xTaskCreatePinnedToCore(ICS_taskReadDataVoice, "appTaskReadVoice", 6*1024, CPU_CORE_0, 3, NULL, CPU_CORE_0);
}

/***********************************************/