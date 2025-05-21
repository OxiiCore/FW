#include <string.h>

#include "esp_log.h"

#include "oxii_app_node.h"
#include "oxii_database.h"
#include "oxii_radio_event.h"
#include "oxii_wifi_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_uart_touch.h"
#include "oxii_led.h"
#include "oxii_mqtt_manager.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_rtc_time.h"

static const char *TAG = "APPLICATION_NODE";

static void update_list_node_to_mqtt(void);
static void publish_init_data(void);
static void operation_timer_callback(TimerHandle_t x_timer);
static void oxii_mqtt_event_loop_handler(void* handler_args,
                                            esp_event_base_t base,
                                            int32_t event_id,
                                            void* event_data);
static TimerHandle_t operation_timer = NULL;
static bool is_mqtt_connected, is_publish_data_init;
static oxii_device_info_t *device_info = NULL;
static oxii_mesh_node_prov_t node_prov;
static oxii_ble_node_info_t gateway[21];
static QueueHandle_t mesh_msg_queue;
static oxii_database_node_of_gateway_t list_node;   // Danh sách Node được lưu trong database
static char net_key[35] = {0}; 
static char app_key[35] = {0};

static void hex_to_string(const uint8_t* data, size_t data_len, char* output)
{
    for (size_t i = 0; i < data_len; i++) {
        sprintf(&output[i * 2], "%02x", data[i]);
    }
    output[data_len * 2] = '\0';
}

static bool check_mesh_node_exist(uint16_t addr) 
{
    for (uint8_t idx = 0; idx < list_node.num_of_node; idx++) {
        if (addr == list_node.addr[idx]) {
            return true;
        }
    }
    return false;
}
// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Chỉ có Gateway và Sub-Gateway được kết nối wifi
//  - Nhưng Sub-gateway sẽ không đẩy thông tin lên MQTT
void oxii_app_node_task(void *args)
{
    oxii_touch_command_t touch_cmd = {0};
    device_info = (oxii_device_info_t*)args;

    operation_timer = xTimerCreate(
        "Time operation timer",                 
        pdMS_TO_TICKS(5 * 60 * 1000),        // Period (5p)
        pdTRUE,                 
        (void *)2,               
        operation_timer_callback
    );
    xTimerStart(operation_timer, pdMS_TO_TICKS(100));

    // Tạo Queue để nhận dữ liệu từ BLE mesh
    mesh_msg_queue = xQueueCreate(10, sizeof(oxii_ble_node_info_t));
    oxii_ble_mesh_queue_init(mesh_msg_queue);

    node_prov = oxii_database_read_mesh_node_prov();
    if (node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY) {
        list_node = oxii_database_read_mesh_node_list();
        // Khởi tạo giá trị danh sách gateway, node đầu tiên là gateway
        gateway[0].addr = node_prov.addr;
        gateway[0].role = OXII_BLE_MESH_ROLE_GATEWAY;
        printf("Số lượng node con===============\r\n");
        for (uint8_t i = 0; i < list_node.num_of_node; i++) {
            gateway[i+1].addr = list_node.addr[i];
            gateway[i+1].role = list_node.role[i];
            printf("Addr: %d - %s\r\n", list_node.addr[i], list_node.role[i] == 2 ? "Sub-Gateway" : "Vệ tinh");
        }
        printf("===============================\r\n");

        hex_to_string(node_prov.net_key, sizeof(node_prov.net_key), net_key);
        hex_to_string(node_prov.app_key, sizeof(node_prov.app_key), app_key);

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
    
    oxii_ble_node_info_t node_msg;
    while (1)
    {
        if (oxii_uart_touch_is_new_command()) {
            touch_cmd = oxii_uart_touch_get_command();
            if (touch_cmd.action == OXII_TOUCH_ACTION_SWITCH) {
                if (node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY) {
                    oxii_mqtt_publish_switch_status(touch_cmd.switch_id, touch_cmd.switch_state);
                } else {
                    // Phát tới Gateway
                    //oxii_ble_mesh_update_button(touch_cmd.switch_id, touch_cmd.switch_state);
                }
            } else if (touch_cmd.action == OXII_TOUCH_ACTION_HARD_RESET) {
                ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
                oxii_database_reset_default();
                oxii_database_write_is_hard_rst(OXII_HARD_RST_ACTIVE);
                oxii_database_erase_mesh_core();
                vTaskDelay(200 / portTICK_PERIOD_MS);
                esp_restart();
            }
        }

        if (xQueueReceive(mesh_msg_queue, &node_msg, 0)) {
            printf("Nhận được data từ BLE mesh:\r\n");
            printf("Địa chỉ: %d, RSSI: %d, TTL: %d, OpCode: %ld\r\n", node_msg.addr, node_msg.rssi, node_msg.ttl, node_msg.opcode);
            for (size_t i = 0; i < node_msg.length; i++) {
                printf("0x%02x ", node_msg.data[i]);
            }
            printf("\r\n");
            
            if (node_msg.opcode == OXII_MESH_MODEL_OP_RAW_SET_UNACK) {
                // Kiểm tra TID
                if (node_msg.data[0] == TID_UP_CHECK_ALIVE) {
                    // Địa chỉ sau là role of node
                    // Kiểm tra nó ở trong danh sách chưa
                    bool is_exist = check_mesh_node_exist(node_msg.addr);
                    
                    if (!is_exist) {
                        ESP_LOGW(TAG, "Thiết bị chưa tồn tại, lưu danh sách");

                        // Thêm vào danh sách vào lưu lại
                        list_node.addr[list_node.num_of_node] = node_msg.addr;
                        list_node.role[list_node.num_of_node] = node_msg.data[1];
                        list_node.num_of_node++;
                        gateway[list_node.num_of_node].addr = node_msg.addr;
                        gateway[list_node.num_of_node].role = node_msg.data[1];
                        gateway[list_node.num_of_node].rssi = node_msg.rssi;
                        gateway[list_node.num_of_node].ttl = node_msg.ttl;
                        oxii_database_write_mesh_node_list(list_node);
                        update_list_node_to_mqtt();
                        // Cập nhập alive lên BE
                        oxii_mqtt_publish_mesh_tid_msg(net_key, app_key, TID_UP_CHECK_ALIVE,
                                                        1, node_msg.addr);
                    } else {
                        ESP_LOGW(TAG, "Thiết bị đã có trong danh sách");
                        // Cập nhập alive lên BE
                        oxii_mqtt_publish_mesh_tid_msg(net_key, app_key, TID_UP_CHECK_ALIVE,
                                                        1, node_msg.addr);
                    }
                }
            }
        }

        vTaskDelay(100 / portTICK_PERIOD_MS);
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
            }
            is_mqtt_connected = true;
            
            break;
        }

        case OXII_MQTT_EVT_DISCONNECTED:
            is_mqtt_connected = false;
            break;

        case OXII_MQTT_EVT_SWITCH_CONTROL: {
            uint8_t value = *((uint8_t *)event_data);
            oxii_uart_touch_set_switch_state(1, value);
            oxii_mqtt_publish_switch_status(1, value);
            break;
        }

        case OXII_MQTT_EVT_SWITCH_TOUCH: {
            uint8_t value = *((uint8_t *)event_data);
            oxii_uart_touch_lock((bool)value);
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


// Callback function cho auto-reload timer
static void operation_timer_callback(TimerHandle_t x_timer)
{
    static uint32_t count = 0;
    
    count++;

    // Sau 48h liên tục kích hoạt bảo hành
    if (count >= 576) {
        ESP_LOGI(TAG, "Kích hoạt bảo hành thiết bị");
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
    oxii_mqtt_publish_mesh_tid_msg(net_key, app_key, TID_UP_CHECK_ALIVE,
                                    1, node_prov.addr);
}

static void update_list_node_to_mqtt(void)
{
    char *json = oxii_ble_node_info_to_json_string(gateway, list_node.num_of_node+1);
    time_t now;

    oxii_rtc_time_get_timestamp(&now);
    oxii_mqtt_publish_mesh_list_node_info(net_key, app_key, now, 1, json);
    free(json);
}

