#include "oxii_app_gateway.h"
#include "handle_tid.h"

#if defined(OXII_SUPPORT_VOICE)
#include "oxii_voice.h"
#endif

static const char *TAG = "APP_GATEWAY";

// ============== KHAI BÁO CÁC HÀM STATIC ==============
static void app_init_wifi_mqtt_task(void *args);
static void app_publish_init_data(void);
static int8_t app_remove_mesh_node(uint16_t addr);
static void app_process_timer_check_nodes(void);
static void app_parse_mesh_json_data(char *json_string, size_t length);
static void app_mqtt_event_handler(void* handler_args,
                                    esp_event_base_t base,
                                    int32_t event_id,
                                    void* event_data);
static void app_cronjob_task(void *args);

// ============== CÁC HÀM HỖ TRỢ SỰ KIỆN MQTT ==============
static void handle_mqtt_connected(void);
static void handle_mqtt_disconnected(void);
static void handle_switch_control(uint8_t value);
static void handle_lock_touch(uint8_t value);
static void handle_mesh_set_cronjob(const char* json_data, size_t length);

// ============== ĐỊNH NGHĨA CHO RATE LIMITING ==============
#define MAX_RETRY_PER_SECOND    30
#define TOKEN_REFILL_INTERVAL   33  // 33ms = 1000ms/30 tokens
#define RETRY_QUEUE_SIZE        60  // 2 giây buffer với 30/s

// Mức độ ưu tiên cho retry
typedef enum {
    RETRY_PRIORITY_LOW = 0,
    RETRY_PRIORITY_NORMAL = 1,
    RETRY_PRIORITY_HIGH = 2,
    RETRY_PRIORITY_CRITICAL = 3
} retry_priority_t;

// Cấu trúc Rate Limiter
typedef struct {
    uint32_t tokens;                // Số token hiện có
    uint32_t max_tokens;           // Tối đa tokens
    uint32_t last_refill_time;     // Lần refill cuối
    uint32_t tokens_used_this_sec; // Tokens đã dùng trong giây này
    uint32_t last_reset_time;      // Lần reset counter cuối
} rate_limiter_t;

// Cấu trúc hàng đợi retry
typedef struct {
    uint16_t node_addr;
    uint8_t button_id;
    uint8_t button_state;
    retry_priority_t priority;
    uint32_t timestamp;
    uint8_t attempt_count;
} retry_queue_item_t;

// ============== HỆ THỐNG RATE LIMITING CHO RETRY ==============
static void refill_retry_tokens(void);
static bool consume_retry_token(void);
static bool enqueue_retry(uint16_t addr, uint8_t btn_id, uint8_t btn_state, uint8_t priority);
static bool dequeue_retry(retry_queue_item_t *item);
static void process_rate_limited_retry(void);
static void handle_node_retry_rate_limited(void);

// ============== BIẾN QUẢN LÝ TRẠNG THÁI HỆ THỐNG ==============
static struct {
    bool is_publish_data_init;
    bool is_sync_btn;
    bool is_sync_node_to_mqtt;
    bool is_cronjob_started;
    } app_flags = {0};

// ============== BIẾN QUẢN LÝ RATE LIMITING ==============
static rate_limiter_t retry_rate_limiter = {
    .tokens = MAX_RETRY_PER_SECOND,
    .max_tokens = MAX_RETRY_PER_SECOND,
    .last_refill_time = 0,
    .tokens_used_this_sec = 0,
    .last_reset_time = 0
};

static retry_queue_item_t retry_queue[RETRY_QUEUE_SIZE];
static uint8_t queue_head = 0;
static uint8_t queue_tail = 0;
static uint8_t queue_count = 0;

static oxii_device_info_t *device_info = NULL;

// ============== BIẾN QUẢN LÝ BLE MESH ==============
#define GATEWAY_TIME_TO_CHECK_ALIVE   90000    // 90s
#define COUNTER_TO_CHECK_ALIVE        5  
#define RETRY_TX_MESH_NODE            4         // Số lần gửi lại lệnh tới node
#define RETRY_TX_MESH_NODE_TIME       1000  // 1s
#define RETRY_INTERVAL_MS             100         // Khoảng cách giữa các lệnh retry
#define MAX_RETRY_PER_CYCLE           5         // Số lệnh retry tối đa trong 1 chu kỳ

// Hệ thống timeout thích ứng cho mạng lớn
#define LARGE_NETWORK_THRESHOLD      5         // 5+ nodes = mạng lớn
#define MAX_NETWORK_SIZE             50        // Số node tối đa được hỗ trợ
#define ADAPTIVE_TIMEOUT_BASE        90000     // 90s timeout cơ bản
#define ADAPTIVE_TIMEOUT_MAX         200000    // 200s timeout tối đa

// Giám sát mạng và các tham số thích ứng
static struct {
    uint8_t current_network_size;
    uint32_t last_network_update;
    uint32_t adaptive_timeout_interval;
    bool is_large_network_mode;
    uint8_t network_health_score;  // 0-100
} gateway_network_monitor = {1, 0, GATEWAY_TIME_TO_CHECK_ALIVE, false, 100};

// Tính timeout thích ứng dựa trên kích thước mạng và sức khỏe
static uint32_t calculate_adaptive_timeout(uint8_t network_size, uint8_t health_score)
{
    uint32_t base_timeout = GATEWAY_TIME_TO_CHECK_ALIVE;
    
    if (network_size >= LARGE_NETWORK_THRESHOLD) {
        // Điều chỉnh timeout theo kích thước mạng (đồng bộ với node logic)
        uint32_t scale_factor = network_size / 5;  // Mỗi 5 nodes
        base_timeout = ADAPTIVE_TIMEOUT_BASE + (scale_factor * 20000);  // +20s mỗi 5 nodes
        
        // Điều chỉnh dựa trên sức khỏe mạng
        if (health_score < 70) {
            base_timeout += 30000;  // +30s cho mạng kém
        } else if (health_score > 90) {
            base_timeout -= 15000;  // -15s cho mạng tốt
        }
        
        // Giới hạn timeout tối đa
        if (base_timeout > ADAPTIVE_TIMEOUT_MAX) {
            base_timeout = ADAPTIVE_TIMEOUT_MAX;
        }
        
        gateway_network_monitor.is_large_network_mode = true;
        ESP_LOGI(TAG, "🌐 Large network timeout: %lu ms (size=%d, health=%d)", 
                base_timeout, network_size, health_score);
    } else {
        gateway_network_monitor.is_large_network_mode = false;
    }
    
    return base_timeout;
}

// Cập nhật điểm sức khỏe mạng dựa trên khả năng phản hồi của node
static void update_network_health_score(void)
{
    uint8_t alive_nodes = 0;
    uint8_t total_nodes = number_of_node - 1;  // Loại trừ gateway
    
    if (total_nodes == 0) {
        gateway_network_monitor.network_health_score = 100;
        return;
    }
    
    // Đếm số node còn sống
    for (size_t i = 1; i < number_of_node; i++) {
        if (gateway[i].is_alive) {
            alive_nodes++;
        }
    }
    
    // Tính điểm sức khỏe
    gateway_network_monitor.network_health_score = (alive_nodes * 100) / total_nodes;
    
    // Cập nhật timeout thích ứng
    gateway_network_monitor.adaptive_timeout_interval = 
        calculate_adaptive_timeout(total_nodes, gateway_network_monitor.network_health_score);
}

static oxii_mesh_node_prov_t node_prov;
oxii_ble_mesh_node_info_t gateway[MAX_DEVICE_ON_BLE_MESH];

uint8_t number_of_node = 1;
static QueueHandle_t mesh_msg_queue;
char net_key[35] = {0}; 
char app_key[35] = {0};

static uint32_t check_alive_tick;

// ============== BIẾN QUẢN LÝ MQTT ==============
bool is_mqtt_connected;

// ============== BIẾN QUẢN LÝ CRONJOB ==============
static oxii_cron_job_t cronjob_list[OXII_CRONJOB_MAX_LENGTH];
static SemaphoreHandle_t cronjob_semaphore = NULL;

// ============== BIẾN QUẢN LÝ BUTTON VÀ LABEL ==============
oxii_button_label_group_t btn_label_group;

// ============== TRIỂN KHAI CÁC HÀM ==============

// Tối ưu xử lý timer
static void app_process_timer_check_nodes(void)
{
    uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
    
    for (size_t i = 1; i < number_of_node; i++) {
        if (!gateway[i].is_alive) continue;
        
        uint32_t elapsed = current_time - gateway[i].last_alive_time;
        uint32_t timeout_threshold = gateway_network_monitor.adaptive_timeout_interval;
        if (elapsed > timeout_threshold) {
            gateway[i].timeout_cnt++;
            if (gateway[i].timeout_cnt > COUNTER_TO_CHECK_ALIVE) {
                gateway[i].timeout_cnt = 0;
                gateway[i].is_alive = false;
                ESP_LOGW(TAG, "Node %d không hoạt động. Gỡ ra khỏi mạng", gateway[i].addr);
                
                app_remove_mesh_node(gateway[i].addr);
                }
        } else if (elapsed <= timeout_threshold && !gateway[i].is_alive) {
                gateway[i].is_alive = true;
            gateway[i].timeout_cnt = 0;
            ESP_LOGW(TAG, "Node %d đã kết nối lại.", gateway[i].addr);
        }
    }

    // Cập nhập node lên server khi đồng bộ được thời gian
    if (!app_flags.is_sync_node_to_mqtt) {
        time_t time_now;
        if (oxii_rtc_time_get_timestamp(&time_now)) {
            tid_update_list_node_to_mqtt();
            app_flags.is_sync_node_to_mqtt = true;
        }
    }
}

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Chỉ có Gateway được kết nối wifi
void oxii_app_gateway_task(void *args)
{
#if defined(OXII_SOCKET_M2_V1)
    oxii_button_command_t button_cmd = {
        .button_id = 1,
        .button_state = 0,
    };
    gateway[0].button_state = 16;
#elif defined(OXII_SWITCH_V4)
    oxii_button_command_t button_cmd = {0};
#endif

    device_info = (oxii_device_info_t*)args;

    // Tạo Queue để nhận dữ liệu từ BLE mesh
    mesh_msg_queue = xQueueCreate(128, sizeof(ble_mesh_tx_rx_msg_t));
    oxii_ble_mesh_queue_init(mesh_msg_queue);
    
    oxii_rtc_time_init(true);
    oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_MESH_GATEWAY);

    cronjob_semaphore = xSemaphoreCreateMutex();
    xSemaphoreGive(cronjob_semaphore);

    node_prov = oxii_database_read_mesh_node_prov();

    // Đọc Cronjob
    oxii_cronjob_get_list_from_database(cronjob_list);

    // Khởi tạo giá trị danh sách gateway, node đầu tiên là gateway
    gateway[0].is_alive = true;
    gateway[0].addr = node_prov.addr;
    gateway[0].role = OXII_BLE_MESH_ROLE_GATEWAY;

    oxii_common_hex_to_str(node_prov.net_key, sizeof(node_prov.net_key), net_key);
    oxii_common_hex_to_str(node_prov.app_key, sizeof(node_prov.app_key), app_key);

    xTaskCreatePinnedToCore(app_init_wifi_mqtt_task, 
                            "app_init_wifi_mqtt_task", 
                            1024*4, NULL, 5, NULL, 1);

    vTaskDelay(pdMS_TO_TICKS(1500));
    
    btn_label_group = oxii_database_read_btn_label_group();
    oxii_ble_mesh_sync_model_group_subscriptions(btn_label_group.btn_label, 
                                            oxii_button_led_get_max_button());


    ble_mesh_tx_rx_msg_t node_rx_msg;
    check_alive_tick = pdTICKS_TO_MS(xTaskGetTickCount());

    while (1)
    {
        // Xử lý button
        oxii_button_command_t btn_tmp = oxii_button_led_get_command();
        if (btn_tmp.action == OXII_BUTTON_ACTION_SWITCH) {
            button_cmd.button_id = btn_tmp.button_id;
            button_cmd.button_state = btn_tmp.button_state;
            gateway[0].button_state = (button_cmd.button_id << 4) | (button_cmd.button_state & 0x0f);
            oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, gateway[0].button_state);
        } else if (btn_tmp.action == OXII_BUTTON_ACTION_HARD_RESET) {
            ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
            oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_NONE);
            oxii_database_write_is_hard_rst(OXII_HARD_RST_PREPARE);
            vTaskDelay(300 / portTICK_PERIOD_MS);
            esp_restart();
        }

        // Đồng bộ trạng thái nút nhấn
        if (!app_flags.is_sync_btn && is_mqtt_connected) {
            ESP_LOGW(TAG, "Đồng bộ trạng thái nút nhấn khi có yêu cầu");
            for (size_t i = 0; i < number_of_node; i++) {
                if (gateway[i].is_alive) {
                    oxii_mqtt_publish_mesh_switch_status(gateway[i].addr, gateway[i].button_state);
                }
            }

            app_flags.is_sync_btn = true;
        }
        
        // Kiểm tra node alive với adaptive timeout (tần suất kiểm tra giảm xuống)
        uint32_t check_interval = gateway_network_monitor.adaptive_timeout_interval / 2;  // Kiểm tra 2 lần trong timeout period
        if (pdTICKS_TO_MS(xTaskGetTickCount()) - check_alive_tick > check_interval) {
            check_alive_tick = pdTICKS_TO_MS(xTaskGetTickCount());
            
            // Cập nhật giám sát sức khỏe mạng
            update_network_health_score();
            
            app_process_timer_check_nodes();
        }

        // Nhận dữ liệu từ BLE mesh
        if (xQueueReceive(mesh_msg_queue, &node_rx_msg, pdMS_TO_TICKS(10))) {
            if (node_rx_msg.role == OXII_BLE_MESH_ROLE_MOBILE_APP) {
                // ✅ Bỏ comment để xử lý lệnh từ mobile app
                app_parse_mesh_json_data((char *)node_rx_msg.data, node_rx_msg.length);
            } else {
                if (!process_tid_message(&node_rx_msg)) {
                    ESP_LOGW(TAG, "TID không được hỗ trợ: %d", node_rx_msg.data[0]);
                }
            } 
        }

        // Xử lý retry với rate limiting tối đa 30 retry/giây
        handle_node_retry_rate_limited();
    }
}

static void app_publish_init_data(void)
{
    // Gửi thông tin wifi
    oxii_wifi_ap_info_t ap_info = {0};
    ap_info = oxii_wifi_manager_get_info_ap();
    oxii_mqtt_publish_ap_info(ap_info.ssid, ap_info.mac, ap_info.ip);
    oxii_mqtt_publish_rssi(ap_info.rssi);
    oxii_mqtt_publish_mesh_confirm_provision_state(net_key, app_key, true);
    oxii_mqtt_publish_mesh_confirm_role(net_key, app_key, gateway[0].addr, gateway[0].role);
}

static void app_init_wifi_mqtt_task(void *args)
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
                                    app_mqtt_event_handler, NULL);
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

static int8_t app_remove_mesh_node(uint16_t addr) 
{
    int8_t idx = tid_check_mesh_node_exist(addr);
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
    tid_update_list_node_to_mqtt();
    
    return 0;
}


static void app_parse_mesh_json_data(char *json_string, size_t length)
{
    int ret = tid_json_get_tid_code(json_string, length);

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
                                oxii_button_led_set_command(j, (switch_state >> j) & 0x01, false);
                                vTaskDelay(pdMS_TO_TICKS(30));
                            }
                        }
                        oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, tid_data.cmd[i]);
                    } else {
                        // Điều khiển node con
                        int8_t is_node_exist = tid_check_mesh_node_exist(tid_data.addr[i]);
                        if (is_node_exist > 0) {
                            ESP_LOGW(TAG, "Điều khiển node %d : %d", tid_data.addr[i], tid_data.cmd[i]);
                            
                            uint8_t switch_id = (tid_data.cmd[i] >> 4) & 0x0f;
                            uint8_t switch_state = tid_data.cmd[i] & 0x0f;
                            
                            // Lưu lệnh cho từng nút riêng biệt
                            for (uint8_t btn_idx = 0; btn_idx < 4; btn_idx++) {
                                if ((switch_id >> btn_idx) & 0x01) {
                                    // Nút này được điều khiển
                                    uint8_t btn_command = ((1 << btn_idx) << 4) | ((switch_state >> btn_idx) & 0x01 ? (1 << btn_idx) : 0);
                                    gateway[is_node_exist].data_to_send[btn_idx] = btn_command;
                                    gateway[is_node_exist].retry_cnt[btn_idx] = RETRY_TX_MESH_NODE;
                                }
                            }
                            
                            oxii_mesh_tid_control_onoff_set(tid_data.addr[i], switch_id, switch_state);
                        } else {
                            ESP_LOGW(TAG, "Node %d không tồn tại", tid_data.addr[i]);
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

        case TID_CTRL_ONOFF_LABEL_SYNC: {
            oxii_mqtt_mesh_tid_setting_t tid_data = {0};
            if (oxii_parse_json_mesh_tid_setting_data(json_string, length, &tid_data)) {
                uint8_t label = tid_data.cmd[0];
                uint8_t state = tid_data.cmd[1];
                oxii_mesh_tid_control_onoff_label_sync(OXII_MESH_LABEL_GROUP_ADDR(label), label, state);
                vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(120, 150)));
                oxii_mesh_tid_control_onoff_label_sync(OXII_MESH_LABEL_GROUP_ADDR(label), label, state);
            } 
            break;
        }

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
                        
                        
 #if defined(OXII_SUPPORT_VOICE)
                        // Đồng bộ button labels cho voice
                        oxii_voice_sync_button_labels(btn_label_group.btn_label);
#endif
                        
                        ESP_LOGI(TAG, "Cập nhật nhãn %d cho nút %d", tid_data.cmd[0], tid_data.cmd[1]);
                    }
                } else {
                    ESP_LOGI(TAG, "Gửi cho %d lệnh cài nhãn %d cho nút %d", tid_data.addr, tid_data.cmd[0], tid_data.cmd[1]);
                    oxii_mesh_tid_control_onoff_label_set(tid_data.addr, tid_data.cmd[0], tid_data.cmd[1]);
                    vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(60, 80)));
                    oxii_mesh_tid_control_onoff_label_set(tid_data.addr, tid_data.cmd[0], tid_data.cmd[1]);
                }
            }
            break;
        }

        case TID_SYSTEM_CRONJOB_SET: {
            oxii_mqtt_mesh_tid_setting_t tid_data = {0};
            if (oxii_parse_json_mesh_tid_setting_data(json_string, length, &tid_data)) {
                // Nếu gửi cho gateway
                if (tid_data.addr == gateway[0].addr) {
                    handle_mesh_set_cronjob((const char*)tid_data.cmd, tid_data.cmd_length);
                } else {
                    oxii_mesh_tid_mesh_send_cmd_from_mqtt(tid_data.addr, TID_SYSTEM_CRONJOB_SET, 
                                                          (uint8_t*)tid_data.cmd, tid_data.cmd_length);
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

// ============== TRIỂN KHAI CÁC HÀM RATE LIMITING ==============

// Đổ thêm token theo thời gian
static void refill_retry_tokens(void) {
    uint32_t current_time = xTaskGetTickCount();
    
    // Refill 1 token mỗi 33ms
    if ((current_time - retry_rate_limiter.last_refill_time) >= pdMS_TO_TICKS(TOKEN_REFILL_INTERVAL)) {
        if (retry_rate_limiter.tokens < retry_rate_limiter.max_tokens) {
            retry_rate_limiter.tokens++;
        }
        retry_rate_limiter.last_refill_time = current_time;
    }
    
    // Reset bộ đếm mỗi giây để monitor
    if ((current_time - retry_rate_limiter.last_reset_time) >= pdMS_TO_TICKS(1000)) {
        ESP_LOGD(TAG, "📊 Tốc độ retry: %lu/30 tokens đã dùng", 
                retry_rate_limiter.tokens_used_this_sec);
        retry_rate_limiter.tokens_used_this_sec = 0;
        retry_rate_limiter.last_reset_time = current_time;
    }
}

// Tiêu thụ token để gửi retry
static bool consume_retry_token(void) {
    refill_retry_tokens();
    
    if (retry_rate_limiter.tokens > 0) {
        retry_rate_limiter.tokens--;
        retry_rate_limiter.tokens_used_this_sec++;
        return true;
    }
    
    ESP_LOGD(TAG, "🚫 Đạt giới hạn tốc độ - retry được xếp hàng");
    return false;
}

// Thêm retry vào hàng đợi
static bool enqueue_retry(uint16_t addr, uint8_t btn_id, uint8_t btn_state, uint8_t priority) {
    if (queue_count >= RETRY_QUEUE_SIZE) {
        ESP_LOGW(TAG, "⚠️ Hàng đợi retry đầy - bỏ item cũ nhất");
        // Loại bỏ item priority thấp nhất
        queue_head = (queue_head + 1) % RETRY_QUEUE_SIZE;
        queue_count--;
    }
    
    retry_queue[queue_tail] = (retry_queue_item_t){
        .node_addr = addr,
        .button_id = btn_id,
        .button_state = btn_state,
        .priority = (retry_priority_t)priority,
        .timestamp = xTaskGetTickCount(),
        .attempt_count = 1
    };
    
    queue_tail = (queue_tail + 1) % RETRY_QUEUE_SIZE;
    queue_count++;
    
    return true;
}

// Lấy retry với ưu tiên cao nhất
static bool dequeue_retry(retry_queue_item_t *item) {
    if (queue_count == 0) return false;
    
    // Tìm item có ưu tiên cao nhất
    uint8_t best_idx = queue_head;
    retry_priority_t best_priority = retry_queue[queue_head].priority;
    
    for (uint8_t i = 0; i < queue_count; i++) {
        uint8_t idx = (queue_head + i) % RETRY_QUEUE_SIZE;
        if (retry_queue[idx].priority > best_priority) {
            best_priority = retry_queue[idx].priority;
            best_idx = idx;
        }
    }
    
    *item = retry_queue[best_idx];
    
    // Loại bỏ item bằng cách dịch chuyển
    if (best_idx != queue_head) {
        for (uint8_t i = best_idx; i != queue_head; i = (i == 0) ? RETRY_QUEUE_SIZE - 1 : i - 1) {
            uint8_t prev_idx = (i == 0) ? RETRY_QUEUE_SIZE - 1 : i - 1;
            retry_queue[i] = retry_queue[prev_idx];
        }
    }
    
    queue_head = (queue_head + 1) % RETRY_QUEUE_SIZE;
    queue_count--;
    
    return true;
}

// Xử lý retry với rate limiting
static void process_rate_limited_retry(void) {
    static uint32_t last_process_time = 0;
    uint32_t current_time = xTaskGetTickCount();
    
    // Xử lý mỗi 50ms để phân bố đều
    if ((current_time - last_process_time) < pdMS_TO_TICKS(50)) {
        return;
    }
    last_process_time = current_time;
    
    // Xử lý tối đa 2 retry mỗi cycle (50ms * 2 = 40/s max)
    for (uint8_t processed = 0; processed < 2 && queue_count > 0; processed++) {
        if (!consume_retry_token()) {
            ESP_LOGD(TAG, "🚫 Hết token - %d items đang chờ", queue_count);
            break;  // Hết token, chờ refill
        }
        
        retry_queue_item_t retry_item;
        if (dequeue_retry(&retry_item)) {
            // Kiểm tra node còn sống không
            int8_t node_idx = tid_check_mesh_node_exist(retry_item.node_addr);
            if (node_idx == -1 || !gateway[node_idx].is_alive) {
                ESP_LOGD(TAG, "🔴 Bỏ qua retry - node %d đã chết", retry_item.node_addr);
                continue;
            }
            
            // Gửi retry
            oxii_mesh_tid_control_onoff_set(retry_item.node_addr, 
                                           retry_item.button_id, 
                                           retry_item.button_state);
            
            ESP_LOGI(TAG, "🔄 Retry với rate limit: Node %d, Nút %d, Trạng thái %d (Ưu tiên %d)", 
                    retry_item.node_addr, retry_item.button_id, retry_item.button_state,
                    retry_item.priority);
            
            // Delay nhỏ giữa các retry
            vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(20, 40)));
        }
    }
}

// Xử lý retry chính với rate limiting
static void handle_node_retry_rate_limited(void) {
    static uint32_t retry_check_tick = 0;
    uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
    
    // Kiểm tra retry mỗi 2 giây thay vì 1 giây
    if (current_time - retry_check_tick > 2000) {
        
        for (size_t i = 1; i < number_of_node; i++) {
            if (!gateway[i].is_alive) {
                // Xóa retry counter cho node chết
                for (uint8_t btn_idx = 0; btn_idx < 4; btn_idx++) {
                    if (gateway[i].retry_cnt[btn_idx] > 0) {
                        gateway[i].retry_cnt[btn_idx] = 0;
                        ESP_LOGD(TAG, "🔴 Node %d chết, dừng retry nút %d", 
                                gateway[i].addr, btn_idx + 1);
                    }
                }
                continue;
            }
            
            // Xếp hàng retry thay vì gửi ngay
            for (uint8_t btn_idx = 0; btn_idx < 4; btn_idx++) {
                if (gateway[i].retry_cnt[btn_idx] > 0) {
                    gateway[i].retry_cnt[btn_idx]--;
                    
                    uint8_t switch_id = (gateway[i].data_to_send[btn_idx] >> 4) & 0x0f;
                    uint8_t switch_state = gateway[i].data_to_send[btn_idx] & 0x0f;
                    
                    // Xác định mức ưu tiên
                    uint8_t priority = RETRY_PRIORITY_NORMAL;
                    if (gateway[i].retry_cnt[btn_idx] == 0) {
                        priority = RETRY_PRIORITY_HIGH;  // Lần thử cuối
                    }
                    
                    // Xếp hàng thay vì gửi ngay
                    enqueue_retry(gateway[i].addr, switch_id, switch_state, priority);
                    
                    ESP_LOGD(TAG, "🎯 Xếp hàng retry: Node %d, Nút %d (còn lại: %d)", 
                            gateway[i].addr, btn_idx + 1, gateway[i].retry_cnt[btn_idx]);
                }
            }
        }
        
        retry_check_tick = current_time;
    }
    
    // Xử lý hàng đợi retry với rate limiting
    process_rate_limited_retry();
}

// ============== TRIỂN KHAI CÁC HÀM HỖ TRỢ SỰ KIỆN MQTT ==============
static void app_mqtt_event_handler(void* handler_args,
                                     esp_event_base_t base,
                                     int32_t event_id, 
                                     void* event_data)
{
    switch (event_id)
    {
        // ============== SỰ KIỆN KẾT NỐI ==============
        case OXII_MQTT_EVT_CONNECTED: {
            handle_mqtt_connected();
            break;
        }

        case OXII_MQTT_EVT_DISCONNECTED: {
            handle_mqtt_disconnected();
            break;
        }

        // ============== SỰ KIỆN ĐIỀU KHIỂN THIẾT BỊ ==============
        case OXII_MQTT_EVT_SWITCH_CONTROL: {
            uint8_t value = *((uint8_t *)event_data);
            handle_switch_control(value);
            break;
        }

        case OXII_MQTT_EVT_LOCK_TOUCH: {
            uint8_t value = *((uint8_t *)event_data);
            handle_lock_touch(value);
            break;
        }

        // ============== SỰ KIỆN QUẢN LÝ MESH ==============
        case OXII_MQTT_EVT_MESH_GET_LIST_NODE:
            tid_update_list_node_to_mqtt();
            break;

        case OXII_MQTT_EVT_MESH_COMMAND_TID: {
            oxii_mqtt_event_data_t* evt_payload = (oxii_mqtt_event_data_t*)event_data;
            app_parse_mesh_json_data((char*)evt_payload->data, evt_payload->len);
            break;
        }

        // ============== SỰ KIỆN KHÔNG SỬ DỤNG/DỰ TRỮ ==============
        case OXII_MQTT_EVT_SWITCH_WAKEUP:
        case OXII_MQTT_EVT_WIFI_REPEATER:
            ESP_LOGD(TAG, "📢 Sự kiện MQTT không sử dụng: %ld", event_id);
            break;

        default:
            ESP_LOGW(TAG, "❓ Sự kiện MQTT không xác định: %ld", event_id);
            break;
    }
}

static void handle_mqtt_connected(void)
{
    if (!app_flags.is_publish_data_init) {
        app_publish_init_data();
        app_flags.is_publish_data_init = true;
    }
    
    // Chỉ bật Cronjob khi đã kết nối
    if (!app_flags.is_cronjob_started) {                                  
        app_flags.is_cronjob_started = true;
        xTaskCreatePinnedToCore(app_cronjob_task, 
                        "app_cronjob_task", 
                        1024*3, NULL, 5, NULL, 1);
    }
    
    is_mqtt_connected = true;
    ESP_LOGI(TAG, "🟢 MQTT Connected - Services started");
}

static void handle_mqtt_disconnected(void)
{
    is_mqtt_connected = false;
    app_flags.is_sync_btn = false;
    app_flags.is_sync_node_to_mqtt = false;
    ESP_LOGW(TAG, "🔴 MQTT Disconnected - Reset sync flags");
}

static void handle_switch_control(uint8_t value)
{
    uint8_t sw_id = (value >> 4) & 0x0f;
    uint8_t sw_state = (value & 0x0f);
    
    // Cập nhật trạng thái của chính nó
    if (sw_state) {
        gateway[0].button_state |= (1 << (sw_id-1));
    } else {
        gateway[0].button_state &= ~(1 << (sw_id-1));
    }
    
    oxii_button_led_set_switch_state(sw_id, sw_state);
    oxii_mqtt_publish_switch_status(sw_id, sw_state);
}

static void handle_lock_touch(uint8_t value)
{
    oxii_button_led_lock((bool)value);
    oxii_mqtt_publish_switch_lock(value);
}

static void handle_mesh_set_cronjob(const char* json_data, size_t length)
{
    oxii_cron_job_t new_cronjob = {0};
    bool ret = oxii_cronjob_parse_from_json(json_data, length, &new_cronjob);
    
    if (ret) {
        oxii_print_cronjob_data(&new_cronjob);
        
        if (new_cronjob.action == 3) {  // Lệnh xóa
            new_cronjob.schedule.enable = 0;
        }
        
        if (xSemaphoreTake(cronjob_semaphore, portMAX_DELAY) == pdTRUE) {
            oxii_cronjob_add_to_list(cronjob_list, &new_cronjob);
            oxii_cronjob_write_list_to_database(cronjob_list);
            xSemaphoreGive(cronjob_semaphore);
        }
        
        ESP_LOGI(TAG, "📅 Cronjob %s: idx=%d", 
                new_cronjob.action == 3 ? "DELETED" : "SET", new_cronjob.index);
        
        oxii_mqtt_publish_mesh_confirm_tid(gateway[0].addr, TID_SYSTEM_CRONJOB_SET, 0);
    }
}

