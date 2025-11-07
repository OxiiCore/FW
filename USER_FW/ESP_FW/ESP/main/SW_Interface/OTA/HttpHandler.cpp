/**
 ******************************************************************************
 * @file    HttpHandler.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "HttpHandler.h"
#include <cJSON.h>
#include "Wifi_handler.h"
#include "DateTime.h"
#include "esp_http_client.h"
#include "esp_tls.h"
#ifdef CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
#include "esp_crt_bundle.h"
#endif
#include "MqttHandler.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "HTTP"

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
extern uint16_t lenCert;
extern uint16_t lenKey;
extern mqtt_certKey_t *pMqttCertKey;

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
esp_err_t downloadCerificate_callback(esp_http_client_event_t *evt)
{
    switch (evt->event_id) 
    {
        case HTTP_EVENT_ERROR:
            log_info("HTTP_EVENT_ERROR");
            break;
        case HTTP_EVENT_ON_CONNECTED:
            log_info("HTTP_EVENT_ON_CONNECTED");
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
                memcpy(pMqttCertKey->cert + lenCert, evt->data, evt->data_len);
                lenCert += evt->data_len;
            }
            break;
        case HTTP_EVENT_ON_FINISH:
            log_info("HTTP_EVENT_ON_FINISH");
            break;
        case HTTP_EVENT_DISCONNECTED:
            log_info("HTTP_EVENT_DISCONNECTED");
            // int mbedtls_err = 0;
            // esp_err_t err = esp_tls_get_and_clear_last_error(evt->data, &mbedtls_err, NULL);
            // if (err != 0) 
            // {
            //     log_info("Last esp error code: 0x%x", err);
            //     log_info("Last mbedtls failure: 0x%x", mbedtls_err);
            // }
            break;
        case HTTP_EVENT_REDIRECT:
            log_info("HTTP_EVENT_REDIRECT");
            break;
    }
    return ESP_OK;
}

bool Http_downloadFileCertificate(char *linkFile)
{
    bool result = false;
    
    // ESP-IDF 5.2.3: Cấu hình TLS với certificate bundle support (nếu được enable)
    esp_http_client_config_t config = {};
    config.url = linkFile;
    config.event_handler = downloadCerificate_callback;
    config.transport_type = HTTP_TRANSPORT_OVER_SSL;
    config.skip_cert_common_name_check = false;
#ifdef CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
    config.crt_bundle_attach = esp_crt_bundle_attach;  // Sử dụng certificate bundle cho ESP-IDF 5.2.3
#else
    config.crt_bundle_attach = NULL;  // Không sử dụng certificate bundle nếu chưa được enable
#endif
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) 
    {
        log_error("Failed to initialize HTTP client");
        return false;
    }

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) 
    {
        int status_code = esp_http_client_get_status_code(client);
        int64_t content_length = esp_http_client_get_content_length(client);
        log_info("download ceritficate file Status = %d, content_length = %lld", status_code, content_length);
        
        if (status_code == 200 || status_code == 201)
        {
            result = true;
            pMqttCertKey->cert[lenCert] = '\0';
            log_warning("download ceritficate file OK");
        }
        else
        {
            log_error("download ceritficate file failed with status code: %d", status_code);
        }
    } 
    else 
    {
        log_error("download ceritficate file failed: %s", esp_err_to_name(err));
    }
    
    esp_http_client_cleanup(client);

    return result;
}

esp_err_t downloadCKey_callback(esp_http_client_event_t *evt)
{
    switch (evt->event_id) 
    {
        case HTTP_EVENT_ERROR:
            log_info("HTTP_EVENT_ERROR");
            break;
        case HTTP_EVENT_ON_CONNECTED:
            log_info("HTTP_EVENT_ON_CONNECTED");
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
                memcpy(pMqttCertKey->key + lenKey,evt->data,evt->data_len);
                lenKey += evt->data_len;
            }

            break;
        case HTTP_EVENT_ON_FINISH:
            log_info("HTTP_EVENT_ON_FINISH");
            break;
        case HTTP_EVENT_DISCONNECTED:
            log_info("HTTP_EVENT_DISCONNECTED");
            // int mbedtls_err = 0;
            // esp_err_t err = esp_tls_get_and_clear_last_error(evt->data, &mbedtls_err, NULL);
            // if (err != 0) 
            // {
            //     log_info("Last esp error code: 0x%x", err);
            //     log_info("Last mbedtls failure: 0x%x", mbedtls_err);
            // }
            break;
        case HTTP_EVENT_REDIRECT:
            log_info("HTTP_EVENT_REDIRECT");
            break;
    }
    return ESP_OK;
}

bool Http_downloadFileKeyMqtt(char *linkFile)
{
    bool result = false;
    
    // ESP-IDF 5.2.3: Cấu hình TLS với certificate bundle support (nếu được enable)
    esp_http_client_config_t config = {};
    config.url = linkFile;
    config.event_handler = downloadCKey_callback;
    config.transport_type = HTTP_TRANSPORT_OVER_SSL;
    config.skip_cert_common_name_check = false;
#ifdef CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
    config.crt_bundle_attach = esp_crt_bundle_attach;  // Sử dụng certificate bundle cho ESP-IDF 5.2.3
#else
    config.crt_bundle_attach = NULL;  // Không sử dụng certificate bundle nếu chưa được enable
#endif
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) 
    {
        log_error("Failed to initialize HTTP client");
        return false;
    }

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) 
    {
        int status_code = esp_http_client_get_status_code(client);
        int64_t content_length = esp_http_client_get_content_length(client);
        log_info("download key file Status = %d, content_length = %lld", status_code, content_length);
        
        if (status_code == 200 || status_code == 201)
        {
            result = true;
            pMqttCertKey->key[lenKey] = '\0';
            log_warning("download key file OK");
        }
        else
        {
            log_error("download key file failed with status code: %d", status_code);
        }
    } 
    else 
    {
        log_error("download key file failed: %s", esp_err_to_name(err));
    }
    
    esp_http_client_cleanup(client);
    
    return result;
}

/***********************************************/