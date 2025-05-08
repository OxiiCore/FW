#include <string.h>
#include "esp_log.h"
#include "mqtt_client.h"

#include "oxii_mqtt_manager.h"
#include "oxii_mqtt_config.h"

static const char *TAG = "OXII_MQTT_MANAGER";

extern const uint8_t certificate_cert_pem_start[]   asm("_binary_certificate_pem_crt_start");
extern const uint8_t certificate_cert_pem_end[]     asm("_binary_certificate_pem_crt_end");
extern const uint8_t private_key_pem_start[]        asm("_binary_private_pem_key_start");
extern const uint8_t private_key_pem_end[]          asm("_binary_private_pem_key_end");
extern const uint8_t mqtt_eclipse_org_pem_start[]   asm("_binary_mqtt_eclipse_org_pem_start");
extern const uint8_t mqtt_eclipse_org_pem_end[]     asm("_binary_mqtt_eclipse_org_pem_end");


static char mqtt_client_id[32];
static esp_mqtt_client_handle_t mqtt_client = NULL;

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    //esp_mqtt_client_handle_t client = event->client;

    switch (event->event_id) {
        case MQTT_EVENT_CONNECTED: {
            ESP_LOGW(TAG, "MQTT_EVENT_CONNECTED");
            char sub_topic[60] = {'\0'};
            sprintf(sub_topic, "d/%s/s/smarthiz/#", mqtt_client_id);
            ESP_LOGW(TAG, "Topic: %s", sub_topic);
            esp_mqtt_client_subscribe(mqtt_client, sub_topic, 0);
            //esp_mqtt_client_publish(client, "esp32/pub", "Hello from ESP32", 0, 0, 0);
            break;

        }
         
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "MQTT_EVENT_DISCONNECTED");
            break;

        case MQTT_EVENT_SUBSCRIBED:
            ESP_LOGW(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_PUBLISHED:
            ESP_LOGW(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_DATA:
            ESP_LOGW(TAG, "MQTT_EVENT_DATA");
            printf("TOPIC=%.*s\r\n", event->topic_len, event->topic);
            printf("DATA=%.*s\r\n", event->data_len, event->data);
            break;
            
        default:
            ESP_LOGW(TAG, "Other event id:%d", event->event_id);
            break;
    }
}

void oxii_mqtt_manager_init(char *client_id)
{
    strcpy(mqtt_client_id, client_id);

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address = {
                .uri = "mqtts://" AWS_IOT_ENDPOINT,
                .port = AWS_IOT_PORT
            },
            .verification.certificate = (const char *)mqtt_eclipse_org_pem_start,
        },
        .credentials = {
            .client_id = mqtt_client_id,
            .authentication = {
                .certificate = (const char *)certificate_cert_pem_start,
                .key = (const char *)private_key_pem_start,
            }
        },
        .session.keepalive = 60
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client == NULL) {
        ESP_LOGE(TAG, "Failed to initialize MQTT client");
        return;
    }

    esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_err_t err = esp_mqtt_client_start(mqtt_client);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start MQTT client");
    }
}

esp_err_t oxii_mqtt_manager_deinit(void)
{
    ESP_LOGW(TAG, "Deinitializing OXII MQTT Manager");
    if (mqtt_client) {
        esp_mqtt_client_stop(mqtt_client);
        esp_mqtt_client_destroy(mqtt_client);
        mqtt_client = NULL;
    }
    return ESP_OK;
}

esp_err_t oxii_mqtt_manager_publish(const char* data, int len)
{
    if (!mqtt_client) {
        return ESP_ERR_INVALID_STATE;
    }
    return esp_mqtt_client_publish(mqtt_client, AWS_IOT_TOPIC_PUBLISH, data, len, 1, 0);
}