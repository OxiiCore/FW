#include <string.h>
#include "esp_log.h"
#include "mqtt_client.h"
#include "cJSON.h"

#include "oxii_mqtt_manager.h"
#include "oxii_parse_json.h"

static const char *TAG = "OXII_MQTT_MANAGER";

extern const uint8_t certificate_cert_pem_start[]   asm("_binary_certificate_pem_crt_start");
extern const uint8_t certificate_cert_pem_end[]     asm("_binary_certificate_pem_crt_end");
extern const uint8_t private_key_pem_start[]        asm("_binary_private_pem_key_start");
extern const uint8_t private_key_pem_end[]          asm("_binary_private_pem_key_end");
extern const uint8_t mqtt_eclipse_org_pem_start[]   asm("_binary_mqtt_eclipse_org_pem_start");
extern const uint8_t mqtt_eclipse_org_pem_end[]     asm("_binary_mqtt_eclipse_org_pem_end");

// Định nghĩa event group handle và semaphore
static EventGroupHandle_t mqtt_event_group = NULL;
static SemaphoreHandle_t mqtt_event_semaphore = NULL;

static char device_serial[20];
static esp_mqtt_client_handle_t mqtt_client = NULL;

// 1. Khởi tạo danh sách cron job
struct cron_job_list cron_job_list;

static void oxii_mqtt_create_publish_topic(char* serial,
                                            uint8_t mqtt_id,
                                            char* topic, 
                                            char* topic_string);

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;

    switch (event->event_id) {
        case MQTT_EVENT_CONNECTED: 
            ESP_LOGW(TAG, "MQTT_EVENT_CONNECTED");
            char sub_topic[50] = {0};
            sprintf(sub_topic, "d/%s/s/smarthiz/#", device_serial);
            esp_mqtt_client_subscribe(mqtt_client, sub_topic, 0);
            oxii_mqtt_event_set_bits(OXII_MQTT_EVT_CONNECTED_BIT);
            break;
         
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "MQTT_EVENT_DISCONNECTED");
            oxii_mqtt_event_clear_bits(OXII_MQTT_EVT_CONNECTED_BIT);
            break;

        case MQTT_EVENT_SUBSCRIBED:
            break;
            
        case MQTT_EVENT_PUBLISHED:
            break;
            
        case MQTT_EVENT_DATA:
            printf("TOPIC=%.*s\r\n", event->topic_len, event->topic);
            printf("DATA=%.*s\r\n", event->data_len, event->data);

            oxii_mqtt_topic_info_t topic_info = {0};
            if (oxii_parse_json_string_to_child_topic(event->topic, 
                                                      (size_t)event->topic_len,
                                                      &topic_info) == 0) {
                ESP_LOGW(TAG, "ID: %s; Func: %s", topic_info.device_id, topic_info.func_name);                
                if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_SWITCH) == 0) {
                    int d = oxii_parse_json_switch_data(event->data, (size_t)event->data_len);
                    if (d < - 1) {
                        break;
                    }
                    oxii_mqtt_event_set_bits( (d == 0) ?
                        OXII_MQTT_EVT_W_SWITCH_OFF_BIT : OXII_MQTT_EVT_W_SWITCH_ON_BIT);
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_MESH_CRONJOB_SET) == 0) {
                    oxii_cron_job_t new_job = {0}; 
                    if (oxii_parse_json_cron_job(event->data, &cron_job_list, &new_job)) {
                        oxii_cron_job_print_list(&cron_job_list);
                        oxii_mqtt_publish_confirm_cronjob(new_job.action, new_job.index, 1);
                    } else {
                        oxii_mqtt_publish_confirm_cronjob(new_job.action, new_job.index, 0);
                    }
                }
            }
            break;
            
        default:
            ESP_LOGW(TAG, "Other event id:%d", event->event_id);
            break;
    }
}

void oxii_mqtt_publish_switch_status(uint8_t status)
{
    char topic[60] = {0};
    char data[12] = {0};

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_SWITCH, topic);
    sprintf(data, "{\"d\":%d}", status);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), 0, 0);
}

void oxii_mqtt_publish_active_warranty(uint32_t mins)
{
    char topic[60] = {0};
    char data[50] = {0};
    uint16_t m = mins % 60;
    uint32_t h = mins / 60;

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_SWITCH, topic);
    sprintf(data,"{\"time\":\"%ld:%02d:00\",\"confirm\":\"%d\"}", h, m, 1);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), 0, 0);
}

void oxii_mqtt_publish_confirm_cronjob(uint8_t act, uint8_t idx, uint8_t status)
{
    char topic[60] = {0};
    char data[60] = {0};

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_MESH_CRONJOB_SET, topic);
    sprintf(data, "{\"d\":{\"action\":%d,\"index\":%d,\"status\":%d}}", act, idx, status);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), 0, 0);
}

static void oxii_mqtt_create_publish_topic(char* serial,
                                            uint8_t mqtt_id,
                                            char* topic, 
                                            char* topic_string)
{
	sprintf(topic_string,"d/%s/p/UP/%d/%s/smarthiz", serial, mqtt_id, topic);
}

void oxii_mqtt_manager_init(char *client_id)
{
    mqtt_event_group = xEventGroupCreate();
    mqtt_event_semaphore = xSemaphoreCreateMutex();

    strcpy(device_serial, client_id);
    oxii_cron_job_list_init(&cron_job_list);

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address = {
                .uri = "mqtts://" AWS_IOT_ENDPOINT,
                .port = AWS_IOT_PORT
            },
            .verification = {
                .certificate = (const char *)mqtt_eclipse_org_pem_start,
            }
        },
        .credentials = {
            .client_id = device_serial,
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

EventBits_t oxii_mqtt_event_get_bits(EventBits_t bits_to_get)
{
    EventBits_t bits = 0;
    if (mqtt_event_semaphore != NULL && mqtt_event_group != NULL) {
        if (xSemaphoreTake(mqtt_event_semaphore, portMAX_DELAY) == pdTRUE) {
            bits = xEventGroupGetBits(mqtt_event_group) & bits_to_get;
            xSemaphoreGive(mqtt_event_semaphore);
        }
    }
    
    return bits;
} 

void oxii_mqtt_event_set_bits(EventBits_t bits_to_set) 
{
    if (mqtt_event_semaphore != NULL && mqtt_event_group != NULL) {
        if (xSemaphoreTake(mqtt_event_semaphore, portMAX_DELAY) == pdTRUE) {
            xEventGroupSetBits(mqtt_event_group, bits_to_set);
            xSemaphoreGive(mqtt_event_semaphore);
        }
    }
}

void oxii_mqtt_event_clear_bits(EventBits_t bits_to_clear)
{
    if (mqtt_event_semaphore != NULL && mqtt_event_group != NULL) {
        if (xSemaphoreTake(mqtt_event_semaphore, portMAX_DELAY) == pdTRUE) {
            xEventGroupClearBits(mqtt_event_group, bits_to_clear);
            xSemaphoreGive(mqtt_event_semaphore);
        }
    }
}

EventGroupHandle_t oxii_mqtt_event_get_handle(void) 
{
    return mqtt_event_group;
}





