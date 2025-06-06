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

#include "oxii_app_mpack_data.h"

static const char *TAG = "APP_GATEWAY";

#define TIME_TO_CHECK_ALIVE         40000    // 40s
#define MAX_DEVICE_ON_BLE_MESH      31       

static void app_parse_mesh_json_data(char *json_string, uint8_t length);
static int8_t check_mesh_node_exist(uint16_t addr);
static int8_t remove_mesh_node(uint16_t addr);
static int8_t add_mesh_node(const oxii_ble_mesh_node_info_t *node_info);
static void app_node_init_wifi_mqtt(void *args);
static void update_list_node_to_mqtt(void);
static void publish_init_data(void);
static void check_alive_node(ble_mesh_tx_rx_msg_t *node);
static void operation_interval_timer_process(void);
static void operation_timer_callback(TimerHandle_t x_timer);
static void oxii_mqtt_event_loop_handler(void* handler_args,
                                            esp_event_base_t base,
                                            int32_t event_id,
                                            void* event_data);
static TimerHandle_t operation_timer = NULL;
static bool is_mqtt_connected, is_publish_data_init;
static bool is_timer_done, is_sync_btn, is_sync_node_to_mqtt;
static oxii_device_info_t *device_info = NULL;
static oxii_mesh_node_prov_t node_prov;
static oxii_ble_mesh_node_info_t gateway[MAX_DEVICE_ON_BLE_MESH];
static uint8_t number_of_node = 1;
static QueueHandle_t mesh_msg_queue;
// static oxii_database_node_of_gateway_t list_node;   
static char net_key[35] = {0}; 
static char app_key[35] = {0};

// Danh sách CronJob - Hiện tại tối đa 10 Job
static oxii_cron_job_t cronjob_list[OXII_CRONJOB_MAX_LENGTH];
static SemaphoreHandle_t cronjob_semaphore = NULL;
static bool is_cronjob_started;
static void app_cronjob_task(void *args);

// Ánh xạ nút, điều khiển đa thiết bị và theo nhãn
static oxii_button_label_group_t btn_label_group;

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Chỉ có Gateway được kết nối wifi
void oxii_app_gateway_task(void *args)
{
    oxii_button_command_t button_cmd = {0};
    device_info = (oxii_device_info_t*)args;

    // Tạo Queue để nhận dữ liệu từ BLE mesh
    mesh_msg_queue = xQueueCreate(15, sizeof(ble_mesh_tx_rx_msg_t));
    oxii_ble_mesh_queue_init(mesh_msg_queue);

    oxii_rtc_time_init(true);
    oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_MESH_GATEWAY);

    cronjob_semaphore = xSemaphoreCreateMutex();
    xSemaphoreGive(cronjob_semaphore);

    node_prov = oxii_database_read_mesh_node_prov();

    // Read Cronjob
    oxii_cronjob_get_list_from_database(cronjob_list);

    // Khởi tạo giá trị danh sách gateway, node đầu tiên là gateway
    gateway[0].is_alive = true;
    gateway[0].addr = node_prov.addr;
    gateway[0].role = OXII_BLE_MESH_ROLE_GATEWAY;

    oxii_common_hex_to_str(node_prov.net_key, sizeof(node_prov.net_key), net_key);
    oxii_common_hex_to_str(node_prov.app_key, sizeof(node_prov.app_key), app_key);

    xTaskCreatePinnedToCore(app_node_init_wifi_mqtt, 
                            "app_node_init_wifi_mqtt", 
                            1024*4, NULL, 5, NULL, 1);

    vTaskDelay(pdMS_TO_TICKS(1500));
    
    btn_label_group = oxii_database_read_btn_label_group();
    oxii_ble_mesh_sync_model_group_subscriptions(btn_label_group.btn_label, oxii_button_led_get_max_button());

    // Tạo 1 timer để gửi alive
    operation_timer = xTimerCreate(
        "Time operation timer",                 
        pdMS_TO_TICKS(TIME_TO_CHECK_ALIVE),        
        pdTRUE,                 
        (void *)2,               
        operation_timer_callback
    );
    xTimerStart(operation_timer, 0);
    ble_mesh_tx_rx_msg_t node_rx_msg;

    while (1)
    {
        oxii_button_command_t btn_tmp = oxii_button_led_get_command();
        if (btn_tmp.action == OXII_BUTTON_ACTION_SWITCH) {
            // Người dùng nhấn
            // copy data vào gateway[0]
            button_cmd.button_id = btn_tmp.button_id;
            button_cmd.button_state= btn_tmp.button_state;
            gateway[0].button_state = (button_cmd.button_id << 4) | (button_cmd.button_state & 0x0f);
            if (is_mqtt_connected) {
                oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, gateway[0].button_state);
            }
        } else if (btn_tmp.action == OXII_BUTTON_ACTION_HARD_RESET) {
            ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
            oxii_database_reset_default();
            oxii_database_write_is_hard_rst(OXII_HARD_RST_ACTIVE);
            oxii_database_erase_mesh_core();
            vTaskDelay(300 / portTICK_PERIOD_MS);
            esp_restart();
        }

        // Đồng bộ trạng thái của nút nhấn của tất cả các node con trong danh sách
        // Khi mất mạng và có mạng lại
        if (!is_sync_btn && is_mqtt_connected) {
            for (size_t i = 0; i < number_of_node; i++) {
                if (gateway[i].is_alive) {
                    oxii_mqtt_publish_mesh_switch_status(gateway[i].addr, gateway[i].button_state);
                }
            }
            is_sync_btn = true;
        }
        
        if (is_timer_done) {
            operation_interval_timer_process();
            is_timer_done = false;
        }

        if (xQueueReceive(mesh_msg_queue, &node_rx_msg, pdMS_TO_TICKS(10))) {
            if (node_rx_msg.role == OXII_BLE_MESH_ROLE_MOBILE_APP) {
                app_parse_mesh_json_data((char *)node_rx_msg.data, node_rx_msg.length);
            } else {
                uint8_t tid = node_rx_msg.data[0];
                uint8_t is_ack = node_rx_msg.data[1];
                switch (tid) {
                    case TID_SYSTEM_ALIVE: {
                        check_alive_node(&node_rx_msg);
                        break;
                    }
                    case TID_SYSTEM_TIMESTAMP_GET: {
                        time_t time_now;
                        if (oxii_rtc_time_get_timestamp(&time_now)) {
                            oxii_mesh_tid_system_set_timestamp(node_rx_msg.addr, (uint32_t)time_now);
                        }
                        break;
                    }

                    case TID_CTRL_ONOFF_SYNC: {
                        // Đồng bộ trạng thái nút nhấn lên MQTT
                        int8_t is_node_exist = check_mesh_node_exist(node_rx_msg.addr); 
                        if (is_node_exist > -1) {
                            gateway[is_node_exist].button_state = node_rx_msg.data[2];   
                        }
                        if (is_mqtt_connected) {
                            oxii_mqtt_publish_mesh_switch_status(node_rx_msg.addr, node_rx_msg.data[2]);
                        } else {
                            // Nếu không có mạng, trigger chờ lần sau
                            is_sync_btn = false;
                        }
                        break;
                    }

                    // case TID_CTRL_ONOFF_SET: {
                    //     uint8_t switch_id = (node_msg.data[2] >> 4) & 0x0f;
                    //     uint8_t switch_state = node_msg.data[2] & 0x0f;
                    //     for (size_t i = 0; i < 4; i++) {
                    //         if ((switch_id >> i) & 0x01) {
                    //             ESP_LOGI(TAG, "Node %d ; Switch %d: %d", node_msg.addr, i+1, (switch_state >> i) & 0x01);
                    //         }
                    //     }
                    //     break;
                    // }

                    case TID_SYSTEM_DEVICE_INFO:      // TID này được nén, kiểm tra Opcode
                        if (node_rx_msg.opcode == OXII_MESH_MODEL_OP_DATA_MPACK) {
                            // Giải nén data từ length - 2
                            oxii_device_info_t d_info = {0};
                            if (oxii_app_mpack_data_decode_device_info(&d_info, node_rx_msg.data, node_rx_msg.length, 2)) {
                                if (is_ack == OXII_MESH_FLAG_ACK) {
                                    oxii_mesh_tid_system_confirm_ack(node_rx_msg.addr, TID_SYSTEM_DEVICE_INFO);
                                }
                            } else {
                                ESP_LOGW(TAG, "Giải nén thông tin device info thất bại");
                            }
                        }
                        break;
                    
                    case TID_CTRL_ONOFF_LABEL_SYNC: {
                        uint8_t label = node_rx_msg.data[2];
                        uint8_t state = node_rx_msg.data[3];
                        for (size_t i = 0; i < oxii_button_led_get_max_button(); ++i) {
                            if (btn_label_group.btn_label[i] == label) {
                                // Cập nhật trạng thái của nút nhấn theo nhãn
                                oxii_button_led_set_switch_state(i + 1, state);
                                gateway[0].button_state &= ~(0x01 << i); // Xóa bit cũ
                                gateway[0].button_state |= (state << i); // Đặt bit mới
                                vTaskDelay(pdMS_TO_TICKS(30));
                            }
                        }
                        oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, gateway[0].button_state);
                        ESP_LOGI(TAG, "Nhận lệnh đồng bộ nhãn %d với trạng thái %d", label, state);
                        break;
                    }
                        
                    // Khi Gateway nhận được các gói tin dưới đây thì chỉ
                    // chuyển lại cho server
                    case TID_CTRL_ONOFF_LABEL_SET:
                    case TID_SYSTEM_CRONJOB_SET:
                        if (is_ack == OXII_MESH_FLAG_CONFRM_ACK) {
                            oxii_mqtt_publish_mesh_confirm_tid(node_rx_msg.addr, tid, 0);
                        }
                        break;

                    default:
                        break;
                }
            } 
        }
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
    uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
    
    for (size_t i = 1; i < number_of_node; i++) {
        uint32_t elapsed = current_time - gateway[i].last_alive_time;
        if (elapsed > TIME_TO_CHECK_ALIVE && gateway[i].is_alive) {
            gateway[i].timeout_cnt++;
            if (gateway[i].timeout_cnt > 2) {
                gateway[i].timeout_cnt = 0;
                gateway[i].is_alive = false;
                ESP_LOGW(TAG, "Node %d không hoạt động. Gỡ ra khỏi mạng", gateway[i].addr);
                remove_mesh_node(gateway[i].addr);
            }
        } else if (elapsed <= TIME_TO_CHECK_ALIVE && !gateway[i].is_alive) {
            gateway[i].is_alive = true;
            gateway[i].timeout_cnt = 0;
            ESP_LOGW(TAG, "Node %d đã kết nối lại.", gateway[i].addr);
        }
    }

    // Cập nhập node lên server: khi đồng bộ được thời gian
    // Hoặc khi mất mạng và có mạng trở lại
    if (!is_sync_node_to_mqtt) {
        time_t time_now;
        if (oxii_rtc_time_get_timestamp(&time_now)) {
            update_list_node_to_mqtt();
            is_sync_node_to_mqtt = true;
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
            }
            // Chỉ bật Cronjob khi đã kết nối
            if (!is_cronjob_started) {                                  
                is_cronjob_started = true;
                xTaskCreatePinnedToCore(app_cronjob_task, 
                                "app_cronjob_task", 
                                1024*3, NULL, 5, NULL, 1);
                
            }
            is_mqtt_connected = true;
            break;
        }

        case OXII_MQTT_EVT_DISCONNECTED:
            is_mqtt_connected = false;
            is_sync_btn = false;
            is_sync_node_to_mqtt = false;
            break;

        case OXII_MQTT_EVT_SWITCH_CONTROL: {
            uint8_t value = *((uint8_t *)event_data);
            uint8_t sw_id = (value >> 4) & 0x0f;
            uint8_t sw_state = (value & 0x0f);
            // Cập nhập trạng thái của chính nó vào button_cmd
            if (sw_state) {
                gateway[0].button_state |= (1 << (sw_id-1));
            } else {
                gateway[0].button_state &= ~(1 << (sw_id-1));
            }
            oxii_button_led_set_switch_state(sw_id, sw_state);
            oxii_mqtt_publish_switch_status(sw_id, sw_state);
            break;
        }

        case OXII_MQTT_EVT_LOCK_TOUCH: {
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

        case OXII_MQTT_EVT_MESH_SET_CRONJOB: {
            oxii_cron_job_t new_cronjon = {0};
            bool ret = oxii_cronjob_parse_from_json((const char*)event_data, &new_cronjon);
            oxii_mqtt_publish_confirm_cronjob(new_cronjon.action, new_cronjon.index, ret);
            if (ret) {
                oxii_print_cronjob_data(&new_cronjon);
                if (new_cronjon.action == 3) {  // Lệnh xóa
                    new_cronjon.schedule.enable = 0;
                }
                if (xSemaphoreTake(cronjob_semaphore, portMAX_DELAY) == pdTRUE) {
                    oxii_cronjob_add_to_list(cronjob_list, &new_cronjon);
                    oxii_cronjob_write_list_to_database(cronjob_list);
                    xSemaphoreGive(cronjob_semaphore);
                }
                
                // uint8_t buffer[80];
                // size_t output_size;
                // // Nén lại đẩy qua BLE mesh
               // bool ret = oxii_app_mpack_data_encode_cronjob(&new_cronjon, buffer, sizeof(buffer), &output_size);
                // ESP_LOGW(TAG, "Gửi cronjob tới node: %d, %d", ret, output_size);
                // if (ret) {
                //     oxii_mesh_tid_system_send_cronjob(470, buffer, output_size);
                // }
            }
            break;
        }

        case OXII_MQTT_EVT_MESH_COMMAND_TID: {
            char *data = (char *)event_data;
            app_parse_mesh_json_data(data, strlen(data));
            break;
        }
        default:
            break;
    }
}

static void app_parse_mesh_json_data(char *json_string, uint8_t length)
{
    int ret = tid_json_get_tid_code(json_string);
    switch (ret) {
        case TID_CTRL_ONOFF_SET: {
            oxii_mqtt_mesh_tid_onoff_t tid_data = {0};
            if (tid_json_parse_onoff_data(json_string, length, &tid_data)) {
                for (size_t i = 0; i < tid_data.count; i++) {
                    if (tid_data.addr[i] == gateway[0].addr) {
                        // Điều khiển chính nó
                        uint8_t switch_id = (tid_data.cmd[i] >> 4) & 0x0f;
                        uint8_t switch_state = tid_data.cmd[i] & 0x0f;
                        for (size_t j = 0; j < oxii_button_led_get_max_button(); j++) {
                            if ((switch_id >> j) & 0x01) {
                                oxii_button_led_set_switch_state(j+1, (switch_state >> j) & 0x01);
                                vTaskDelay(pdMS_TO_TICKS(30));
                            }
                        }
                        oxii_mqtt_publish_switch_status(switch_id, switch_state);
                    } else {
                        // Điều khiển node con
                        int8_t is_node_exist = check_mesh_node_exist(tid_data.addr[i]);
                        if (is_node_exist > 0) {
                            ESP_LOGW(TAG, "Điều khiển node %d : %d", tid_data.addr[i], tid_data.cmd[i]);
                            oxii_mesh_tid_control_onoff_set(tid_data.addr[i], tid_data.cmd[i] >> 4,tid_data.cmd[i] & 0x0f);
                        }
                    }
                }
            }
        
            break;
        }
        case TID_CTRL_ONOFF_ON_ALL: {
            oxii_mesh_tid_control_onoff_on_off_all(TID_CTRL_ONOFF_ON_ALL, OXII_MESH_GROUP_ADDR_ALL);
            gateway[0].button_state |= 0x0F;
            for (size_t j = 1; j <= oxii_button_led_get_max_button(); j++) {
                oxii_button_led_set_switch_state(j, 1);
                vTaskDelay(pdMS_TO_TICKS(30));
            }
            oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, gateway[0].button_state);
            oxii_mesh_tid_control_onoff_on_off_all(TID_CTRL_ONOFF_ON_ALL, OXII_MESH_GROUP_ADDR_ALL);
            break;
        }
            
        case TID_CTRL_ONOFF_OFF_ALL: {
            oxii_mesh_tid_control_onoff_on_off_all(TID_CTRL_ONOFF_OFF_ALL, OXII_MESH_GROUP_ADDR_ALL);
            gateway[0].button_state &= 0xF0;
            for (size_t j = 1; j <= oxii_button_led_get_max_button(); j++) {
                oxii_button_led_set_switch_state(j, 0);
                vTaskDelay(pdMS_TO_TICKS(30));
            }
            oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, gateway[0].button_state);
            oxii_mesh_tid_control_onoff_on_off_all(TID_CTRL_ONOFF_OFF_ALL, OXII_MESH_GROUP_ADDR_ALL);
            break;
        }

        case TID_SYSTEM_CRONJOB_SET: {
            oxii_cron_job_t cronjob = {0};
            bool ret = oxii_cronjob_parse_from_json(json_string, &cronjob);
            if (ret) {
                ESP_LOGW(TAG, "Cronjob action: %d, index: %d", cronjob.action, cronjob.index);
                if (cronjob.action == 3) {  // Lệnh xóa
                    cronjob.schedule.enable = 0;
                }
                if (xSemaphoreTake(cronjob_semaphore, portMAX_DELAY) == pdTRUE) {
                    oxii_cronjob_add_to_list(cronjob_list, &cronjob);
                    oxii_cronjob_write_list_to_database(cronjob_list);
                    xSemaphoreGive(cronjob_semaphore);
                }
            } else {
                ESP_LOGW(TAG, "Parse CronJob từ JSON thất bại");
            }
            break;
        }

        case TID_CTRL_ONOFF_LABEL_SYNC: {
            oxii_mqtt_mesh_tid_setting_t tid_data = {0};
            if (oxii_parse_json_mesh_tid_setting_data(json_string, length, &tid_data)) {
                uint8_t label = tid_data.cmd[0];
                uint8_t state = tid_data.cmd[1];
                oxii_mesh_tid_control_onoff_label_sync(OXII_MESH_LABEL_GROUP_ADDR(label), label, state);
                vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(60,80)));
                oxii_mesh_tid_control_onoff_label_sync(OXII_MESH_LABEL_GROUP_ADDR(label), label, state);
            } 

            break;
        }

        // Cài đặt nhãn cho nút, nút nào nhận sẽ subcribe vào Label Group Address
        case TID_CTRL_ONOFF_LABEL_SET: {
            oxii_mqtt_mesh_tid_setting_t tid_data = {0};
            if (oxii_parse_json_mesh_tid_setting_data(json_string, length, &tid_data)) {
                // Nếu gửi cho gateway
                if (tid_data.addr == gateway[0].addr) {
                    // Cập nhật nhãn cho nút
                    uint8_t btn_id = tid_data.cmd[1];
                    if (btn_id <= oxii_button_led_get_max_button()) {
                        uint8_t label = tid_data.cmd[0];
                        
                        btn_label_group.btn_label[btn_id - 1] = label;
                        oxii_database_write_btn_label_group(btn_label_group);
                        oxii_mqtt_publish_mesh_confirm_tid(gateway[0].addr, TID_CTRL_ONOFF_LABEL_SET, 0);
                        oxii_ble_mesh_sync_model_group_subscriptions(btn_label_group.btn_label, ARRAY_SIZE(btn_label_group.btn_label));
                        
                        ESP_LOGI(TAG, "Cập nhật nhãn %d cho nút %d", tid_data.cmd[0], tid_data.cmd[1]);
                    }
                } else {
                    ESP_LOGI(TAG, "Gửi cho %d lệnh cài nhãn %d cho nút %d", tid_data.addr, tid_data.cmd[0], tid_data.cmd[1]);
                    oxii_mesh_tid_control_onoff_label_set(tid_data.addr, tid_data.cmd[0], tid_data.cmd[1]);
                }
            } 
            break;
        }

            
            
        default:
            break;
    }
}

static void app_cronjob_task(void *args)
{
    while (1)
    {
        vTaskDelay(10000 / portTICK_PERIOD_MS);  

        if (xSemaphoreTake(cronjob_semaphore, portMAX_DELAY) == pdTRUE) {
            struct tm time_info = oxii_rtc_time_get_current();
            for (size_t i = 0; i < OXII_CRONJOB_MAX_LENGTH; i++) {
                if (oxii_cronjob_check_time(&cronjob_list[i], time_info)) {
                    for (size_t j = 0; j < 4; j++) {
                        if (cronjob_list[i].buttons[j].enable) {
                            if (cronjob_list[i].buttons[j].state) {
                                gateway[0].button_state |= (1 << j);
                            } else {
                                gateway[0].button_state &= ~(1 << j);
                            }
                            oxii_button_led_set_switch_state(j+1, cronjob_list[i].buttons[j].state);
                            oxii_mqtt_publish_switch_status(j+1, cronjob_list[i].buttons[j].state);
                        }
                    }
                }
            }
            xSemaphoreGive(cronjob_semaphore);
        }

        vTaskDelay(52000 / portTICK_PERIOD_MS);       
    }
}


static void publish_init_data(void)
{
    // Gửi thông tin wifi
    oxii_wifi_ap_info_t ap_info = {0};
    ap_info = oxii_wifi_manager_get_info_ap();
    oxii_mqtt_publish_ap_info(ap_info.ssid, ap_info.mac, ap_info.ip);
    oxii_mqtt_publish_rssi(ap_info.rssi);
    oxii_mqtt_publish_mesh_confirm_provision_state(net_key, app_key, true);
    oxii_mqtt_publish_mesh_confirm_role(net_key, app_key, gateway[0].addr, gateway[0].role);
}

static void update_list_node_to_mqtt(void)
{
    printf("Số lượng node trong mạng===============\r\n");
    for (uint8_t i = 0; i < number_of_node; i++) {
        printf("%d. Addr: %d - %s\r\n", i+1, gateway[i].addr, 
            gateway[i].role == 1 ? "Gateway" :
            gateway[i].role == 2 ? "Sub Gateway" : "Node");
    }
    printf("===============================\r\n");

    if (!is_mqtt_connected) {
        return;
    }

    char *json = oxii_ble_node_info_to_json_string(gateway, number_of_node);
    time_t now;

    oxii_rtc_time_get_timestamp(&now);
    oxii_mqtt_publish_mesh_list_node_info(net_key, app_key, now, number_of_node, json);
    free(json);
}

static void app_node_init_wifi_mqtt(void *args)
{
    bool is_init_sntp = false;
    esp_event_loop_handle_t shared_loop = NULL;
    // Tạo loop để quản lý sự kiện từ MQTT broker
    esp_event_loop_args_t loop_args = {
            .queue_size = 10,
            .task_name = "mqtt_event_loop",
            .task_priority = uxTaskPriorityGet(NULL),
            .task_stack_size = 3*1024,
            .task_core_id = 1
    };
    esp_event_loop_create(&loop_args, &shared_loop);
    esp_event_handler_register_with(shared_loop, OXII_MQTT_EVENTS,
                                    ESP_EVENT_ANY_ID,
                                    oxii_mqtt_event_loop_handler, NULL);
    oxii_wifi_manager_init();
    EventBits_t ux_bit;
    ux_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_STARTED_BIT, 
                                                    pdFALSE,
                                                    pdTRUE,
                                                    portMAX_DELAY);
    if (ux_bit & OXII_RADIO_EVT_WIFI_STARTED_BIT) {
        esp_wifi_connect();
    }
    
    while (1) 
    {
        ux_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_DISCONNECTED_BIT,
                                            pdTRUE,
                                            pdTRUE,
                                            pdMS_TO_TICKS(5000)       
                                        );
        
        if (ux_bit & OXII_RADIO_EVT_WIFI_DISCONNECTED_BIT) {
            ESP_LOGW(TAG, "Mất kết nối WiFi");
            esp_wifi_connect();
            vTaskDelay(pdMS_TO_TICKS(5000));
        }

        ux_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_GOT_IP_BIT,
                                            pdTRUE,
                                            pdTRUE,
                                            pdMS_TO_TICKS(10000)        
                                        );
        if (ux_bit & OXII_RADIO_EVT_WIFI_GOT_IP_BIT) {
            // Chỉ gọi 1 lần
            ESP_LOGW(TAG, "Đã có IP");
            if (!is_init_sntp) {
                is_init_sntp = true;
                ESP_LOGW(TAG, "Khởi tạo SNTP và MQTT khi có IP");
                oxii_rtc_time_sntp_init();
                vTaskDelay(pdMS_TO_TICKS(1000));
                oxii_mqtt_manager_init(device_info->serial_number, shared_loop);
            }
        } 
        
    }
}

static void check_alive_node(ble_mesh_tx_rx_msg_t *node)
{
    oxii_ble_mesh_node_info_t node_info = {
        .is_alive = true,
        .ttl = node->ttl,
        .rssi = node->rssi,
        .timeout_cnt = 0,
        .net_idx = node->net_idx,
        .app_idx = node->app_idx,
        .button_state = node->data[3],
        .role = (oxii_ble_mesh_role_t)node->data[2],
        .addr = node->addr,
        .last_alive_time = pdTICKS_TO_MS(xTaskGetTickCount())
    };
    add_mesh_node(&node_info);
}



static int8_t check_mesh_node_exist(uint16_t addr) 
{
    for (uint8_t idx = 1; idx < number_of_node; idx++) {
        if (addr == gateway[idx].addr) {
            return idx;
        }
    }
    return -1;
}

static int8_t remove_mesh_node(uint16_t addr) 
{
    int8_t idx = check_mesh_node_exist(addr);
    if (idx == -1) {
        return -1;
    }

    // Giảm số lượng node
    number_of_node--;
    
    // Cập nhật lại gateway array
    for (uint8_t i = idx + 1; i < number_of_node; i++) {
        gateway[i] = gateway[i + 1];
    }
    
    // Cập nhật lên MQTT
    update_list_node_to_mqtt();
    
    return 0;
}

static int8_t add_mesh_node(const oxii_ble_mesh_node_info_t *node_info)
{
    if (!node_info || number_of_node >= MAX_DEVICE_ON_BLE_MESH) {
        return -1;
    }

    // Kiểm tra node đã tồn tại chưa
    int8_t idx = check_mesh_node_exist(node_info->addr);
    if (idx != -1) {
        // Nếu đã tồn tại, cập nhật lại thông tin
        if (gateway[idx].button_state != node_info->button_state) {
            oxii_mqtt_publish_mesh_switch_status(node_info->addr, node_info->button_state);
        }
        gateway[idx] = *node_info;
        return idx;
    }

    // Thêm node mới vào cuối danh sách
    gateway[number_of_node] = *node_info;
    number_of_node++;

    // Cập nhật lên MQTT
    update_list_node_to_mqtt();

    return number_of_node - 1;
}