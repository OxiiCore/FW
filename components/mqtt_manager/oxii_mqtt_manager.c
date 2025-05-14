#include <string.h>
#include "esp_log.h"
#include "mqtt_client.h"
#include "cJSON.h"

#include "oxii_mqtt_manager.h"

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

typedef struct {
    char device_id[20];     // Serial number
    char cp_id[5];          // index
    char func_name[32];     // Function Name
} oxii_mqtt_topic_info_t;

static char device_serial[20];
static esp_mqtt_client_handle_t mqtt_client = NULL;

int oxii_mqtt_get_cp_topic_len(const char *topic, size_t topic_len, oxii_mqtt_topic_info_t *info);
int oxii_mqtt_json_d_field(const char *data, size_t len);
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
            if (oxii_mqtt_get_cp_topic_len(event->topic, (size_t)event->topic_len, &topic_info) == 0) {
                ESP_LOGW(TAG, "ID: %s; Func: %s", topic_info.device_id, topic_info.func_name);                
                if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_SWITCH) == 0) {
                    int d = oxii_mqtt_json_d_field(event->data, (size_t)event->data_len);
                    if (d < - 1) {
                        break;
                    }
                    oxii_mqtt_event_set_bits( (d == 0) ?
                        OXII_MQTT_EVT_W_SWITCH_OFF_BIT : OXII_MQTT_EVT_W_SWITCH_ON_BIT);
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


int oxii_mqtt_get_cp_topic_len(const char *topic, size_t topic_len, oxii_mqtt_topic_info_t *info)
{
    if (!topic || !info || topic_len == 0) return -1;

    memset(info, 0, sizeof(oxii_mqtt_topic_info_t));

    int part_index = 0;
    size_t start = 0;

    for (size_t i = 0; i <= topic_len; ++i) {
        if (i == topic_len || topic[i] == '/') {
            size_t len = i - start;

            const char *segment = &topic[start];

            switch (part_index) {
                case 1: // device_id
                    if (len < sizeof(info->device_id)) {
                        memcpy(info->device_id, segment, len);
                        info->device_id[len] = '\0';
                    }
                    break;
                case 4: // phải là "CP"
                    if (!(len == 2 && segment[0] == 'C' && segment[1] == 'P')) {
                        return -2; // Không phải CP, bỏ qua
                    }
                    break;
                case 5: // cp_id
                    if (len < sizeof(info->cp_id)) {
                        memcpy(info->cp_id, segment, len);
                        info->cp_id[len] = '\0';
                    }
                    break;
                case 6: // func_name
                    if (len < sizeof(info->func_name)) {
                        memcpy(info->func_name, segment, len);
                        info->func_name[len] = '\0';
                    }
                    break;
                default:
                    break;
            }

            part_index++;
            start = i + 1;
        }
    }

    // Kiểm tra các phần bắt buộc đã được gán
    if (info->device_id[0] == '\0' || info->cp_id[0] == '\0' || info->func_name[0] == '\0') {
        return -3; // Thiếu phần cần thiết
    }

    return 0;
}


int oxii_mqtt_json_d_field(const char *data, size_t len)
{
    int status = -1;

    if (!data || len == 0) {
        ESP_LOGW(TAG, "Dữ liệu JSON rỗng");
        return status;
    }

    char json_str[128] = {0};  // Buffer tạm có '\0'
    size_t copy_len = len < sizeof(json_str) - 1 ? len : sizeof(json_str) - 1;
    memcpy(json_str, data, copy_len);
    json_str[copy_len] = '\0';

    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ JSON parse failed");
        return status;
    }

    cJSON *d_value = cJSON_GetObjectItem(root, "d");
    if (cJSON_IsNumber(d_value)) {
        status = d_value->valueint;
    } else {
        ESP_LOGW(TAG, "⚠️ Không có 'd' hoặc không phải số");
    }

    cJSON_Delete(root);
    return status;
}