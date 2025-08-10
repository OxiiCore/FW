#include <string.h>
#include <time.h>
#include "esp_log.h"
#include "mqtt_client.h"
#include "cJSON.h"
#include "oxii_mqtt_manager.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_rtc_time.h"

static const char *TAG = "MQTT";

extern const uint8_t certificate_cert_start[]   asm("_binary_certificate_crt_start");
extern const uint8_t certificate_cert_end[]     asm("_binary_certificate_crt_end");
extern const uint8_t private_key_start[]        asm("_binary_private_key_start");
extern const uint8_t private_key_end[]          asm("_binary_private_key_end");
extern const uint8_t mqtt_eclipse_org_pem_start[]   asm("_binary_mqtt_eclipse_org_pem_start");
extern const uint8_t mqtt_eclipse_org_pem_end[]     asm("_binary_mqtt_eclipse_org_pem_end");

static char device_serial[20];
static esp_mqtt_client_handle_t mqtt_client = NULL;
static bool mqtt_connected = false;

// Dùng để bắn event cho loop khác
ESP_EVENT_DEFINE_BASE(OXII_MQTT_EVENTS);
static esp_event_loop_handle_t mqtt_event_loop;

static void oxii_mqtt_create_publish_topic(char* serial,
                                            uint8_t mqtt_id,
                                            char* topic, 
                                            char* topic_string,
                                            char *mqtt_version);
// Lấy các topic con từ string topic
static int oxii_parse_to_child_topic(const char *topic,
                                    size_t topic_len,
                                    oxii_mqtt_topic_info_t *info);
// Parse json data nhận được theo dạng {d : ...}
static int oxii_parse_json_switch_data(const char *data, size_t len);



static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;

    switch (event->event_id) {
        case MQTT_EVENT_CONNECTED: 
            mqtt_connected = true;
            char sub_topic[50] = {0};
            sprintf(sub_topic, "d/%s/s/smarthiz/#", device_serial);
            esp_mqtt_client_subscribe(mqtt_client, sub_topic, 0);
            esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_CONNECTED,
                                NULL, 0, portMAX_DELAY);
            break;
         
        case MQTT_EVENT_DISCONNECTED:
            mqtt_connected = false;
            esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_DISCONNECTED,
                                NULL, 0, portMAX_DELAY);
            break;

        case MQTT_EVENT_SUBSCRIBED:
            break;
            
        case MQTT_EVENT_PUBLISHED:
            break;
            
        case MQTT_EVENT_DATA: {
            ESP_LOGI("Nhận TOPIC","%.*s", event->topic_len, event->topic);
            ESP_LOGI("MQTT data", "%.*s", event->data_len, event->data);
            
            oxii_mqtt_topic_info_t topic_info = {0};
            int ret = oxii_parse_to_child_topic(event->topic, 
                                                (size_t)event->topic_len,
                                                &topic_info);
            if (ret == 1) {
                // Check ailve
                oxii_mqtt_publish_confirm_alive();
            } else if (ret == 0) {              
                if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_SWITCH) == 0) {
                    int8_t d = oxii_parse_json_switch_data(event->data, (size_t)event->data_len);
                    // if (d < - 1) break;
                    uint8_t data = 0;
                    if (topic_info.cp_id[0] == '2' && topic_info.cp_id[1] == '2') {
                        data = d;
                        ESP_LOGW(TAG, "-->> Dữ liệu nhận được: dn=0x%02X, data=0x%02X", d, data);
                        esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_SWITCH_CONTROL,
                                            &data, sizeof(data), portMAX_DELAY);
                    }
                    else {
                        data = ((topic_info.cp_id[0] - '0') << 4) | (d &0x0f);
                        ESP_LOGW(TAG, "-->> Dữ liệu nhận được: dg=0x%02X, data=0x%02X", d, data);
                        esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_SWITCH_CONTROL_ELEMENT,
                                            &data, sizeof(data), portMAX_DELAY);
                    }
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_SWITCH_LOCK_TOUCH) == 0) {
                    int8_t d = oxii_parse_json_switch_data(event->data, (size_t)event->data_len);
                    if (d < - 1) {
                        break;
                    }
                    esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_LOCK_TOUCH,
                                        &d, sizeof(d), portMAX_DELAY);
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_MESH_GET_LIST_NODE) == 0) {
                    esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_MESH_GET_LIST_NODE,
                                        NULL, 0, portMAX_DELAY);
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_OTA_UPDATE) == 0) {
                    // Đẩy nguyên chuỗi Json String ra bên ngoài xử lý (an toàn kích thước)
                    oxii_mqtt_event_data_t evt_payload = {0};
                    size_t copy_len = event->data_len;
                    if (copy_len >= sizeof(evt_payload.data)) copy_len = sizeof(evt_payload.data) - 1;
                    evt_payload.len = copy_len;
                    memcpy(evt_payload.data, event->data, copy_len);
                    evt_payload.data[copy_len] = '\0';
                    esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_OTA_UPDATE,
                                        &evt_payload, sizeof(evt_payload), portMAX_DELAY);
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_MESH_WIFI_WAKEUP) == 0) {
                    // Đẩy nguyên chuỗi Json String ra bên ngoài xử lý (an toàn kích thước)
                    oxii_mqtt_event_data_t evt_payload = {0};
                    size_t copy_len = event->data_len;
                    if (copy_len >= sizeof(evt_payload.data)) copy_len = sizeof(evt_payload.data) - 1;
                    evt_payload.len = copy_len;
                    memcpy(evt_payload.data, event->data, copy_len);
                    evt_payload.data[copy_len] = '\0';
                    esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_MESH_WIFI_WAKEUP,
                                        &evt_payload, sizeof(evt_payload), portMAX_DELAY);
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_MESH_INFO) == 0) {
                    // Đẩy nguyên chuỗi Json String ra bên ngoài xử lý (an toàn kích thước)
                    oxii_mqtt_event_data_t evt_payload = {0};
                    size_t copy_len = event->data_len;
                    if (copy_len >= sizeof(evt_payload.data)) copy_len = sizeof(evt_payload.data) - 1;
                    evt_payload.len = copy_len;
                    memcpy(evt_payload.data, event->data, copy_len);
                    evt_payload.data[copy_len] = '\0';
                    esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_MESH_INFO,
                                        &evt_payload, sizeof(evt_payload), portMAX_DELAY);
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_MESH_CONTROL) == 0) {
                    // Đẩy nguyên chuỗi Json String ra bên ngoài xử lý (an toàn kích thước)
                    oxii_mqtt_event_data_t evt_payload = {0};
                    size_t copy_len = event->data_len;
                    if (copy_len >= sizeof(evt_payload.data)) copy_len = sizeof(evt_payload.data) - 1;
                    evt_payload.len = copy_len;
                    memcpy(evt_payload.data, event->data, copy_len);
                    evt_payload.data[copy_len] = '\0';
                    esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_MESH_COMMAND_TID,
                                        &evt_payload, sizeof(evt_payload), portMAX_DELAY);
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_SAVE_IR_NON_AC) == 0) {
                    // Đẩy nguyên chuỗi Json String ra bên ngoài xử lý (an toàn kích thước)
                    oxii_mqtt_event_data_t evt_payload = {0};
                    size_t copy_len = event->data_len;
                    if (copy_len >= sizeof(evt_payload.data)) copy_len = sizeof(evt_payload.data) - 1;
                    evt_payload.len = copy_len;
                    memcpy(evt_payload.data, event->data, copy_len);
                    evt_payload.data[copy_len] = '\0';
                    esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_IR_SAVE_NON_AC,
                                        &evt_payload, sizeof(evt_payload), portMAX_DELAY);
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_SAVE_IR_AC) == 0) {
                    // Đẩy nguyên chuỗi Json String ra bên ngoài xử lý (an toàn kích thước)
                    oxii_mqtt_event_data_t evt_payload = {0};
                    size_t copy_len = event->data_len;
                    if (copy_len >= sizeof(evt_payload.data)) copy_len = sizeof(evt_payload.data) - 1;
                    evt_payload.len = copy_len;
                    memcpy(evt_payload.data, event->data, copy_len);
                    evt_payload.data[copy_len] = '\0';
                    esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_IR_SAVE_AC,
                                        &evt_payload, sizeof(evt_payload), portMAX_DELAY);
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_IR_SEND_NON_AC) == 0) {
                    // Đẩy nguyên chuỗi Json String ra bên ngoài xử lý (an toàn kích thước)
                    oxii_mqtt_event_data_t evt_payload = {0};
                    size_t copy_len = event->data_len;
                    if (copy_len >= sizeof(evt_payload.data)) copy_len = sizeof(evt_payload.data) - 1;
                    evt_payload.len = copy_len;
                    memcpy(evt_payload.data, event->data, copy_len);
                    evt_payload.data[copy_len] = '\0';
                    esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_IR_SEND_NON_AC,
                                        &evt_payload, sizeof(evt_payload), portMAX_DELAY);
                } else if (strcmp(topic_info.func_name, OXII_MQTT_TOPIC_IR_SEND_AC) == 0) {
                    // Đẩy nguyên chuỗi Json String ra bên ngoài xử lý (an toàn kích thước)
                    oxii_mqtt_event_data_t evt_payload = {0};
                    size_t copy_len = event->data_len;
                    if (copy_len >= sizeof(evt_payload.data)) copy_len = sizeof(evt_payload.data) - 1;
                    evt_payload.len = copy_len;
                    memcpy(evt_payload.data, event->data, copy_len);
                    evt_payload.data[copy_len] = '\0';
                    esp_event_post_to(mqtt_event_loop, OXII_MQTT_EVENTS, OXII_MQTT_EVT_IR_SEND_AC,
                                        &evt_payload, sizeof(evt_payload), portMAX_DELAY);
                }
            }
            break;
        }
        default:
            break;
    }
}

void oxii_mqtt_publish_mesh_confirm_tid(uint16_t addr, uint8_t tid, uint8_t confirm)
{
    char topic[65] = {0};
    char data[50] = {0};

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_MESH_CONTROL, topic, OXII_MQTT_VERSION_OXII);
    sprintf(data, "{\"d\":{\"tid\":%d,\"confirm\":%d,\"adr\":%d}}", tid, confirm, addr);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
    oxii_ble_mesh_send_data_to_mobile((uint8_t *)data, strlen(data));    
}

void oxii_mqtt_publish_mesh_confirm_group(uint16_t addr, uint16_t group, uint8_t confirm)
{
    char topic[65] = {0};
    char data[128] = {0};

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_MESH_INFO, topic, OXII_MQTT_VERSION_OXII);
    sprintf(data, "{\"d\":{\"group\":%d,\"status\":%d,\"adr\":%d},\"property\":\"bleMesh_configGroup\"}", group, confirm, addr);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
    oxii_ble_mesh_send_data_to_mobile((uint8_t *)data, strlen(data));    
    ESP_LOGI("Gửi lên MQTT DATA", "%s", data);
}

void oxii_mqtt_publish_mesh_confirm_connect_multi(uint16_t addr, uint16_t group, uint8_t confirm)
{
    char topic[65] = {0};
    char data[128] = {0};
    
    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_MESH_INFO, topic, OXII_MQTT_VERSION_OXII);
    sprintf(data, "{\"d\":{\"group\":%d,\"status\":%d,\"adr\":%d},\"property\":\"bleMesh_connectMulti\"}", group, confirm, addr);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
    oxii_ble_mesh_send_data_to_mobile((uint8_t *)data, strlen(data));    
    ESP_LOGI("Gửi lên MQTT DATA", "%s", data);
}

void oxii_mqtt_publish_mesh_switch_status(uint16_t addr, uint8_t onoff)
{
    char topic[65] = {0};
    char data[80] = {0};

    // Lấy timestamp đã đồng bộ SNTP
    time_t timestamp;
    // if (!oxii_rtc_time_get_timestamp(&timestamp)) {
    //     // SNTP chưa đồng bộ - sử dụng tick count trực tiếp (milliseconds từ boot)
    //     timestamp = pdTICKS_TO_MS(xTaskGetTickCount());
    //     // ESP_LOGW(TAG, "⚠️ SNTP chưa đồng bộ, sử dụng tick count: %lld ms từ boot", (long long)timestamp);
    // }

    timestamp = pdTICKS_TO_MS(xTaskGetTickCount());

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_MESH_CONTROL, topic, OXII_MQTT_VERSION_OXII);
    sprintf(data, "{\"d\":{\"tid\":1,\"cmd\":%d,\"adr\":%d,\"time\":%lld}}", onoff, addr, (long long)timestamp);
    
    if (mqtt_connected) {
        ESP_LOGI("Gửi lên MQTT", "%s", data);
        esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    char address_str[15] = {0};                 
    sprintf(address_str, "Addr: %d", addr);
    oxii_common_print_button_state(onoff, address_str);    
    
}

void oxii_mqtt_publish_switch_status(uint8_t id, uint8_t status)
{
    char topic[65] = {0};
    char data[12] = {0};

    oxii_mqtt_create_publish_topic(device_serial, id, OXII_MQTT_TOPIC_SWITCH, topic, OXII_MQTT_VERSION_SMARTHIZ);
    sprintf(data, "{\"d\":%d}", status);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_ap_info(char *ssid, char *mac, char *ip)
{
    char topic[65] = {0};
    char data[100] = {0};

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_WIFI_INFO, topic, OXII_MQTT_VERSION_SMARTHIZ);
    sprintf(data, "{\"d\":{\"SSID\":\"%s\",\"MAC\":\"%s\",\"IP\":\"%s\"}}",
                    ssid, mac, ip);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_device_info(char *sn, char *hw_version, 
                                    char *common_version, char *fw_version, 
                                    char *mcu_version, char *mcu2_version)
{
    char topic[65] = {0};
    char data[150] = {0};

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_DEVICE_INFO, topic, OXII_MQTT_VERSION_SMARTHIZ);
    sprintf(data, "{\"d\":{\"seriNumber\":\"%s\",\"hardwareVerOfFirm\":\"%s\",\"commonVer\""
                  ":\"%s\",\"firmwareVersion\":\"%s\",\"mcuFirmVer\":\"%s\","
                   "\"mcu2Firmver\":\"%s\"}}", sn, hw_version, common_version, fw_version, mcu_version, mcu2_version);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_rssi(int8_t value)
{
    char topic[65] = {0};
    char data[20] = {0};

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_RSSI, topic, OXII_MQTT_VERSION_SMARTHIZ);
    sprintf(data, "{\"d\":%d}", value);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_confirm_alive(void)
{
    char topic[65] = {0};
    char data[20] = "{\"d\":1}";

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_CHECK_ALIVE, topic, OXII_MQTT_VERSION_SMARTHIZ);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_switch_lock(uint8_t status)
{
    char topic[65] = {0};
    char data[12] = {0};

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_SWITCH_LOCK_TOUCH, topic, OXII_MQTT_VERSION_SMARTHIZ);
    sprintf(data, "{\"d\":%d}", status);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_active_warranty(uint32_t mins)
{
    char topic[65] = {0};
    char data[50] = {0};
    uint16_t m = mins % 60;
    uint32_t h = mins / 60;

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_SWITCH, topic, OXII_MQTT_VERSION_SMARTHIZ);
    sprintf(data,"{\"time\":\"%ld:%02d:00\",\"confirm\":\"%d\"}", h, m, 1);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

// [ danh sách địa chỉ unicast các node của mạng], [ danh sách TTL], [danh sách RSSI], [danh sách role]
// [gateway,,] [....], [....], "state": [1-gateway, 2-sub, 3-node]
void oxii_mqtt_publish_mesh_list_node_info(char *net_key, char *app_key, time_t time_stamp, 
                                         uint8_t num_of_node, char *list_node)
{
    char data[500] = {0};
    char topic[65] = {0};

    sprintf(data, "{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"time\":%lld,\"total\":%d,\"info\":%s}}",
                    net_key, app_key, time_stamp, num_of_node, list_node);
    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_MESH_LIST_NODE_INFO, topic, OXII_MQTT_VERSION_OXII);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_mesh_tid_msg(char *net_key, char *app_key, uint8_t tid,
                                    int32_t value, uint16_t addr)
{
    char data[150] = {0};
    char topic[65] = {0};

    sprintf(data, "{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"tid\":%d,\"val\":%ld,\"node\":%d}}",
                    net_key, app_key, tid, value, addr);
    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_MESH_CONTROL, topic, OXII_MQTT_VERSION_SMARTHIZ);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_state_update_firmware(char *data_send)
{
    char topic[65] = {0};
    char data[150] = {0};

    sprintf(data, "{\"d\":%s}", data_send);
    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_PROGRESS_UPDATE_FW, topic, OXII_MQTT_VERSION_SMARTHIZ);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_version_firmware(uint16_t hardver, uint16_t commonVer, uint16_t firmver, uint16_t mcuFirmver, uint16_t mcu2Firmver)
{
    char topic[65] = {0};
    char data[250] = {0};

    sprintf((char*)data,"{\"d\":{\"seriNumber\":\"%s\",\"hardwareVerOfFirm\":\"%d\",\"commonVer\":\"%d\",\"firmwareVersion\":\"%d\",\"mcuFirmVer\":\"%d\",\"mcu2Firmver\":\"%d\"}}",
            device_serial, hardver, commonVer, firmver, mcuFirmver, mcu2Firmver);

    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_VERSION_FW, topic, OXII_MQTT_VERSION_SMARTHIZ);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_model(uint8_t localId, uint8_t model)
{
    char topic[65] = {0};
    char data[150] = {0};

    sprintf(data, "{\"d\":%d}", model);
    oxii_mqtt_create_publish_topic(device_serial, localId, OXII_MQTT_TOPIC_UPDATE_MODEL, topic, OXII_MQTT_VERSION_SMARTHIZ);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_ir_ac_result(const oxii_ir_ac_cmd_t *cmd)
{
    if (!cmd) return;
    char topic[65] = {0};
    char data[200] = {0};
    // Đẩy về topic smarthiz/IRhvac để app theo dõi
    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_IR_SEND_AC, topic, OXII_MQTT_VERSION_SMARTHIZ);
    snprintf(data, sizeof(data),
             "{\"d\":{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%s\",\"FanSpeed\":\"%s\",\"SwingH\":\"%s\",\"SwingV\":\"%s\"}}",
             cmd->vendor, cmd->power, cmd->mode, cmd->temp, cmd->fan_speed, cmd->swing_h, cmd->swing_v);
    // in topic
    ESP_LOGI("Gửi lên MQTT DATA", "%s", topic);
    // in data
    ESP_LOGI("Gửi lên MQTT DATA", "%s", data);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_ir_non_ac_result(const char *protocol, uint32_t code, uint8_t bits)
{
    if (!protocol) return;
    char topic[65] = {0};
    char data[200] = {0};
    // Đẩy về topic smarthiz/IRsend
    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_IR_SEND_NON_AC, topic, OXII_MQTT_VERSION_SMARTHIZ);
    snprintf(data, sizeof(data),
             "{\"d\":{\"Protocol\":\"%s\",\"Data\":\"0x%08lX\",\"Bits\":\"%u\"}}",
             protocol, (unsigned long)code, bits);
    // in topic
    ESP_LOGI("Gửi lên MQTT DATA", "%s", topic);
    // in data
    ESP_LOGI("Gửi lên MQTT DATA", "%s", data);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_ir_save_ac_confirm(const char *vendor, const char *model_name, uint8_t status)
{
    char topic[65] = {0};
    char data[200] = {0};
    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_SAVE_IR_AC, topic, OXII_MQTT_VERSION_SMARTHIZ);
    snprintf(data, sizeof(data),
             "{\"d\":{\"Model\":\"%s\",\"Vendor\":\"%s\",\"Status\":%u}}",
             model_name ? model_name : "", vendor ? vendor : "", (unsigned)status);
    // in topic
    ESP_LOGI("Gửi lên MQTT DATA", "%s", topic);
    // in data
    ESP_LOGI("Gửi lên MQTT DATA", "%s", data);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_ir_save_non_ac_confirm(const char *model_name, const char *protocol, uint8_t status)
{
    char topic[65] = {0};
    char data[220] = {0};
    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_SAVE_IR_NON_AC, topic, OXII_MQTT_VERSION_SMARTHIZ);
    snprintf(data, sizeof(data),
             "{\"d\":{\"Model\":\"%s\",\"Protocol\":\"%s\",\"Status\":%u}}",
             model_name ? model_name : "", protocol ? protocol : "", (unsigned)status);
    // log
    ESP_LOGI("Gửi lên MQTT DATA", "%s", topic);
    ESP_LOGI("Gửi lên MQTT DATA", "%s", data);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_mesh_confirm_role(char *net_key, char *app_key, uint16_t addr, uint8_t role)
{
    char data[150] = {0};
    char topic[65] = {0};

    sprintf(data, "{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"adr_gateway\":%d,\"state_gateway\":%d}}",
                    net_key, app_key, addr, role);
    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_MESH_CONFIRM_ROLE, topic, OXII_MQTT_VERSION_SMARTHIZ);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_publish_mesh_confirm_provision_state(char *net_key, char *app_key, bool state)
{
    char data[150] = {0};
    char topic[65] = {0};

    sprintf(data, "{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"provisioning\":%d}}",
                    net_key, app_key, state);
    oxii_mqtt_create_publish_topic(device_serial, 1, OXII_MQTT_TOPIC_MESH_CONFIRM_PROV, topic, OXII_MQTT_VERSION_SMARTHIZ);
    esp_mqtt_client_publish(mqtt_client, topic, data, strlen(data), OXII_MQTT_QoS, 0);
}

void oxii_mqtt_manager_init(char *client_id, esp_event_loop_handle_t evt_loop)
{
    strcpy(device_serial, client_id);
    mqtt_event_loop = evt_loop;

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address = {
                .uri = AWS_IOT_ENDPOINT,
            },
            .verification = {
                .certificate = (const char *)mqtt_eclipse_org_pem_start,
            }
        },
        .credentials = {
            .client_id = device_serial,
            .authentication = {
                .certificate = (const char *)certificate_cert_start,
                .key = (const char *)private_key_start,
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

static void oxii_mqtt_create_publish_topic(char *serial,
                                            uint8_t mqtt_id,
                                            char *topic, 
                                            char *topic_string,
                                            char *mqtt_version)
{
	sprintf(topic_string,"d/%s/p/UP/%d/%s/%s", serial, mqtt_id, topic, mqtt_version);
}


static int oxii_parse_json_switch_data(const char *data, size_t len)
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

static int oxii_parse_to_child_topic(const char *topic,
                                    size_t topic_len,
                                    oxii_mqtt_topic_info_t *info)
{
    if (!topic || !info || topic_len == 0) return -1;

    memset(info, 0, sizeof(oxii_mqtt_topic_info_t));

    int part_index = 0;
    size_t start = 0;
    bool is_short_format = false;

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
                case 4: // Có thể là "CP"/"CC" hoặc func_name (trong format ngắn)
                    if (len == 2 && segment[0] == 'C') {
                        if (segment[1] == 'C') {
                            return 1; // Return ngay nếu là CC
                        }
                        if (segment[1] == 'P') {
                            // Format dài: d/device_id/.../CP/cp_id/func_name
                            break;
                        }
                    }
                    // Format ngắn: d/device_id/s/version/func_name
                    if (len < sizeof(info->func_name)) {
                        memcpy(info->func_name, segment, len);
                        info->func_name[len] = '\0';
                        is_short_format = true;
                    }
                    break;
                case 5: // cp_id (chỉ trong format dài) hoặc func_name (trong format ngắn)
                    if (is_short_format) {
                        // Đã xử lý func_name ở case 4
                        break;
                    }
                    if (len < sizeof(info->cp_id)) {
                        memcpy(info->cp_id, segment, len);
                        info->cp_id[len] = '\0';
                    }
                    break;
                case 6: // func_name (chỉ trong format dài)
                    if (is_short_format) {
                        break;
                    }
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
    if (info->device_id[0] == '\0' || info->func_name[0] == '\0') {
        return -3; // Thiếu phần cần thiết
    }

    // Trong format ngắn, cp_id có thể rỗng
    if (!is_short_format && info->cp_id[0] == '\0') {
        return -3; // Thiếu cp_id trong format dài
    }

    return 0;
}

bool oxii_ir_non_ac_data_parse(const char *json_str, oxii_ir_non_ac_data_t *ir_data)
{
    if (!json_str || !ir_data) {
        ESP_LOGE(TAG, "❌ Tham số đầu vào null");
        return false;
    }
    
    // Clear struct
    memset(ir_data, 0, sizeof(oxii_ir_non_ac_data_t));
    
    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ Parse JSON root thất bại");
        return false;
    }
    
    // Lấy object "d" 
    cJSON *d_obj = cJSON_GetObjectItem(root, "d");
    if (!cJSON_IsObject(d_obj)) {
        ESP_LOGE(TAG, "❌ Không tìm thấy object 'd'");
        cJSON_Delete(root);
        return false;
    }
    
    // Parse Protocol
    cJSON *protocol = cJSON_GetObjectItem(d_obj, "Protocol");
    if (cJSON_IsString(protocol) && protocol->valuestring) {
        strncpy(ir_data->protocol, protocol->valuestring, 
                sizeof(ir_data->protocol) - 1);
    }
    
    // Parse Bits
    cJSON *bits = cJSON_GetObjectItem(d_obj, "Bits");
    if (cJSON_IsNumber(bits)) {
        ir_data->bits = (uint8_t)bits->valueint;
    }
    
    // Parse Data
    cJSON *data = cJSON_GetObjectItem(d_obj, "Data");
    if (cJSON_IsString(data) && data->valuestring) {
        strncpy(ir_data->data, data->valuestring, 
                sizeof(ir_data->data) - 1);
    }
    
    // Parse Repeat
    cJSON *repeat = cJSON_GetObjectItem(d_obj, "Repeat");
    if (cJSON_IsNumber(repeat)) {
        ir_data->repeat = (uint8_t)repeat->valueint;
    }
    
    // Parse Status
    cJSON *status = cJSON_GetObjectItem(d_obj, "Status");
    if (cJSON_IsNumber(status)) {
        ir_data->status = (uint8_t)status->valueint;
    }
    
    // Parse ModelName
    cJSON *model_name = cJSON_GetObjectItem(d_obj, "ModelName");
    if (cJSON_IsString(model_name) && model_name->valuestring) {
        strncpy(ir_data->model_name, model_name->valuestring, 
                sizeof(ir_data->model_name) - 1);
    }
    
    cJSON_Delete(root);
    
    ESP_LOGI(TAG, "✅ Parse IR data thành công:");
    ESP_LOGI(TAG, "   Protocol: %s", ir_data->protocol);
    ESP_LOGI(TAG, "   Bits: %d", ir_data->bits);
    ESP_LOGI(TAG, "   Data: %.100s%s", ir_data->data, 
             strlen(ir_data->data) > 100 ? "..." : "");
    ESP_LOGI(TAG, "   Repeat: %d", ir_data->repeat);
    ESP_LOGI(TAG, "   Status: %d", ir_data->status);
    ESP_LOGI(TAG, "   Model: %s", ir_data->model_name);
    
    return true;
}

bool oxii_ir_non_ac_cmd_parse(const char *json_str, oxii_ir_non_ac_cmd_t *ir_cmd)
{
    if (!json_str || !ir_cmd) {
        ESP_LOGE(TAG, "❌ Tham số đầu vào null");
        return false;
    }
    
    // Clear struct 
    memset(ir_cmd, 0, sizeof(oxii_ir_non_ac_cmd_t));
    
    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ Parse JSON root thất bại");
        return false;
    }
    
    // Lấy object "d"
    cJSON *d_obj = cJSON_GetObjectItem(root, "d");
    if (!cJSON_IsObject(d_obj)) {
        ESP_LOGE(TAG, "❌ Không tìm thấy object 'd'");
        cJSON_Delete(root);
        return false;
    }
    
    // Parse Protocol
    cJSON *protocol = cJSON_GetObjectItem(d_obj, "Protocol");
    if (cJSON_IsString(protocol) && protocol->valuestring) {
        strncpy(ir_cmd->protocol, protocol->valuestring, 
                sizeof(ir_cmd->protocol) - 1);
    }
    
    // Parse Data (hex string -> uint32_t)
    cJSON *data = cJSON_GetObjectItem(d_obj, "Data");
    if (cJSON_IsString(data) && data->valuestring) {
        // Convert hex string to uint32_t
        if (strncmp(data->valuestring, "0x", 2) == 0 || 
            strncmp(data->valuestring, "0X", 2) == 0) {
            ir_cmd->data = (uint32_t)strtoul(data->valuestring, NULL, 16);
        } else {
            ir_cmd->data = (uint32_t)strtoul(data->valuestring, NULL, 10);
        }
    }
    
    // Parse Bits
    cJSON *bits = cJSON_GetObjectItem(d_obj, "Bits");
    if (cJSON_IsNumber(bits)) {
        ir_cmd->bits = (uint8_t)bits->valueint;
    }
    
    // Parse Repeat
    cJSON *repeat = cJSON_GetObjectItem(d_obj, "Repeat");
    if (cJSON_IsNumber(repeat)) {
        ir_cmd->repeat = (uint8_t)repeat->valueint;
    }
    
    cJSON_Delete(root);
    
    ESP_LOGI(TAG, "✅ Parse IR command thành công:");
    ESP_LOGI(TAG, "   Protocol: %s", ir_cmd->protocol);
    ESP_LOGI(TAG, "   Data: 0x%08lX", (unsigned long)ir_cmd->data);
    ESP_LOGI(TAG, "   Bits: %d", ir_cmd->bits);
    ESP_LOGI(TAG, "   Repeat: %d", ir_cmd->repeat);
    
    return true;
}

// MQTT data: {"d":{"Vendor":"DAIKIN128","Status":1,"ModelName":"DAIKIN"}}
bool oxii_ir_ac_data_parse(const char *json_str, oxii_ir_ac_data_t *ir_data)
{
    if (!json_str || !ir_data) {
        ESP_LOGE(TAG, "❌ Tham số đầu vào null");
        return false;
    }
    
    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ Parse JSON root thất bại");
        return false;
    }

    cJSON *d_obj = cJSON_GetObjectItem(root, "d");
    if (!cJSON_IsObject(d_obj)) {
        ESP_LOGE(TAG, "❌ Không tìm thấy object 'd'");
        cJSON_Delete(root);
        return false;
    }

    cJSON *vendor = cJSON_GetObjectItem(d_obj, "Vendor");
    if (cJSON_IsString(vendor) && vendor->valuestring) {
        strncpy(ir_data->vendor, vendor->valuestring, sizeof(ir_data->vendor) - 1);
    }
    
    cJSON *model_name = cJSON_GetObjectItem(d_obj, "ModelName");
    if (cJSON_IsString(model_name) && model_name->valuestring) {
        strncpy(ir_data->model_name, model_name->valuestring, sizeof(ir_data->model_name) - 1);
    }

    cJSON *status = cJSON_GetObjectItem(d_obj, "Status");
    if (cJSON_IsNumber(status)) {
        ir_data->status = (uint8_t)status->valueint;
    }

    cJSON_Delete(root); 

    ESP_LOGI(TAG, "✅ Parse IR AC data thành công:");
    ESP_LOGI(TAG, "   Vendor: %s", ir_data->vendor);
    ESP_LOGI(TAG, "   Model: %s", ir_data->model_name);
    ESP_LOGI(TAG, "   Status: %d", ir_data->status);
    
    return true;
}

// MQTT data: {"d":{"Vendor":"DAIKIN","Power":"On","Mode":"Cool","Temp":"24","FanSpeed":"Medium","SwingH":"Off","SwingV":"Off"}}
bool oxii_ir_ac_cmd_parse(const char *json_str, oxii_ir_ac_cmd_t *ir_cmd)
{
    if (!json_str || !ir_cmd) {
        ESP_LOGE(TAG, "❌ Tham số đầu vào null");
        return false;
    }
    
    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "❌ Parse JSON root thất bại");
        return false;
    }

    cJSON *d_obj = cJSON_GetObjectItem(root, "d");

    cJSON *vendor = cJSON_GetObjectItem(d_obj, "Vendor");
    if (cJSON_IsString(vendor) && vendor->valuestring) {
        strncpy(ir_cmd->vendor, vendor->valuestring, sizeof(ir_cmd->vendor) - 1);
    }

    cJSON *power = cJSON_GetObjectItem(d_obj, "Power");
    if (cJSON_IsString(power) && power->valuestring) {
        strncpy(ir_cmd->power, power->valuestring, sizeof(ir_cmd->power) - 1);
    }

    cJSON *mode = cJSON_GetObjectItem(d_obj, "Mode");
    if (cJSON_IsString(mode) && mode->valuestring) {    
        strncpy(ir_cmd->mode, mode->valuestring, sizeof(ir_cmd->mode) - 1);
    }

    cJSON *temp = cJSON_GetObjectItem(d_obj, "Temp");
    if (cJSON_IsString(temp) && temp->valuestring) {
        strncpy(ir_cmd->temp, temp->valuestring, sizeof(ir_cmd->temp) - 1);
    }

    cJSON *fan_speed = cJSON_GetObjectItem(d_obj, "FanSpeed");
    if (cJSON_IsString(fan_speed) && fan_speed->valuestring) {
        strncpy(ir_cmd->fan_speed, fan_speed->valuestring, sizeof(ir_cmd->fan_speed) - 1);
    }

    cJSON *swing_h = cJSON_GetObjectItem(d_obj, "SwingH");
    if (cJSON_IsString(swing_h) && swing_h->valuestring) {
        strncpy(ir_cmd->swing_h, swing_h->valuestring, sizeof(ir_cmd->swing_h) - 1);
    }

    cJSON *swing_v = cJSON_GetObjectItem(d_obj, "SwingV");
    if (cJSON_IsString(swing_v) && swing_v->valuestring) {
        strncpy(ir_cmd->swing_v, swing_v->valuestring, sizeof(ir_cmd->swing_v) - 1);
    }

    cJSON_Delete(root);

    ESP_LOGI(TAG, "✅ Parse IR AC command thành công:");
    ESP_LOGI(TAG, "   Vendor: %s", ir_cmd->vendor);
    ESP_LOGI(TAG, "   Power: %s", ir_cmd->power);
    ESP_LOGI(TAG, "   Mode: %s", ir_cmd->mode);
    ESP_LOGI(TAG, "   Temp: %s", ir_cmd->temp);
    ESP_LOGI(TAG, "   Fan Speed: %s", ir_cmd->fan_speed);
    ESP_LOGI(TAG, "   Swing H: %s", ir_cmd->swing_h);
    ESP_LOGI(TAG, "   Swing V: %s", ir_cmd->swing_v);

    return true;
}




