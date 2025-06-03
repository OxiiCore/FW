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

#define JITTER_PERCENT              10       // ±10%
#define TIME_TO_CHECK_ALIVE         60000    // 60s
#define MAX_DEVICE_ON_BLE_MESH      21       

static void app_parse_json_from_mobile_app(char *json_string, uint8_t length);
static int8_t check_mesh_node_exist(uint16_t addr, uint8_t role_of_node);
static int8_t remove_mesh_node(uint16_t addr);
static void app_node_init_wifi_mqtt(void *args);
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
static bool is_timer_done, is_sync_btn, is_sync_node_to_mqtt;
static oxii_device_info_t *device_info = NULL;
static oxii_mesh_node_prov_t node_prov;
static oxii_ble_node_info_t gateway[MAX_DEVICE_ON_BLE_MESH];
static QueueHandle_t mesh_msg_queue;
static oxii_database_node_of_gateway_t list_node;   
static char net_key[35] = {0}; 
static char app_key[35] = {0};

// Danh sách CronJob - Hiện tại tối đa 10 Job
static oxii_cron_job_t cronjob_list[OXII_CRONJOB_MAX_LENGTH];
static SemaphoreHandle_t cronjob_semaphore = NULL;
static bool is_cronjob_started;
static void app_cronjob_task(void *args);

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Chỉ có Gateway được kết nối wifi
void oxii_app_gateway_task(void *args)
{
    oxii_button_command_t button_cmd = {0};
    device_info = (oxii_device_info_t*)args;

    // Tạo Queue để nhận dữ liệu từ BLE mesh
    mesh_msg_queue = xQueueCreate(20, sizeof(oxii_ble_node_info_t));
    oxii_ble_mesh_queue_init(mesh_msg_queue);

    oxii_rtc_time_init(true);
    oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_OFF);

    cronjob_semaphore = xSemaphoreCreateMutex();
    xSemaphoreGive(cronjob_semaphore);

    node_prov = oxii_database_read_mesh_node_prov();
    list_node = oxii_database_read_mesh_node_list();

    // Read Cronjob
    oxii_cronjob_get_list_from_database(cronjob_list);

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

    xTaskCreatePinnedToCore(app_node_init_wifi_mqtt, 
                            "app_node_init_wifi_mqtt", 
                            1024*4, NULL, 5, NULL, 1);

    vTaskDelay(pdMS_TO_TICKS(1500));
    // Tạo 1 timer để gửi alive (đối với Node - 30s +- 10%)
    // Hoặc kiểm tra alive (đối với gateway - TIME_TO_CHECK_ALIVE +- 10%)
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
            for (size_t i = 0; i < list_node.num_of_node+1; i++) {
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

        if (xQueueReceive(mesh_msg_queue, &node_msg, pdMS_TO_TICKS(10))) {
            if (node_msg.role == OXII_BLE_MESH_ROLE_MOBILE_APP) {
                app_parse_json_from_mobile_app((char *)node_msg.data, node_msg.length);
            } else {
                uint8_t tid = node_msg.data[0];
                uint8_t is_ack = node_msg.data[1];
                switch (tid) {
                    case TID_SYSTEM_ALIVE: {
                        uint8_t role_of_node = node_msg.data[2];
                        int8_t is_node_exist = check_mesh_node_exist(node_msg.addr, role_of_node); 
                        if (is_node_exist == -1 && list_node.num_of_node < MAX_DEVICE_ON_BLE_MESH) {
                            // Thêm vào danh sách vào lưu lại
                            list_node.addr[list_node.num_of_node] = node_msg.addr;
                            list_node.role[list_node.num_of_node] = role_of_node;
                            list_node.num_of_node++;
                            
                            gateway[list_node.num_of_node].is_alive = true;
                            gateway[list_node.num_of_node].addr = node_msg.addr;
                            gateway[list_node.num_of_node].role = role_of_node;
                            gateway[list_node.num_of_node].rssi = node_msg.rssi;
                            gateway[list_node.num_of_node].ttl = node_msg.ttl;
                            gateway[list_node.num_of_node].last_alive_time = pdTICKS_TO_MS(xTaskGetTickCount());
                            gateway[list_node.num_of_node].timeout_cnt = 0;
                            gateway[list_node.num_of_node].button_state = node_msg.data[3];
                            oxii_database_write_mesh_node_list(list_node);
                            update_list_node_to_mqtt();
                            ESP_LOGW(TAG, "Node chưa tồn tại, thêm mới: %d", node_msg.addr);
                        } else {
                            // Cập nhập lại trạng thái của nút
                            // Gửi tất cả khi có mạng trở lại
                            gateway[is_node_exist+1].is_alive = true;
                            gateway[is_node_exist+1].rssi = node_msg.rssi;
                            gateway[is_node_exist+1].ttl = node_msg.ttl;
                            gateway[is_node_exist+1].last_alive_time =  pdTICKS_TO_MS(xTaskGetTickCount());
                            gateway[is_node_exist+1].timeout_cnt = 0;
                            // Button ở check alive gồm cả button_id
                            if (gateway[is_node_exist+1].button_state != node_msg.data[3]) {
                                gateway[is_node_exist+1].button_state = node_msg.data[3];
                                oxii_mqtt_publish_mesh_switch_status(node_msg.addr, node_msg.data[3]);
                            }
                        }
                        break;
                    }
                    case TID_SYSTEM_TIMESTAMP_GET: {
                        time_t time_now;
                        if (oxii_rtc_time_get_timestamp(&time_now)) {
                            oxii_mesh_tid_system_set_timestamp(node_msg.addr, (uint32_t)time_now);
                        }
                        break;
                    }

                    case TID_SYSTEM_TIMESTAMP_SET: {
                        time_t time_now;
                        time_now = (node_msg.data[2] << 24) + (node_msg.data[3] << 16) +
                                    (node_msg.data[4] << 8) + node_msg.data[4];
                        oxii_rtc_time_set_timestamp(time_now);
                        oxii_rtc_time_get_current();
                        break;
                    }

                    case TID_CTRL_ONOFF_SYNC: {
                        // Đồng bộ trạng thái nút nhấn lên MQTT
                        ESP_LOGW("Gateway", "Đồng bộ node: %d - %d lên server", node_msg.addr, node_msg.data[2]); 
                        int8_t is_node_exist = check_mesh_node_exist(node_msg.addr, 0); 
                        if (is_node_exist > -1) {
                            gateway[is_node_exist+1].button_state = node_msg.data[2];   
                        }
                        if (is_mqtt_connected) {
                            oxii_mqtt_publish_mesh_switch_status(node_msg.addr, node_msg.data[2]);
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
                        if (node_msg.opcode == OXII_MESH_MODEL_OP_DATA_MPACK) {
                            // Giải nén data từ length - 2
                            oxii_device_info_t d_info = {0};
                            if (oxii_app_mpack_data_decode_device_info(&d_info, node_msg.data, node_msg.length, 2)) {
                                if (is_ack == OXII_MESH_FLAG_ACK) {
                                    oxii_mesh_tid_system_confirm_ack(node_msg.addr, TID_SYSTEM_DEVICE_INFO);
                                }
                            } else {
                                ESP_LOGW(TAG, "Giải nén thông tin device info thất bại");
                            }
                        }
                        break;

                    case TID_MESH_REMOVE_ADDR: {
                        int ret = remove_mesh_node(node_msg.addr);
                        if (ret == 0) {
                            ESP_LOGW(TAG, "Gỡ địa chỉ %d thành công!", node_msg.addr);
                        }
                        break;
                    }

                    // Khi Gateway nhận được các gói tin dưới đây thì chỉ
                    // chuyển lại cho server
                    case TID_CTRL_ONOFF_LABEL_SET:
                    case TID_SYSTEM_CRONJOB_SET:
                        if (is_ack == OXII_MESH_FLAG_CONFRM_ACK) {
                            oxii_mqtt_publish_mesh_confirm_tid(node_msg.addr, tid, 0);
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
    
    for (size_t i = 1; i < list_node.num_of_node + 1; i++) {
        uint32_t elapsed = current_time - gateway[i].last_alive_time;
        if (elapsed > TIME_TO_CHECK_ALIVE && gateway[i].is_alive) {
            gateway[i].timeout_cnt++;
            if (gateway[i].timeout_cnt > 3) {
                gateway[i].timeout_cnt = 0;
                gateway[i].is_alive = false;
                ESP_LOGW(TAG, "Node %d không hoạt động", gateway[i].addr);
            }
        } else if (elapsed <= TIME_TO_CHECK_ALIVE && !gateway[i].is_alive) {
            gateway[i].is_alive = true;
            gateway[i].timeout_cnt = 0;
            //is_sync_node_to_mqtt = false;
            ESP_LOGW(TAG, "Node %d đã kết nối lại", gateway[i].addr);
        }

        // gateway[i].sync_cnt++;
        // if (gateway[i].sync_cnt >= 2 && is_mqtt_connected) {
        //     gateway[i].sync_cnt = 0;
        //     oxii_mqtt_publish_mesh_switch_status(gateway[i].addr, gateway[i].button_state);
        // }
    }

    // Cập nhập node lên server: khi đồng bộ được thời gian
    // Hoặc khi mất mạng và có mạng trở lại
    if (!is_sync_node_to_mqtt) {
        time_t time_now;
        if (oxii_rtc_time_get_timestamp(&time_now)) {
            ESP_LOGW(TAG, "Cập nhập node lên server");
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
            app_parse_json_from_mobile_app(data, strlen(data));
            break;
        }

        // case OXII_MQTT_EVT_MESH_TID_SETTING: {
        //     // Đẩy tới địa chỉ mà nó có
        //     oxii_mqtt_mesh_tid_setting_t *tid_data = (oxii_mqtt_mesh_tid_setting_t *)event_data;
        //     oxii_mesh_tid_mesh_send_cmd_from_mqtt(tid_data->addr, tid_data->tid, 
        //                                         (uint8_t*)tid_data->cmd, strlen(tid_data->cmd));
        //     break;
        // }

        default:
            break;
    }
}

static void app_parse_json_from_mobile_app(char *json_string, uint8_t length)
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
                                vTaskDelay(pdMS_TO_TICKS(20));
                            }
                        }
                        oxii_mqtt_publish_switch_status(switch_id, switch_state);
                    } else {
                        // Điều khiển node con
                        int8_t is_node_exist = check_mesh_node_exist(tid_data.addr[i], 0); 
                        if (is_node_exist > -1) {
                            oxii_mesh_tid_control_onoff_set(tid_data.addr[i], tid_data.cmd[i] >> 4,tid_data.cmd[i] & 0x0f);
                        }
                    }
                }
            }
        
            break;
        }
        case TID_CTRL_ONOFF_ON_ALL: {
            oxii_mesh_tid_control_onoff_on_off_all(TID_CTRL_ONOFF_ON_ALL, 0xFFFF);
            gateway[0].button_state = 0x0f;
            for (size_t j = 1; j <= oxii_button_led_get_max_button(); j++) {
                oxii_button_led_set_switch_state(j, 1);
                oxii_mqtt_publish_switch_status(j, 1);
                vTaskDelay(pdMS_TO_TICKS(20));
            }
            break;
        }
            
        case TID_CTRL_ONOFF_OFF_ALL: {
            oxii_mesh_tid_control_onoff_on_off_all(TID_CTRL_ONOFF_OFF_ALL, 0xFFFF);
            gateway[0].button_state = 0;
            for (size_t j = 1; j <= oxii_button_led_get_max_button(); j++) {
                oxii_button_led_set_switch_state(j, 0);
                oxii_mqtt_publish_switch_status(j, 0);
                vTaskDelay(pdMS_TO_TICKS(20));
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
        vTaskDelay(31000 / portTICK_PERIOD_MS);  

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

        vTaskDelay(31000 / portTICK_PERIOD_MS);       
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
    if (!is_mqtt_connected) {
        return;
    }

    char *json = oxii_ble_node_info_to_json_string(gateway, list_node.num_of_node+1);
    time_t now;

    oxii_rtc_time_get_timestamp(&now);
    oxii_mqtt_publish_mesh_list_node_info(net_key, app_key, now, list_node.num_of_node+1, json);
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
            .task_stack_size = 4*1024,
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
                oxii_mqtt_manager_init(device_info->serial_number, shared_loop);
            }
        } 
        
    }
}


static int8_t check_mesh_node_exist(uint16_t addr, uint8_t role_of_node) 
{
    for (uint8_t idx = 0; idx < list_node.num_of_node; idx++) {
        if (addr == list_node.addr[idx]) {
            // Cập nhập luôn role của node lại nếu lớn hơn 0
            if (role_of_node > 0 && list_node.role[idx] != role_of_node) {
                list_node.role[idx] = role_of_node;
                oxii_database_write_mesh_node_list(list_node);
            }
            return idx;
        }
    }
    return -1;
}

static int8_t remove_mesh_node(uint16_t addr) 
{
    int8_t idx = check_mesh_node_exist(addr, 0);
    if (idx == -1) {
        return -1;
    }

    // Dịch chuyển các phần tử phía sau lên
    for (uint8_t i = idx; i < list_node.num_of_node - 1; i++) {
        list_node.addr[i] = list_node.addr[i + 1];
        list_node.role[i] = list_node.role[i + 1];
    }
    
    // Giảm số lượng node
    list_node.num_of_node--;
    
    // Cập nhật lại gateway array
    for (uint8_t i = idx + 1; i < list_node.num_of_node + 1; i++) {
        gateway[i] = gateway[i + 1];
    }
    
    // Lưu vào database
    oxii_database_write_mesh_node_list(list_node);
    
    // Cập nhật lên MQTT
    update_list_node_to_mqtt();
    
    return 0;
}