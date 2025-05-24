#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "oxii_app_gateway.h"
#include "oxii_database.h"
#include "oxii_radio_event.h"
#include "oxii_wifi_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_common.h"
#include "oxii_mqtt_manager.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_version.h"
#include "oxii_button_led.h"



static const char *TAG = "APP_GATEWAY";

#define JITTER_PERCENT              10       // ±10%
#define TIME_TO_CHECK_ALIVE         50000    // 50s
#define MAX_DEVICE_ON_BLE_MESH      21       

static void app_node_init_wifi_mqtt(void);
static void update_list_node_to_mqtt(void);
static void publish_init_data(void);
static void operation_interval_timer_process(void);
static void operation_timer_callback(TimerHandle_t x_timer);
static void oxii_mqtt_event_loop_handler(void* handler_args,
                                            esp_event_base_t base,
                                            int32_t event_id,
                                            void* event_data);
static TimerHandle_t operation_timer = NULL;
static bool is_mqtt_connected, is_publish_data_init;
static bool is_timer_done;
static oxii_device_info_t *device_info = NULL;
static oxii_mesh_node_prov_t node_prov;
static oxii_ble_node_info_t gateway[MAX_DEVICE_ON_BLE_MESH];
static QueueHandle_t mesh_msg_queue;
static oxii_database_node_of_gateway_t list_node;   
static char net_key[35] = {0}; 
static char app_key[35] = {0};
static time_t time_now;

static int8_t check_mesh_node_exist(uint16_t addr, uint8_t role_of_node) 
{
    for (uint8_t idx = 0; idx < list_node.num_of_node; idx++) {
        if (addr == list_node.addr[idx]) {
            // Cập nhập luôn role của node lại
            if (list_node.role[idx] != role_of_node) {
                list_node.role[idx] = role_of_node;
                oxii_database_write_mesh_node_list(list_node);
            }
            return idx;
        }
    }
    return -1;
}

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Chỉ có Gateway được kết nối wifi
void oxii_app_gateway_task(void *args)
{
    oxii_button_command_t button_cmd = {0};
    device_info = (oxii_device_info_t*)args;

    // Tạo Queue để nhận dữ liệu từ BLE mesh
    mesh_msg_queue = xQueueCreate(10, sizeof(oxii_ble_node_info_t));
    oxii_ble_mesh_queue_init(mesh_msg_queue);

    node_prov = oxii_database_read_mesh_node_prov();
    list_node = oxii_database_read_mesh_node_list();
    // Khởi tạo giá trị danh sách gateway, node đầu tiên là gateway
    gateway[0].is_alive = true;
    gateway[0].addr = node_prov.addr;
    gateway[0].role = OXII_BLE_MESH_ROLE_GATEWAY;
    printf("Số lượng node con===============\r\n");
    for (uint8_t i = 0; i < list_node.num_of_node; i++) {
        gateway[i+1].addr = list_node.addr[i];
        gateway[i+1].role = list_node.role[i];
        printf("Addr: %d - %s\r\n", list_node.addr[i], list_node.role[i] == 2 ? "Sub-Gateway" : "Vệ tinh");
    }
    printf("===============================\r\n");

    oxii_common_hex_to_str(node_prov.net_key, sizeof(node_prov.net_key), net_key);
    oxii_common_hex_to_str(node_prov.app_key, sizeof(node_prov.app_key), app_key);

    app_node_init_wifi_mqtt();

    // Tạo 1 timer để gửi alive (đối với Node - 30s +- 10%)
    // Hoặc kiểm tra alive (đối với gateway - 50s +- 10%)
    float jitter_factor = oxii_common_get_precise_jitter(JITTER_PERCENT);
    operation_timer = xTimerCreate(
        "Time operation timer",                 
        pdMS_TO_TICKS(TIME_TO_CHECK_ALIVE * jitter_factor),        
        pdTRUE,                 
        (void *)2,               
        operation_timer_callback
    );
    xTimerStart(operation_timer, 0);
    oxii_ble_node_info_t node_msg;

    while (1)
    {
        button_cmd = oxii_button_led_get_command();
        if (button_cmd.action == OXII_BUTTON_ACTION_SWITCH) {
            oxii_mqtt_publish_switch_status(button_cmd.button_id, button_cmd.button_state);
        } else if (button_cmd.action == OXII_BUTTON_ACTION_HARD_RESET) {
            ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
            oxii_database_reset_default();
            oxii_database_write_is_hard_rst(OXII_HARD_RST_ACTIVE);
            oxii_database_erase_mesh_core();
            vTaskDelay(200 / portTICK_PERIOD_MS);
            esp_restart();
        }
        

        if (is_timer_done) {
            is_timer_done = false;
            operation_interval_timer_process();
        }

        if (xQueueReceive(mesh_msg_queue, &node_msg, 0)) {
            printf("BLE Mesh: %d, RSSI: %d, TTL: %d, OpCode: %ld\r\n", node_msg.addr, node_msg.rssi, node_msg.ttl, node_msg.opcode);
            for (size_t i = 0; i < node_msg.length; i++) {
                printf("0x%02x ", node_msg.data[i]);
            }
            printf("\r\n");

            if (node_msg.opcode == OXII_MESH_MODEL_OP_DATA_RAW) {
                uint8_t tid = node_msg.data[0];
                switch (tid) {
                
                    case TID_SYSTEM_ALIVE: {
                        uint8_t role_of_node = node_msg.data[2];
                        int8_t is_exist = check_mesh_node_exist(node_msg.addr, role_of_node);
                        if (is_exist == -1 && list_node.num_of_node < MAX_DEVICE_ON_BLE_MESH) {
                            // Thêm vào danh sách vào lưu lại
                            list_node.addr[list_node.num_of_node] = node_msg.addr;
                            list_node.role[list_node.num_of_node] = role_of_node;
                            list_node.num_of_node++;
                            
                            gateway[list_node.num_of_node].is_alive = true;
                            gateway[list_node.num_of_node].addr = node_msg.addr;
                            gateway[list_node.num_of_node].role = role_of_node;
                            gateway[list_node.num_of_node].rssi = node_msg.rssi;
                            gateway[list_node.num_of_node].ttl = node_msg.ttl;
                            gateway[list_node.num_of_node].last_alive_time = xTaskGetTickCount() * portTICK_PERIOD_MS;
                            oxii_database_write_mesh_node_list(list_node);
                            update_list_node_to_mqtt();
                            ESP_LOGW(TAG, "Node chưa tồn tại, thêm mới: %d", node_msg.addr);
                        } else {
                            gateway[is_exist].is_alive = true;
                            gateway[is_exist].rssi = node_msg.rssi;
                            gateway[is_exist].ttl = node_msg.ttl;
                            gateway[is_exist].last_alive_time = xTaskGetTickCount() * portTICK_PERIOD_MS;
                            ESP_LOGW(TAG, "Node đã tồn tại %d", node_msg.addr);
                        }
                        
                        break;
                    }
                    case TID_SYSTEM_GET_TIMESTAMP: {
                        if (oxii_rtc_time_get_timestamp(&time_now)) {
                            oxii_mesh_system_cmd_set_timestamp(node_msg.addr, (uint32_t)time_now);
                        }
                        break;
                    }
                    case TID_SYSTEM_SET_TIMESTAMP: {
                        time_now = (node_msg.data[2] << 24) + (node_msg.data[3] << 16) +
                                    (node_msg.data[4] << 8) + node_msg.data[4];
                        oxii_rtc_time_set_timestamp(time_now);
                        oxii_rtc_time_get_current();
                        break;
                    }
                    default:
                        break;
                }
            }
        }

        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
}

// Mỗi 40 +-10% sẽ gọi 1 lần
static void operation_timer_callback(TimerHandle_t x_timer)
{
    is_timer_done = true;
}

static void operation_interval_timer_process(void)
{
    // Kiểm tra timestamp của tất cả các node
    // Bắt đầu từ Node = 1, vì node 0 là Gateway
    uint32_t current_time = xTaskGetTickCount() * portTICK_PERIOD_MS;

    for (uint8_t i = 1; i < list_node.num_of_node + 1; i++) {
        uint32_t elapsed = current_time - gateway[i].last_alive_time;
        if (elapsed > 40 && gateway[i].is_alive) {
            gateway[i].is_alive = false;
            ESP_LOGW(TAG, "Node %d không hoạt động", gateway[i].addr);
        } else if (elapsed <= 40 && !gateway[i].is_alive) {
            gateway[i].is_alive = true;
            ESP_LOGW(TAG, "Node %d hoạt động", gateway[i].addr);
        }
    }
}

static void oxii_mqtt_event_loop_handler(void* handler_args,
                                         esp_event_base_t base,
                                         int32_t event_id, 
                                         void* event_data)
{
    switch (event_id)
    {
        case OXII_MQTT_EVT_CONNECTED: {
            if (!is_publish_data_init) {
                publish_init_data();
                is_publish_data_init = true;
                vTaskDelay(2000/portTICK_PERIOD_MS);
                update_list_node_to_mqtt();
            }
            is_mqtt_connected = true;
            
            break;
        }

        case OXII_MQTT_EVT_DISCONNECTED:
            is_mqtt_connected = false;
            break;

        case OXII_MQTT_EVT_SWITCH_CONTROL: {
            uint8_t value = *((uint8_t *)event_data);
            oxii_button_led_set_state(1, value);
            oxii_mqtt_publish_switch_status(1, value);
            break;
        }

        case OXII_MQTT_EVT_SWITCH_TOUCH: {
            uint8_t value = *((uint8_t *)event_data);
            oxii_button_led_lock((bool)value);
            oxii_mqtt_publish_switch_lock(value);
            break;
        }

        case OXII_MQTT_EVT_MESH_GET_LIST_NODE:
            update_list_node_to_mqtt();
            break;

        case OXII_MQTT_EVT_SWITCH_WAKEUP:
            break;

        case OXII_MQTT_EVT_WIFI_REPEATER:
            break;

        default:
            break;
    }
}




static void publish_init_data(void)
{
    // Gửi thông tin wifi
    oxii_wifi_ap_info_t ap_info = {0};
    ap_info = oxii_wifi_manager_get_info_ap();
    oxii_mqtt_publish_ap_info(ap_info.ssid, ap_info.mac, ap_info.ip);
    oxii_mqtt_publish_rssi(ap_info.rssi);
    // oxii_mqtt_publish_device_info(device_info->serial_number, device_info->hw_version, 
    //                                 device_info->common_version, device_info->fw_version, 
    //                                 device_info->mcu_version, device_info->mcu2_version);
    oxii_mqtt_publish_mesh_confirm_provision_state(net_key, app_key, true);
    oxii_mqtt_publish_mesh_confirm_role(net_key, app_key, gateway[0].addr, gateway[0].role);
    // Cập nhập alive lên BE
    // oxii_mqtt_publish_mesh_tid_msg(net_key, app_key, TID_UP_CHECK_ALIVE,
    //                                 1, node_prov.addr);
}

static void update_list_node_to_mqtt(void)
{
    char *json = oxii_ble_node_info_to_json_string(gateway, list_node.num_of_node+1);
    time_t now;

    oxii_rtc_time_get_timestamp(&now);
    oxii_mqtt_publish_mesh_list_node_info(net_key, app_key, now, list_node.num_of_node+1, json);
    free(json);
}

static void app_node_init_wifi_mqtt(void)
{
    esp_event_loop_handle_t shared_loop = NULL;
        // Tạo loop để quản lý sự kiện từ MQTT broker
        esp_event_loop_args_t loop_args = {
            .queue_size = 10,
            .task_name = "mqtt_event_loop",
            .task_priority = uxTaskPriorityGet(NULL),
            .task_stack_size = 4*1024,
            .task_core_id = 1
        };
        esp_event_loop_create(&loop_args, &shared_loop);
        esp_event_handler_register_with(shared_loop, OXII_MQTT_EVENTS,
                                        ESP_EVENT_ANY_ID,
                                        oxii_mqtt_event_loop_handler, NULL);
    oxii_wifi_manager_init();
    EventBits_t ux_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_STARTED_BIT, 
                                                    pdFALSE,
                                                    pdTRUE,
                                                    pdMS_TO_TICKS(3000));
    if (ux_bit & OXII_RADIO_EVT_WIFI_STARTED_BIT) {
        esp_wifi_connect();
        ux_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_GOT_IP_BIT, 
                                                pdFALSE,
                                                pdTRUE,
                                                pdMS_TO_TICKS(6000));
        if (ux_bit & OXII_RADIO_EVT_WIFI_GOT_IP_BIT) {
            oxii_rtc_time_sntp_init();
            oxii_mqtt_manager_init(device_info->serial_number, shared_loop);
        }
    }
}