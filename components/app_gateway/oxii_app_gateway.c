#include "oxii_app_gateway.h"
#include "handle_tid.h"
#include "oxii_network_config.h"
#include "esp_heap_caps.h"
#include "oxii_ble_manager.h"
#include "oxii_ota_manager.h"
#include "oxii_ir_remote.h"
#include "oxii_database.h"
#include <stdlib.h>
#include <string.h>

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
static void handle_switch_control_element(uint8_t value);
static void handle_lock_touch(uint8_t value);
static void handle_ota_update(oxii_mqtt_event_data_t* evt_payload);
static void handle_mesh_wifi_wakeup(oxii_mqtt_event_data_t* evt_payload);
static void handle_mesh_info(oxii_mqtt_event_data_t* evt_payload);

// ============== CÁC HÀM HỖ TRỢ SỰ KIỆN WIFI WAKEUP ==============
static void oxii_wifi_wakeup(uint16_t addr, uint8_t wifi_wakeup);

// ============== CÁC HÀM HỖ TRỢ SỰ KIỆN IR ==============
static void handle_ir_save_non_ac(oxii_mqtt_event_data_t* evt_payload);
static void handle_ir_save_ac(oxii_mqtt_event_data_t* evt_payload);
static void handle_ir_send_non_ac(oxii_mqtt_event_data_t* evt_payload);
static void handle_ir_send_ac(oxii_mqtt_event_data_t* evt_payload);

// ============== CÁC HÀM HỖ TRỢ SỰ KIỆN BLUETOOTH ==============
static void bluetooth_monitor_task(void *args);
static void send_mesh_command_with_limit(uint16_t addr, uint8_t label, uint8_t state);

// ============== ĐỊNH NGHĨA CHO RATE LIMITING ==============
#define MAX_RETRY_PER_SECOND    50  // Tăng từ 30 lên 50 để handle burst traffic
#define TOKEN_REFILL_INTERVAL   20  // 20ms = 1000ms/50 tokens (giảm từ 33ms)
#define RETRY_QUEUE_SIZE        100 // Tăng từ 60 lên 100 để handle larger networks

// Mức độ ưu tiên cho retry
typedef enum {
    RETRY_PRIORITY_LOW = 0,
    RETRY_PRIORITY_NORMAL = 1,
    RETRY_PRIORITY_HIGH = 2,
    RETRY_PRIORITY_CRITICAL = 3
} retry_priority_t;

// Cấu trúc Rate Limiter được cập nhật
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
static void schedule_smart_retry_all_command(uint8_t target_state, uint32_t delay_ms);
static void schedule_smart_retry_onoff_set(uint16_t addr, uint8_t switch_id, uint8_t switch_state, uint32_t delay_ms);
static void schedule_smart_retry_label_set(uint16_t addr, uint8_t label, uint8_t button_id, uint32_t delay_ms);
static void process_smart_retry_command(void);
static void schedule_smart_retry_label_sync(uint16_t addr, uint8_t label, uint8_t state, uint32_t delay_ms);



// ============== BIẾN QUẢN LÝ TRẠNG THÁI HỆ THỐNG ==============
static struct {
    bool is_publish_data_init;
    bool is_sync_btn;
    bool is_sync_node_to_mqtt;
    bool is_cronjob_started;
    } app_flags = {0};

// ============== BIẾN QUẢN LÝ RATE LIMITING ==============
static rate_limiter_t retry_rate_limiter = {
    .tokens = 50,           // Tăng từ 30 lên 50
    .max_tokens = 50,       // Tăng từ 30 lên 50
    .last_refill_time = 0,
    .tokens_used_this_sec = 0,
    .last_reset_time = 0
};

static retry_queue_item_t retry_queue[RETRY_QUEUE_SIZE];
static uint8_t queue_head = 0;
static uint8_t queue_tail = 0;
static uint8_t queue_count = 0;

static oxii_device_info_t *device_info = NULL;

// ============== BIẾN QUẢN LÝ BLE MESH (SỬ DỤNG CONFIG MỚI) ==============
#define GATEWAY_TIME_TO_CHECK_ALIVE   OXII_GATEWAY_NODE_TIMEOUT_FIXED_MS    // 30 phút timeout cố định
#define COUNTER_TO_CHECK_ALIVE        OXII_GATEWAY_TIMEOUT_COUNT_THRESHOLD  // 1 lần timeout để loại node
#define RETRY_TX_MESH_NODE            4         // Số lần gửi lại lệnh tới node
#define RETRY_TX_MESH_NODE_TIME       1000  // 1s
#define RETRY_INTERVAL_MS             100         // Khoảng cách giữa các lệnh retry
#define MAX_RETRY_PER_CYCLE           5         // Số lệnh retry tối đa trong 1 chu kỳ

// Hệ thống timeout thích ứng cho mạng lớn (SỬ DỤNG CONFIG MỚI)
#define LARGE_NETWORK_THRESHOLD      OXII_LARGE_NETWORK_THRESHOLD           // 10+ nodes = mạng lớn
#define MAX_NETWORK_SIZE             OXII_MAX_NETWORK_SIZE                  // 100 nodes tối đa
#define ADAPTIVE_TIMEOUT_BASE        OXII_GATEWAY_NODE_TIMEOUT_FIXED_MS     // 30 phút timeout cơ bản
#define ADAPTIVE_TIMEOUT_MAX         OXII_GATEWAY_NODE_TIMEOUT_FIXED_MS     // Giữ cố định 30 phút

// Giám sát mạng và các tham số thích ứng
static struct {
    uint8_t current_network_size;
    uint32_t last_network_update;
    uint32_t adaptive_timeout_interval;
    bool is_large_network_mode;
    uint8_t network_health_score;  // 0-100
} gateway_network_monitor = {1, 0, GATEWAY_TIME_TO_CHECK_ALIVE, false, 100};


// Monitor task
static void bluetooth_monitor_task(void *pvParameters) {
    while (1) {
        if (!oxii_ble_manager_is_bluetooth_healthy()) {
            ESP_LOGW("MONITOR", "Bluetooth unhealthy detected");
            oxii_ble_manager_reset_bt_controller_only();
        }
        
        vTaskDelay(pdMS_TO_TICKS(2000)); // Check mỗi 2 giây
    }
}

// Tính timeout cố định 30 phút theo yêu cầu (đơn giản hóa)
static uint32_t calculate_adaptive_timeout(uint8_t network_size, uint8_t health_score)
{
    // Sử dụng timeout cố định 30 phút theo yêu cầu
    uint32_t base_timeout = OXII_GATEWAY_NODE_TIMEOUT_FIXED_MS;
    
    // Đánh dấu mạng lớn để logging và monitoring
    if (network_size >= LARGE_NETWORK_THRESHOLD) {
        gateway_network_monitor.is_large_network_mode = true;
        if (OXII_NETWORK_TIMING_DEBUG) {
            ESP_LOGI(TAG, "🌐 Large network mode: %lu ms fixed timeout (size=%d, health=%d)", 
                base_timeout, network_size, health_score);
        }
    } else {
        gateway_network_monitor.is_large_network_mode = false;
        if (OXII_NETWORK_TIMING_DEBUG) {
            ESP_LOGI(TAG, "🏠 Normal network mode: %lu ms fixed timeout (size=%d, health=%d)", 
                    base_timeout, network_size, health_score);
        }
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
static uint32_t startup_timer_tick = 0;  // Timer để gửi node list sau 10s khởi động

// ============== BIẾN QUẢN LÝ CRONJOB ==============
static oxii_cron_job_t cronjob_list[OXII_CRONJOB_MAX_LENGTH];
static SemaphoreHandle_t cronjob_semaphore = NULL;

// ============== BIẾN QUẢN LÝ BUTTON VÀ LABEL ==============
oxii_button_label_group_t btn_label_group;

// ============== TRIỂN KHAI CÁC HÀM ==============

void handle_mesh_set_cronjob(const char* json_data, size_t length);

// Helper function để lưu danh sách node vào flash database  
void save_node_list_to_database(void)
{
    oxii_database_node_of_gateway_t db_list = {0};
    
    // Copy data từ gateway array vào database structure
    db_list.num_of_node = number_of_node;
    for (uint8_t i = 0; i < number_of_node && i < 100; i++) {
        db_list.addr[i] = gateway[i].addr;
        db_list.role[i] = (uint8_t)gateway[i].role;
    }
    
    // Lưu vào flash database
    oxii_database_write_mesh_node_list(db_list);
    ESP_LOGI(TAG, "💾 Đã lưu danh sách %d nodes vào flash database", number_of_node);
}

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

    // ✅ Khởi tạo Network Quality Assessment
    oxii_network_quality_init();

    // ✅ Khởi tạo IR Remote module
    oxii_ir_remote_init();
    ESP_LOGI(TAG, "🔴 IR Remote initialized");

    cronjob_semaphore = xSemaphoreCreateMutex();
    xSemaphoreGive(cronjob_semaphore);

    node_prov = oxii_database_read_mesh_node_prov();

    // Đọc Cronjob
    oxii_cronjob_get_list_from_database(cronjob_list);
    
    // ✅ Debug: In danh sách cronjob sau khi đọc từ database
    ESP_LOGI(TAG, "📋 Danh sách cronjob sau khi đọc từ database:");
    for (size_t i = 0; i < OXII_CRONJOB_MAX_LENGTH; i++) {
        if (cronjob_list[i].schedule.enable) {
            ESP_LOGI(TAG, "  [%zu] Index=%d, Enable=%d, Time=%02d/%02d %02d:%02d", 
                    i, cronjob_list[i].index, cronjob_list[i].schedule.enable,
                    cronjob_list[i].schedule.month, cronjob_list[i].schedule.day,
                    cronjob_list[i].schedule.hour, cronjob_list[i].schedule.minute);
        }
    }

    // Tạo monitor task
    xTaskCreatePinnedToCore(bluetooth_monitor_task, "bt_monitor", 4096, NULL, 5, NULL, 1);

    // Khôi phục danh sách nodes từ flash database trước
    oxii_database_node_of_gateway_t db_list = oxii_database_read_mesh_node_list();
    ESP_LOGI(TAG, "💾 Database có %d nodes đã lưu từ lần trước", db_list.num_of_node);
    
    // Khởi tạo gateway (index 0) 
    gateway[0].is_alive = true;
    gateway[0].addr = node_prov.addr;
    gateway[0].role = OXII_BLE_MESH_ROLE_GATEWAY;
    gateway[0].timeout_cnt = 0;
    gateway[0].last_alive_time = pdTICKS_TO_MS(xTaskGetTickCount());

    oxii_common_hex_to_str(node_prov.net_key, sizeof(node_prov.net_key), net_key);
    oxii_common_hex_to_str(node_prov.app_key, sizeof(node_prov.app_key), app_key);
    
    ESP_LOGW(TAG, "🌐 Gateway khởi tạo: Addr=%d, NetKey=%s, AppKey=%s", 
             node_prov.addr, net_key, app_key);
    
    // Khôi phục danh sách nodes từ database nếu có
    if (db_list.num_of_node > 1) {  // > 1 vì gateway luôn ở index 0
        number_of_node = db_list.num_of_node;
        for (uint8_t i = 1; i < number_of_node && i < 100; i++) {
            gateway[i].addr = db_list.addr[i];
            gateway[i].role = (oxii_ble_mesh_role_t)db_list.role[i];
            gateway[i].is_alive = true;   // Assume alive, timeout logic sẽ update nếu không respond
            gateway[i].timeout_cnt = 0;
            gateway[i].last_alive_time = pdTICKS_TO_MS(xTaskGetTickCount());  // Set current time
            // Clear retry data
            memset(gateway[i].data_to_send, 0, sizeof(gateway[i].data_to_send));
            memset(gateway[i].retry_cnt, 0, sizeof(gateway[i].retry_cnt));
            
            ESP_LOGI(TAG, "📋 Khôi phục từ DB: Node %d - Addr=%d, Role=%d [ASSUMED ONLINE]", 
                    i, gateway[i].addr, gateway[i].role);
        }
        ESP_LOGW(TAG, "✅ Đã khôi phục %d nodes từ flash database (assumed online)", number_of_node - 1);
        ESP_LOGI(TAG, "⏳ Timeout logic sẽ tự động detect offline nodes trong 30 phút");
        
        // Log danh sách ngay sau khi khôi phục (không gửi MQTT vì chưa connected)
        ESP_LOGI(TAG, "📋 Node list sau khi khôi phục:");
        ESP_LOGI("Gateway", "Số lượng node trong mạng===============");
        for (uint8_t i = 0; i < number_of_node; i++) {
            const char* role_str = gateway[i].role == 1 ? "Gateway" :
                                  gateway[i].role == 2 ? "Sub Gateway" : "Node";
            ESP_LOGI("->", "%d. Addr: %d - %s [ONLINE]", i+1, gateway[i].addr, role_str);
        }
        ESP_LOGI("====", "Total: %d nodes (Tính cả gateway) ============", number_of_node);
    } else {
        number_of_node = 1;  // Chỉ có gateway
        ESP_LOGI(TAG, "🆕 Mạng mới - chỉ có Gateway, chờ nodes join...");
    }

    xTaskCreatePinnedToCore(app_init_wifi_mqtt_task, 
                            "app_init_wifi_mqtt_task", 
                            1024*10, NULL, 5, NULL, 1);

    vTaskDelay(pdMS_TO_TICKS(1500));
    
    btn_label_group = oxii_database_read_btn_label_group();
    oxii_ble_mesh_sync_model_group_subscriptions(btn_label_group.btn_label, 
                                            oxii_button_led_get_max_button());

    ble_mesh_tx_rx_msg_t node_rx_msg;
    check_alive_tick = pdTICKS_TO_MS(xTaskGetTickCount());
    startup_timer_tick = pdTICKS_TO_MS(xTaskGetTickCount());  // Khởi tạo startup timer

    while (1)
    {
        // Xử lý button
        oxii_button_command_t btn_tmp = oxii_button_led_get_command();
        if (btn_tmp.action == OXII_BUTTON_ACTION_SWITCH) {
            button_cmd.button_id = btn_tmp.button_id;
            button_cmd.button_state = btn_tmp.button_state;
            button_cmd.btn_id = btn_tmp.btn_id;
            button_cmd.btn_state = btn_tmp.btn_state;
            gateway[0].button_state = (button_cmd.button_id << 4) | (button_cmd.button_state & 0x0f);
            
            // Phân biệt voice combined vs single button press
            uint8_t button_count = __builtin_popcount(button_cmd.button_id);
            if (button_count > 1) {
                ESP_LOGI(TAG, "🎤 Voice combined MQTT: %d buttons, ID=0x%02X, State=0x%02X, Final=0x%02X", 
                        button_count, button_cmd.button_id, button_cmd.button_state, gateway[0].button_state);
            } else {
                ESP_LOGD(TAG, "👆 Single button MQTT: Button %d, State=%d, Final=0x%02X", 
                        button_cmd.button_id, button_cmd.button_state & 0x01, gateway[0].button_state);
            }
        
            oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, gateway[0].button_state);

            // Đồng bộ trạng thái nút nhấn cho group linked device
            for (int i = 0; i < oxii_button_led_get_max_button(); i++) {   
                if (btn_label_group.btn_group[button_cmd.btn_id - 1][i] != 0 && btn_label_group.btn_group[button_cmd.btn_id - 1][i] >= OXII_MESH_GROUP_ADDR_LINKED_DEVICE) {
                    ESP_LOGW(TAG, "🔍 btn_label_group.btn_group[%d][%d]: %d", button_cmd.btn_id - 1, i, btn_label_group.btn_group[button_cmd.btn_id - 1][i]);
                    oxii_mesh_tid_control_onoff_group_sync(btn_label_group.btn_group[button_cmd.btn_id - 1][i], 
                        btn_label_group.btn_group[button_cmd.btn_id - 1][i], button_cmd.btn_state);
                }
            }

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
        
        // Kiểm tra node alive với interval cố định từ config mới
        uint32_t check_interval = OXII_GATEWAY_CHECK_INTERVAL_MS;  // 7.5 phút theo config
        if (pdTICKS_TO_MS(xTaskGetTickCount()) - check_alive_tick > check_interval) {
            check_alive_tick = pdTICKS_TO_MS(xTaskGetTickCount());
            
            // Cập nhật giám sát sức khỏe mạng
            update_network_health_score();
            
            app_process_timer_check_nodes();
            
            if (OXII_NETWORK_HEALTH_DEBUG) {
                ESP_LOGI(TAG, "📊 Node health check: interval=%lu min, network_size=%d, health=%d%%",
                        OXII_MS_TO_MINUTES(check_interval), 
                        gateway_network_monitor.current_network_size,
                        gateway_network_monitor.network_health_score);
            }
        }

        // Gửi danh sách node lên MQTT sau khởi động (với nhiều lần thử)
        static bool startup_node_list_sent = false;
        static uint8_t startup_attempt_count = 0;
        
        // Gửi lần đầu sau 10s, sau đó thử lại mỗi 15s nếu chỉ có Gateway
        uint32_t startup_elapsed = pdTICKS_TO_MS(xTaskGetTickCount()) - startup_timer_tick;
        if (!startup_node_list_sent && startup_elapsed > 10000 + (startup_attempt_count * 15000)) {
            if (is_mqtt_connected) {
                ESP_LOGW(TAG, "📤 Gửi danh sách node lên server (lần %d, sau %lu s khởi động)", 
                        startup_attempt_count + 1, startup_elapsed / 1000);
                tid_update_list_node_to_mqtt();
                
                startup_attempt_count++;
                
                // Dừng thử sau 3 lần hoặc khi có nodes
                if (startup_attempt_count >= 3 || number_of_node > 1) {
                    startup_node_list_sent = true;
                    ESP_LOGI(TAG, "✅ Hoàn tất gửi startup node list: %d nodes found", number_of_node);
                }
            }
        }

        // Heap monitoring mỗi 10 giây
        static uint32_t heap_monitor_tick = 0;
        if (pdTICKS_TO_MS(xTaskGetTickCount()) - heap_monitor_tick > 10000) {  // 10s
            heap_monitor_tick = pdTICKS_TO_MS(xTaskGetTickCount());
            
            uint32_t free_heap = esp_get_free_heap_size();
            uint32_t min_free_heap = esp_get_minimum_free_heap_size();
            uint32_t largest_free_block = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
            uint32_t free_internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
            
            ESP_LOGI(TAG, "🧠 Heap: Free=%lu KB, Min=%lu KB, Largest=%lu KB, Internal=%lu KB, Nodes=%d", 
                    free_heap / 1024, min_free_heap / 1024, largest_free_block / 1024, 
                    free_internal / 1024, number_of_node-1);
                    
            // Warning nếu heap thấp
            if (free_heap < 50*1024) {  // < 50KB
                ESP_LOGW(TAG, "⚠️ LOW HEAP WARNING: Only %lu KB free!", free_heap / 1024);
            }
        }

        // ✅ Network Quality Assessment mỗi 30 giây  
        static uint32_t network_quality_tick = 0;
        if (pdTICKS_TO_MS(xTaskGetTickCount()) - network_quality_tick > 30000) {  // 30s
            network_quality_tick = pdTICKS_TO_MS(xTaskGetTickCount());
            
            // Cập nhật metrics từ hệ thống hiện tại
            oxii_wifi_ap_info_t wifi_info = oxii_wifi_manager_get_info_ap();
            oxii_network_quality_set_wifi_metrics(wifi_info.rssi, wifi_info.ip[0] != 0);
            
            // Tính toán mesh metrics
            uint8_t nodes_online = 0;
            // uint32_t total_response_time = 0;  // Future use
            // uint8_t response_count = 0;        // Future use
            
            for (size_t i = 1; i < number_of_node; i++) {
                if (gateway[i].is_alive) {
                    nodes_online++;
                }
            }
            
            // Estimate success rate từ retry statistics
            uint8_t success_rate = 85; // Placeholder - có thể tính từ retry rates
            uint16_t avg_response_ms = 800; // Placeholder - có thể track actual response times
            
            oxii_network_quality_set_mesh_metrics(nodes_online, number_of_node - 1, 
                                                 avg_response_ms, success_rate);
            
            // Cập nhật assessment
            oxii_network_quality_update();
            
            // In report mỗi 5 phút (10 cycles * 30s = 300s)
            static uint8_t quality_report_cycles = 0;
            quality_report_cycles++;
            if (quality_report_cycles >= 10) {
                quality_report_cycles = 0;
                oxii_network_quality_print_report();
            }
        }

        // Nhận dữ liệu từ BLE mesh
        if (xQueueReceive(mesh_msg_queue, &node_rx_msg, pdMS_TO_TICKS(10))) {
            if (node_rx_msg.role == OXII_BLE_MESH_ROLE_MOBILE_APP) {
                app_parse_mesh_json_data((char *)node_rx_msg.data, node_rx_msg.length);
            } else {
                if (!process_tid_message(&node_rx_msg)) {
                    ESP_LOGW(TAG, "TID không được hỗ trợ: %d", node_rx_msg.data[0]);
                }
            } 
        }

        // Xử lý retry với rate limiting tối đa 50 retry/giây (optimized)
        handle_node_retry_rate_limited();
        
        // Xử lý smart retry cho mesh commands
        process_smart_retry_command();

        // Xử lý pending MQTT batches để tránh spam
        tid_process_batched_mqtt();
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
            .task_stack_size = 12*1024,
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
    
    // Lưu danh sách node vào flash database  
    save_node_list_to_database();
    
    // Cập nhật lên MQTT
    tid_update_list_node_to_mqtt();
    
    return 0;
}


static void app_parse_mesh_json_data(char *json_string, size_t length)
{
    int ret = tid_json_get_tid_code(json_string, length);

    switch (ret) {
        case TID_CTRL_ONOFF_SET: {
            ESP_LOGW(TAG, "🔄 Nhận lệnh điều khiển ONOFF SET");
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
                                // oxii_button_led_set_command(j, (switch_state >> j) & 0x01, false);
                                vTaskDelay(pdMS_TO_TICKS(30));
                            }
                        }
                        oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, tid_data.cmd[i]);
                    } else {
                        // Điều khiển node con với smart retry
                        int8_t is_node_exist = tid_check_mesh_node_exist(tid_data.addr[i]);
                        if (is_node_exist > 0) {
                            ESP_LOGW(TAG, "Điều khiển node %d : 0x%02X", tid_data.addr[i], tid_data.cmd[i]);
                            
                            uint8_t switch_id = (tid_data.cmd[i] >> 4) & 0x0f;
                            uint8_t switch_state = tid_data.cmd[i];
                            
                            // Gửi lệnh 3 lần
                            oxii_mesh_tid_control_onoff_set(tid_data.addr[i], switch_id, switch_state);
                            vTaskDelay(pdMS_TO_TICKS(50));
                            oxii_mesh_tid_control_onoff_set(tid_data.addr[i], switch_id, switch_state);
                            vTaskDelay(pdMS_TO_TICKS(50));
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
            ESP_LOGW(TAG, "🟢 Executing ON ALL command");
            
            // Gửi group command 1 lần với enhanced transmission
            oxii_mesh_tid_control_onoff_on_off_all(TID_CTRL_ONOFF_ON_ALL, OXII_MESH_GROUP_ADDR_ALL);
            
            // Schedule smart retry check sau 2 giây
            schedule_smart_retry_all_command(0xFF, 1000); // 0xFF = ON ALL
            
            gateway[0].button_state |= 0x0F;
            for (size_t j = 1; j <= oxii_button_led_get_max_button(); j++) {
                oxii_button_led_set_switch_state(j, 1);
                vTaskDelay(pdMS_TO_TICKS(30));
            }
            
            // Publish gateway status immediately
            oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, gateway[0].button_state);
            
            ESP_LOGI(TAG, "✅ ON ALL sent to %d nodes (smart retry scheduled)", number_of_node - 1);
            break;
        }
            
        case TID_CTRL_ONOFF_OFF_ALL: {
            ESP_LOGW(TAG, "🔴 Executing OFF ALL command");
            
            // Gửi group command 1 lần với enhanced transmission
            oxii_mesh_tid_control_onoff_on_off_all(TID_CTRL_ONOFF_OFF_ALL, OXII_MESH_GROUP_ADDR_ALL);
            
            // Schedule smart retry check sau 2 giây
            schedule_smart_retry_all_command(0x00, 1000); // 0x00 = OFF ALL
            
            gateway[0].button_state &= 0xF0;
            for (size_t j = 1; j <= oxii_button_led_get_max_button(); j++) {
                oxii_button_led_set_switch_state(j, 0);
                vTaskDelay(pdMS_TO_TICKS(30));
            }
            
            // Publish gateway status immediately
            oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, gateway[0].button_state);
            
            ESP_LOGI(TAG, "✅ OFF ALL sent to %d nodes (smart retry scheduled)", number_of_node - 1);
            break;
        }

        case TID_CTRL_ONOFF_LABEL_SYNC: {
            ESP_LOGW(TAG, "🔄 Nhận lệnh đồng bộ label sync");
            oxii_mqtt_mesh_tid_setting_t tid_data = {0};
            if (oxii_parse_json_mesh_tid_setting_data(json_string, length, &tid_data)) {
                uint8_t label = tid_data.cmd[0];
                uint8_t state = tid_data.cmd[1];
                
                // Gửi lệnh 1 lần với rate limiting và schedule smart retry
                send_mesh_command_with_limit(OXII_MESH_LABEL_GROUP_ADDR(label), label, state);
                schedule_smart_retry_label_sync(OXII_MESH_LABEL_GROUP_ADDR(label), label, state, 5000);
            } 
            break;
        }

        case TID_CTRL_ONOFF_LABEL_SET: {
            ESP_LOGW(TAG, "🔄 Nhận lệnh đồng bộ label set");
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
                    ESP_LOGI(TAG, "Gửi cho %d lệnh cài nhãn %d cho nút %d (smart retry enabled)", tid_data.addr, tid_data.cmd[0], tid_data.cmd[1]);
                    
                    // Gửi lệnh 1 lần và schedule smart retry  
                    oxii_mesh_tid_control_onoff_label_set(tid_data.addr, tid_data.cmd[0], tid_data.cmd[1]);
                    schedule_smart_retry_label_set(tid_data.addr, tid_data.cmd[0], tid_data.cmd[1], 5000);
                }
            }
            break;
        }

        case TID_SYSTEM_CRONJOB_SET: {
            oxii_mqtt_mesh_tid_setting_t tid_data = {0};
            if (oxii_parse_json_mesh_tid_setting_data(json_string, length, &tid_data)) {
                // Nếu gửi cho gateway
                if (tid_data.addr == gateway[0].addr) {
                    // ✅ Sử dụng hàm từ handle_tid.h
                    handle_mesh_set_cronjob((const char*)tid_data.cmd, tid_data.cmd_length);
                } else {
                    oxii_mesh_tid_mesh_send_cmd_from_mqtt(tid_data.addr, TID_SYSTEM_CRONJOB_SET, 
                                                          (uint8_t*)tid_data.cmd, tid_data.cmd_length);
                }
            }
            break;
        }

        case TID_CTRL_ONOFF_GROUP_SYNC_ELEMENT: {
            ESP_LOGW(TAG, "🔄 Nhận lệnh đồng bộ group sync element");
            oxii_mqtt_mesh_tid_setting_t tid_data = {0};
            if (oxii_parse_json_mesh_tid_setting_data(json_string, length, &tid_data)) {
                // Điều khiển node con với smart retry
                int8_t is_node_exist = tid_check_mesh_node_exist(tid_data.addr);
                if (is_node_exist > 0) {
                    ESP_LOGW(TAG, "Điều khiển node %d : 0x%02X (smart retry enabled)", tid_data.addr, tid_data.cmd[0]);

                    uint8_t switch_id = (tid_data.cmd[0] >> 4) & 0x0f;
                    uint8_t switch_state = tid_data.cmd[0];
                    
                    // Gửi lệnh 1 lần và schedule smart retry
                    oxii_mesh_tid_control_onoff_set(tid_data.addr, switch_id, switch_state);
                    schedule_smart_retry_onoff_set(tid_data.addr, switch_id, switch_state, 1500);
                    
                } else {
                    ESP_LOGW(TAG, "Node %d không tồn tại", tid_data.addr);
                }
            }
        }
            
        default:
            break;
    }
}

static void app_cronjob_task(void *args)
{
    ESP_LOGI(TAG, "⏰ Cronjob task đã khởi động");
    
    // SNTP monitoring variables
    static uint8_t sntp_check_cycles = 0;
    static uint8_t sntp_retry_count = 0;
    const uint8_t SNTP_MAX_RETRIES = 3;     // Tối đa 3 retry attempts
    
    while (1)
    {
        vTaskDelay(30000 / portTICK_PERIOD_MS);  // Đồng bộ với Node 31s - chu kỳ 30s để lệch tối đa 30s
        
        // ✅ Debug: In log mỗi 30 giây để kiểm tra task chạy
        ESP_LOGI(TAG, "⏰ Gateway cronjob task đang chạy - kiểm tra cronjob...");

        // =============== SNTP MONITORING SECTION ===============
        sntp_check_cycles++;
        if (sntp_check_cycles >= 2) { // Check mỗi 2 cycles = 1 phút (30s x 2)
            sntp_check_cycles = 0;
            
            // Check SNTP status
            if (!oxii_rtc_time_is_sntp_synced() && sntp_retry_count < SNTP_MAX_RETRIES) {
                ESP_LOGW(TAG, "⚠️ SNTP chưa sync sau 1 phút, retry lần %d/%d", 
                        sntp_retry_count + 1, SNTP_MAX_RETRIES);
                
                oxii_rtc_time_sntp_retry();
                sntp_retry_count++;
                
                // Print status for debugging
                oxii_rtc_time_print_status();
            } else if (oxii_rtc_time_is_sntp_synced()) {
                // SNTP đã sync thành công - reset retry counter
                if (sntp_retry_count > 0) {
                    ESP_LOGI(TAG, "✅ SNTP sync thành công sau %d retry(s)", sntp_retry_count);
                    sntp_retry_count = 0;
                }
                
                // Print periodic status (mỗi 15 phút)
                static uint8_t status_print_cycles = 0;
                status_print_cycles++;
                if (status_print_cycles >= 30) { // 30 * 30s = 15 phút
                    status_print_cycles = 0;
                    oxii_rtc_time_print_status();
                }
            }
        }

        // =============== CRONJOB EXECUTION SECTION ===============
        if (xSemaphoreTake(cronjob_semaphore, portMAX_DELAY) == pdTRUE) {
            struct tm time_info = oxii_rtc_time_get_current();
            
            // ✅ Debug: In thời gian hiện tại
            ESP_LOGI(TAG, "⏰ Cronjob check - Thời gian hiện tại: %02d/%02d %02d:%02d:%02d", 
                    time_info.tm_mon + 1, time_info.tm_mday, 
                    time_info.tm_hour, time_info.tm_min, time_info.tm_sec);
            
            for (size_t i = 0; i < OXII_CRONJOB_MAX_LENGTH; i++) {
                // ✅ Debug: Kiểm tra từng cronjob
                if (cronjob_list[i].schedule.enable) {
                    ESP_LOGI(TAG, "🔍 Cronjob %zu: Enable=%d, Time=%02d/%02d %02d:%02d", 
                            i, cronjob_list[i].schedule.enable,
                            cronjob_list[i].schedule.month, cronjob_list[i].schedule.day,
                            cronjob_list[i].schedule.hour, cronjob_list[i].schedule.minute);
                    
                    if (oxii_cronjob_check_time(&cronjob_list[i], time_info)) {
                        ESP_LOGI(TAG, "⏰ Thực thi cronjob %zu", i);
                        for (size_t j = 0; j < 4; j++) {
                            if (cronjob_list[i].buttons[j].enable) {
                                if (cronjob_list[i].buttons[j].state) {
                                    gateway[0].button_state |= (1 << j);
                                } else {
                                    gateway[0].button_state &= ~(1 << j);
                                }
                                oxii_button_led_set_switch_state(j+1, cronjob_list[i].buttons[j].state);
                                oxii_mqtt_publish_switch_status(j+1, cronjob_list[i].buttons[j].state);
                                vTaskDelay(pdMS_TO_TICKS(50));
                            }
                        }
                    }
                }
            }
            xSemaphoreGive(cronjob_semaphore);
        }

        // Đã loại bỏ delay kép thứ 2 - giờ chỉ còn 30s/cycle đồng bộ với Node 31s
    }
}

// ============== TRIỂN KHAI CÁC HÀM RATE LIMITING ==============

// Đổ thêm token theo thời gian được tối ưu
static void refill_retry_tokens(void) {
    uint32_t current_time = xTaskGetTickCount();
    
    // Refill 1 token mỗi 20ms (50 tokens/second)
    if ((current_time - retry_rate_limiter.last_refill_time) >= pdMS_TO_TICKS(TOKEN_REFILL_INTERVAL)) {
        if (retry_rate_limiter.tokens < retry_rate_limiter.max_tokens) {
            retry_rate_limiter.tokens++;
        }
        retry_rate_limiter.last_refill_time = current_time;
    }
    
    // Reset bộ đếm mỗi giây để monitor
    if ((current_time - retry_rate_limiter.last_reset_time) >= pdMS_TO_TICKS(1000)) {
        ESP_LOGD(TAG, "📊 Tốc độ retry: %lu/50 tokens đã dùng", 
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
                ESP_LOGD(TAG, "⚫ Bỏ qua retry - node %d đã offline", retry_item.node_addr);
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
            uint32_t base_delay = 50;  // 50ms cơ bản
            uint32_t addr_offset = (node_prov.addr % 20) * 10;  // 0-190ms tùy địa chỉ node
            uint32_t random_jitter = oxii_common_random_int_range(0, 30);  // 0-30ms ngẫu nhiên

            uint32_t total_delay = base_delay + addr_offset + random_jitter;
            vTaskDelay(pdMS_TO_TICKS(total_delay));
        }
    }
}

// Xử lý retry chính với rate limiting được optimized
static void handle_node_retry_rate_limited(void) {
    static uint32_t retry_check_tick = 0;
    uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
    
    // Kiểm tra retry mỗi 1.5 giây thay vì 2 giây (faster response)
    if (current_time - retry_check_tick > 1500) {
        
        for (size_t i = 1; i < number_of_node; i++) {
            if (!gateway[i].is_alive) {
                // Xóa retry counter cho node chết
                for (uint8_t btn_idx = 0; btn_idx < 4; btn_idx++) {
                    if (gateway[i].retry_cnt[btn_idx] > 0) {
                        gateway[i].retry_cnt[btn_idx] = 0;
                        ESP_LOGD(TAG, "⚫ Node %d offline, dừng retry nút %d", 
                                gateway[i].addr, btn_idx + 1);
                    }
                }
                continue;
            }
            
            // Xếp hàng retry thay vì gửi ngay với adaptive priority
            for (uint8_t btn_idx = 0; btn_idx < 4; btn_idx++) {
                if (gateway[i].retry_cnt[btn_idx] > 0) {
                    gateway[i].retry_cnt[btn_idx]--;
                    
                    uint8_t switch_id = (gateway[i].data_to_send[btn_idx] >> 4) & 0x0f;
                    uint8_t switch_state = gateway[i].data_to_send[btn_idx] & 0x0f;
                    
                    // ✅ Track failed command khi hết retry
                    if (gateway[i].retry_cnt[btn_idx] == 0) {
                        oxii_network_quality_record_mesh_command(false, 2000); // Failed after retries
                    }
                    
                    // Adaptive priority based on network size and retry count
                    uint8_t priority = RETRY_PRIORITY_NORMAL;
                    if (gateway[i].retry_cnt[btn_idx] == 0) {
                        priority = RETRY_PRIORITY_HIGH;  // Lần thử cuối
                    } else if (number_of_node > 50) {
                        priority = RETRY_PRIORITY_LOW;   // Large network = lower priority
                    }
                    
                    // Xếp hàng thay vì gửi ngay với adaptive priority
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
            oxii_ota_init();
            break;
        }

        // ============== SỰ KIỆN NGẮT KẾT NỐI ==============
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

        // ============== SỰ KIỆN ĐIỀU KHIỂN THIẾT BỊ ==============
        case OXII_MQTT_EVT_SWITCH_CONTROL_ELEMENT: {
            uint8_t value = *((uint8_t *)event_data);
            handle_switch_control_element(value);
            break;
        }

        // ============== SỰ KIỆN KHÓA/MỞ CẢM ỨNG ==============
        case OXII_MQTT_EVT_LOCK_TOUCH: {
            uint8_t value = *((uint8_t *)event_data);
            handle_lock_touch(value);
            break;
        }

        // ============== SỰ KIỆN OTA UPDATE ==============
        case OXII_MQTT_EVT_OTA_UPDATE: {
            oxii_mqtt_event_data_t* evt_payload = (oxii_mqtt_event_data_t*)event_data;
            handle_ota_update(evt_payload);
            break;
        }

        // ============== SỰ KIỆN WIFI WAKEUP ==============
        case OXII_MQTT_EVT_MESH_WIFI_WAKEUP: {
            oxii_mqtt_event_data_t* evt_payload = (oxii_mqtt_event_data_t*)event_data;
            handle_mesh_wifi_wakeup(evt_payload);
            break;
        }

        // ============== SỰ KIỆN IR SAVE NON-AC ==============
        case OXII_MQTT_EVT_IR_SAVE_NON_AC: {
            oxii_mqtt_event_data_t* evt_payload = (oxii_mqtt_event_data_t*)event_data;
            handle_ir_save_non_ac(evt_payload);
            break;
        }

        // ============== SỰ KIỆN IR SAVE AC ==============
        case OXII_MQTT_EVT_IR_SAVE_AC: {
            oxii_mqtt_event_data_t* evt_payload = (oxii_mqtt_event_data_t*)event_data;
            handle_ir_save_ac(evt_payload);
            break;
        }

        // ============== SỰ KIỆN IR SEND NON-AC ==============
        case OXII_MQTT_EVT_IR_SEND_NON_AC: {
            oxii_mqtt_event_data_t* evt_payload = (oxii_mqtt_event_data_t*)event_data;
            handle_ir_send_non_ac(evt_payload);
            break;
        }

        // ============== SỰ KIỆN IR SEND AC ==============
        case OXII_MQTT_EVT_IR_SEND_AC: {
            oxii_mqtt_event_data_t* evt_payload = (oxii_mqtt_event_data_t*)event_data;
            handle_ir_send_ac(evt_payload);
            break;
        }
        

        // ============== SỰ KIỆN MESH INFO ==============
        case OXII_MQTT_EVT_MESH_INFO: {
            oxii_mqtt_event_data_t* evt_payload = (oxii_mqtt_event_data_t*)event_data;
            handle_mesh_info(evt_payload);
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
        ESP_LOGI(TAG, "🚀 Khởi động cronjob task");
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
    // Điều khiển chính nó
    uint8_t switch_id = (value >> 4) & 0x0f;
    uint8_t switch_state = value & 0x0f;

    ESP_LOGI(TAG, "🔄 Nhận lệnh điều khiển thiết bị: switch_id=%d, switch_state=%d", switch_id, switch_state);
    
    for (size_t i = 0; i < oxii_button_led_get_max_button(); i++) {
        if ((switch_id >> i) & 0x01) {
            oxii_button_led_set_switch_state(i+1, (switch_state >> i) & 0x01);
            vTaskDelay(pdMS_TO_TICKS(30));
        }
    }
    oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, value);
}

static void handle_switch_control_element(uint8_t value)
{
    // Điều khiển chính nó
    uint8_t element_id = (value >> 4) & 0x0f;
    uint8_t element_state = value & 0x0f;

    ESP_LOGI(TAG, "🔄 Nhận lệnh điều khiển thiết bị: element_id=%d, element_state=%d", element_id, element_state);

    oxii_button_led_set_switch_state(element_id, element_state);

    if (element_state) {
        gateway[0].button_state |= (1 << (element_id-1));
    } else {
        gateway[0].button_state &= ~(1 << (element_id-1));
    }   

    oxii_mqtt_publish_mesh_switch_status(gateway[0].addr,  gateway[0].button_state);

    // Đồng bộ trạng thái nút nhấn cho group linked device
    for (int i = 0; i < oxii_button_led_get_max_button(); i++) {
        if (btn_label_group.btn_group[element_id - 1][i] != 0 \
            && btn_label_group.btn_group[element_id - 1][i] >= OXII_MESH_GROUP_ADDR_LINKED_DEVICE) {
            oxii_mesh_tid_control_onoff_group_sync(btn_label_group.btn_group[element_id - 1][i],\
                                 btn_label_group.btn_group[element_id - 1][i], element_state);
        }
    }
    
}

static void handle_lock_touch(uint8_t value)
{
    oxii_button_led_lock((bool)value);
    oxii_mqtt_publish_switch_lock(value);
}

static void handle_ota_update(oxii_mqtt_event_data_t* evt_payload)
{
    ESP_LOGW(TAG, "🔄 Nhận lệnh OTA update");
    // Parse OTA command với format JSON 
    char esp_url[256] = {0};
    char mcu_url[256] = {0};
    char mcu2_url[256] = {0};
    char esp_md5[64] = {0};
    char mcu_md5[64] = {0};
    char mcu2_md5[64] = {0};
    
    if (oxii_ota_parse_command((char*)evt_payload->data, esp_url, mcu_url, mcu2_url, 
                                    esp_md5, mcu_md5, mcu2_md5)) {
        if (oxii_ota_check_condition(esp_url, mcu_url, mcu2_url, esp_md5, mcu_md5, mcu2_md5)) {
            
            oxii_ota_create_ota_task();
        }else {
            ESP_LOGE(TAG, "❌ Kiểm tra điều kiện OTA thất bại");
        }
    } else {
        ESP_LOGE(TAG, "❌ Không thể parse OTA command");
    }
}

static void handle_mesh_wifi_wakeup(oxii_mqtt_event_data_t* evt_payload)
{
    ESP_LOGW(TAG, "🔄 Nhận lệnh Wifi Wakeup");
    // Parse Wifi Wakeup command với format JSON 
    oxii_mqtt_mesh_wifi_wakeup_t wifi_wakeup_data = {0};
    if (oxii_parse_json_mesh_wifi_wakeup_data((char*)evt_payload->data, evt_payload->len, &wifi_wakeup_data)) {
        ESP_LOGI(TAG, "🔄 Nhận lệnh Wifi Wakeup: %d", wifi_wakeup_data.wifi_wakeup);
    }   
    // TODO: Xử lý lệnh Wifi Wakeup
    if (wifi_wakeup_data.wifi_wakeup) {
        oxii_wifi_wakeup(wifi_wakeup_data.addr, wifi_wakeup_data.wifi_wakeup);
    }
}

static void oxii_wifi_wakeup(uint16_t addr, uint8_t wifi_wakeup)
{
    ESP_LOGI(TAG, "🔄 Wifi Wakeup: %d", addr);
    
    // Thông báo địa chỉ node được wakeup wifi qua Mesh
    oxii_mesh_tid_control_wifi_wakeup(addr, wifi_wakeup);
}

// MQTT data: {"d":{"Protocol":"SYMPHONY","Bits":12,"Data":"0xD82/FSPEED3,0xD88/FSPEED2,0xDC3/FSPEED1,0xD90/FSWING,0xD81/FPOWER","Repeat":6,"Status":1,"ModelName":"MIDEA_RM_1"}}
// MQTT data: {"d":{"Protocol":"SAMSUNG","Bits":32,"Data":"0xE0E09E61/KHOME,0xE0E0B44B/KEXIT,0xE0E01AE5/KBACK,0xE0E016E9/KOK,0xE0E08679/KDOWN,0xE0E0A659/KLEFT,0xE0E046B9/KRIGHT,0xE0E006F9/KUP,0xE0E058A7/KMENU,0xE0E0D02F/KVOLDW,0xE0E0E01F/KVOLUP,0xE0E008F7/KCHDW,0xE0E048B7/KCHUP,0xE0E0F00F/KMUTE,0xE0E08877/K0,0xE0E0708F/K9,0xE0E0B04F/K8,0xE0E030CF/K7,0xE0E050AF/K6,0xE0E0906F/K5,0xE0E010EF/K4,0xE0E0609F/K3,0xE0E0A05F/K2,0xE0E020DF/K1,0xE0E040BF/KPOWER","Repeat":0,"Status":1,"ModelName":"SAMSUNG_RM_00741A"}}
static void handle_ir_save_non_ac(oxii_mqtt_event_data_t* evt_payload)
{
    ESP_LOGW(TAG, "🔄 Nhận lệnh IR Save Non-AC");
    oxii_ir_non_ac_data_t ir_data = {0};
    
    if (oxii_ir_non_ac_data_parse((char*)evt_payload->data, &ir_data)) {
        ESP_LOGI(TAG, "📺 IR Save Non-AC: Protocol=%s, Bits=%d, Model=%s", ir_data.protocol, ir_data.bits, ir_data.model_name);
        
        // Lưu dữ liệu IR vào database (danh sách tối đa 10 + bản đơn để tương thích)
        oxii_ir_non_ac_cfg_t cfg = {0};
        strncpy(cfg.protocol, ir_data.protocol, sizeof(cfg.protocol) - 1);
        cfg.bits = ir_data.bits;
        strncpy(cfg.data, ir_data.data, sizeof(cfg.data) - 1);
        cfg.repeat = ir_data.repeat;
        cfg.status = ir_data.status;
        strncpy(cfg.model_name, ir_data.model_name, sizeof(cfg.model_name) - 1);

        // Cập nhật danh sách tối đa 10 mục (upsert theo model_name nếu có, fallback theo protocol)
        // Lưu ý: list chứa chuỗi dài -> cấp phát trên heap để tránh tràn stack của task MQTT
        oxii_ir_non_ac_list_t *list = (oxii_ir_non_ac_list_t*)malloc(sizeof(oxii_ir_non_ac_list_t));
        if (!list) {
            ESP_LOGE(TAG, "❌ Không đủ bộ nhớ để xử lý IR Non-AC list");
            oxii_mqtt_publish_ir_save_non_ac_confirm(cfg.model_name, cfg.protocol, 0);
            free(list);
            return;
        }
        memset(list, 0, sizeof(*list));
        oxii_database_read_ir_non_ac_list(list);
        int match_idx = -1;
        bool has_model = (cfg.model_name[0] != '\0');
        for (uint8_t i = 0; i < list->count; i++) {
            if (has_model) {
                if (strncmp(list->items[i].model_name, cfg.model_name, sizeof(cfg.model_name)) == 0) { // Tìm theo model_name
                    match_idx = (int)i;
                    break;
                }
            } else {
                if (strncmp(list->items[i].protocol, cfg.protocol, sizeof(cfg.protocol)) == 0 && list->items[i].bits == cfg.bits) {
                    match_idx = (int)i;
                    break;
                }
            }
        }

        // Nếu status == 0 thì xóa dữ liệu tương ứng trong DB và thông báo MQTT
        if (cfg.status == 0) {
            if (match_idx >= 0) {
                ESP_LOGW(TAG, "🗑️ Xóa IR Non-AC tại index %d (model=%s, protocol=%s, bits=%u)",
                         match_idx, cfg.model_name, cfg.protocol, cfg.bits);
                // Dịch các phần tử phía sau lên một bước
                if (match_idx < (int)(list->count - 1)) {
                    memmove(&list->items[match_idx], &list->items[match_idx + 1],
                            (list->count - match_idx - 1) * sizeof(list->items[0]));
                }
                // Giảm count và clear phần tử cuối
                if (list->count > 0) {
                    memset(&list->items[list->count - 1], 0, sizeof(list->items[0]));
                    list->count--;
                }
                oxii_database_write_ir_non_ac_list(list);
            } else {
                ESP_LOGW(TAG, "⚠️ Không tìm thấy IR Non-AC để xóa (model=%s, protocol=%s, bits=%u)",
                         cfg.model_name, cfg.protocol, cfg.bits);
            }
            // Publish confirm xoá (status = 0)
            oxii_mqtt_publish_ir_save_non_ac_confirm(cfg.model_name, cfg.protocol, 1);
            free(list);
            return;
        }

        if (match_idx >= 0) {
            list->items[match_idx] = cfg;
            ESP_LOGI(TAG, "🔁 Cập nhật IR Non-AC list tại index %d", match_idx);
        } else {
            if (list->count < OXII_MAX_IR_NON_AC_CFG) {
                list->items[list->count++] = cfg;
                ESP_LOGI(TAG, "➕ Thêm IR Non-AC mới vào list, count=%u", list->count);
            } else {
                // Đầy danh sách -> báo thất bại lên MQTT và không ghi
                ESP_LOGW(TAG, "❌ IR Non-AC list đã đầy (max=%d). Không lưu thêm.", OXII_MAX_IR_NON_AC_CFG);
                oxii_mqtt_publish_ir_save_non_ac_confirm(cfg.model_name, cfg.protocol, 0);
                free(list);
                return;
            }
        }

        oxii_database_write_ir_non_ac_list(list);
        ESP_LOGI(TAG, "✅ IR Non-AC saved DB(list): protocol=%s, bits=%u, status=%u, model=%s",
                 cfg.protocol, cfg.bits, cfg.status, cfg.model_name);
        
        // Publish xác nhận lưu Non-AC
        oxii_mqtt_publish_ir_save_non_ac_confirm(cfg.model_name, cfg.protocol, cfg.status);
        free(list);
    } else {
        ESP_LOGE(TAG, "❌ Failed to parse IR Non-AC data");
        // Publish confirm thất bại
        oxii_mqtt_publish_ir_save_non_ac_confirm("", "", 0);
    }
}

static void handle_ir_save_ac(oxii_mqtt_event_data_t* evt_payload)
{
    ESP_LOGW(TAG, "🔄 Nhận lệnh IR Save AC");
    oxii_ir_ac_data_t ir_data = {0};
    
    if (oxii_ir_ac_data_parse((char*)evt_payload->data, &ir_data)) {
        ESP_LOGI(TAG, "❄️ IR Save AC: Vendor=%s, Model=%s, Status=%d", 
                ir_data.vendor, ir_data.model_name, ir_data.status);
        
        // Lưu thông tin AC vendor vào database (danh sách tối đa 10)
        oxii_ir_ac_vendor_cfg_t cfg = {0};
        strncpy(cfg.vendor, ir_data.vendor, sizeof(cfg.vendor) - 1);
        strncpy(cfg.model_name, ir_data.model_name, sizeof(cfg.model_name) - 1);
        cfg.status = ir_data.status;

        oxii_ir_ac_vendor_list_t *list = (oxii_ir_ac_vendor_list_t*)malloc(sizeof(oxii_ir_ac_vendor_list_t));
        if (!list) {
            ESP_LOGE(TAG, "❌ Không đủ bộ nhớ để xử lý IR AC list");
            oxii_mqtt_publish_ir_save_ac_confirm(cfg.vendor, cfg.model_name, 0);
            free(list);
            return;
        }
        memset(list, 0, sizeof(*list));
        oxii_database_read_ir_ac_list(list);
        int match_idx = -1;
        for (uint8_t i = 0; i < list->count; i++) {
            if (strncmp(list->items[i].vendor, cfg.vendor, sizeof(cfg.vendor)) == 0 &&
                strncmp(list->items[i].model_name, cfg.model_name, sizeof(cfg.model_name)) == 0) {
                match_idx = (int)i;
                break;
            }
        }

        // Nếu status == 0 thì xóa dữ liệu tương ứng trong DB và thông báo MQTT
        if (cfg.status == 0) {
            if (match_idx >= 0) {
                ESP_LOGW(TAG, "🗑️ Xóa IR AC tại index %d (vendor=%s, model=%s)", match_idx, cfg.vendor, cfg.model_name);
                if (match_idx < (int)(list->count - 1)) {
                    memmove(&list->items[match_idx], &list->items[match_idx + 1],
                            (list->count - match_idx - 1) * sizeof(list->items[0]));
                }
                if (list->count > 0) {
                    memset(&list->items[list->count - 1], 0, sizeof(list->items[0]));
                    list->count--;
                }
                oxii_database_write_ir_ac_list(list);
            } else {
                ESP_LOGW(TAG, "⚠️ Không tìm thấy IR AC để xóa (vendor=%s, model=%s)", cfg.vendor, cfg.model_name);
            }
            oxii_mqtt_publish_ir_save_ac_confirm(cfg.vendor, cfg.model_name, 1);
            free(list);
            return;
        }

        if (match_idx >= 0) {
            list->items[match_idx] = cfg;
            ESP_LOGI(TAG, "🔁 Cập nhật IR AC list tại index %d", match_idx);
        } else {
            if (list->count < OXII_MAX_IR_AC_CFG) {
                list->items[list->count++] = cfg;
                ESP_LOGI(TAG, "➕ Thêm IR AC mới vào list, count=%u", list->count);
            } else {
                // Đầy danh sách -> báo thất bại lên MQTT và không ghi
                ESP_LOGW(TAG, "❌ IR AC list đã đầy (max=%d). Không lưu thêm.", OXII_MAX_IR_AC_CFG);
                oxii_mqtt_publish_ir_save_ac_confirm(cfg.vendor, cfg.model_name, 0);
                free(list);
                return;
            }
        }

        oxii_database_write_ir_ac_list(list);
        ESP_LOGI(TAG, "✅ IR AC vendor saved DB(list): vendor=%s, model=%s, status=%d", cfg.vendor, cfg.model_name, cfg.status);
        
        // Publish confirm lên MQTT
        oxii_mqtt_publish_ir_save_ac_confirm(cfg.vendor, cfg.model_name, cfg.status);
        free(list);
    } else {
        ESP_LOGE(TAG, "❌ Failed to parse IR AC data");
        // Publish confirm thất bại
        oxii_mqtt_publish_ir_save_ac_confirm("", "", 0);
    }
}

static void handle_ir_send_non_ac(oxii_mqtt_event_data_t* evt_payload)
{
    ESP_LOGW(TAG, "🔴 Nhận lệnh IR Send Non-AC");
    oxii_ir_non_ac_cmd_t ir_cmd = {0};
    
    if (oxii_ir_non_ac_cmd_parse((char*)evt_payload->data, &ir_cmd)) {
        ESP_LOGI(TAG, "📺 IR Send Non-AC: Protocol=%s, Code=0x%lX, Bits=%d, Repeat=%d", 
                ir_cmd.protocol, ir_cmd.data, ir_cmd.bits, ir_cmd.repeat);
        
        // Gửi IR command cho thiết bị (TV, Quạt, etc.)
        esp_err_t ret = oxii_ir_send_code(ir_cmd.protocol, ir_cmd.data, ir_cmd.bits);
        
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "✅ IR command sent successfully");
            // Publish kết quả lên MQTT
            oxii_mqtt_publish_ir_non_ac_result(ir_cmd.protocol, ir_cmd.data, ir_cmd.bits);
        } else {
            ESP_LOGE(TAG, "❌ Failed to send IR command: %s", esp_err_to_name(ret));
            oxii_mqtt_publish_ir_non_ac_result(ir_cmd.protocol, ir_cmd.data, ir_cmd.bits);
        }
    } else {
        ESP_LOGE(TAG, "❌ Failed to parse IR Non-AC command");
    }
}

static void handle_ir_send_ac(oxii_mqtt_event_data_t* evt_payload)
{
    ESP_LOGW(TAG, "🔴 Nhận lệnh IR Send AC");
    oxii_ir_ac_cmd_t ir_cmd = {0};
    
    if (oxii_ir_ac_cmd_parse((char*)evt_payload->data, &ir_cmd)) {
        ESP_LOGI(TAG, "❄️ IR Send AC: Vendor=%s, Power=%s, Mode=%s, Temp=%s, Fan=%s", 
                ir_cmd.vendor, ir_cmd.power, ir_cmd.mode, ir_cmd.temp, ir_cmd.fan_speed);
        ESP_LOGI(TAG, "❄️ IR Send AC: SwingH=%s, SwingV=%s", 
                ir_cmd.swing_h, ir_cmd.swing_v);
        
        // Thử gửi bằng IRac bridge trước (đa hãng theo stdAc)
        esp_err_t ret = oxii_ir_ac_send_std(&ir_cmd);
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "✅ AC command sent successfully");
            // Lưu lệnh AC gần nhất để VOICE dùng lại cấu hình vendor/mode/temp/fan
            oxii_ir_set_last_ac_cmd(&ir_cmd);
            // Publish kết quả lên MQTT
            oxii_mqtt_publish_ir_ac_result(&ir_cmd);
        } else if (ret == ESP_ERR_NOT_SUPPORTED) {
            ESP_LOGW(TAG, "⚠️ AC vendor '%s' not yet supported", ir_cmd.vendor);
            oxii_mqtt_publish_ir_ac_result(&ir_cmd);
        } else {
            ESP_LOGE(TAG, "❌ Failed to send AC command: %s", esp_err_to_name(ret));
            oxii_mqtt_publish_ir_ac_result(&ir_cmd);
        }
    } else {
        ESP_LOGE(TAG, "❌ Failed to parse IR AC command");
    }
}

static void handle_mesh_info(oxii_mqtt_event_data_t* evt_payload)
{
    ESP_LOGW(TAG, "🔄 Nhận lệnh Mesh Info");
    oxii_mqtt_mesh_info_t mesh_info_data = {0};
    if (oxii_parse_json_mesh_info_data((char*)evt_payload->data, evt_payload->len, &mesh_info_data)) {
        ESP_LOGI(TAG, "🔄 Nhận lệnh Mesh Info: %s", mesh_info_data.property);
    }

    // Xử lý lệnh group (bleMesh_configGroup)
    if (strcmp(mesh_info_data.property, "bleMesh_configGroup") == 0) {
        ESP_LOGI(TAG, "[GROUP] Nhận lệnh group (bleMesh_configGroup): %d", mesh_info_data.act);
        if (mesh_info_data.act == 1) { // Add group
            for (int i = 0; i < 4 && mesh_info_data.lid[i] != 0; ++i) {
                if (mesh_info_data.addr == gateway[0].addr) {
                   // Tìm slot trống để thêm group
                   bool slot_found = false;
                   for (int j = 0; j < 4; ++j) {
                        if (btn_label_group.btn_group[mesh_info_data.lid[i] - 1][j] == 0) {
                            btn_label_group.btn_group[mesh_info_data.lid[i] - 1][j] = mesh_info_data.group;
                            oxii_database_write_btn_label_group(btn_label_group);
                            oxii_mqtt_publish_mesh_confirm_group(mesh_info_data.addr, mesh_info_data.group, 1);
                            oxii_ble_mesh_subcribe_group_addr(mesh_info_data.addr, mesh_info_data.group);
                            oxii_ble_mesh_sync_model_group_subscriptions(btn_label_group.btn_label, 
                                                                oxii_button_led_get_max_button());
                            ESP_LOGI(TAG, "[GROUP] Thêm nút %d: addr=%d vào group %d", mesh_info_data.lid[i], mesh_info_data.addr, mesh_info_data.group);
                            slot_found = true;
                            break;
                        }
                   }
                   
                   // ✅ BÁO LỖI KHI KHÔNG CÓ SLOT TRỐNG
                   if (!slot_found) {
                       ESP_LOGW(TAG, "❌ [GROUP] Lỗi: Nút %d đã đầy 4 group, không thể thêm group %d", 
                               mesh_info_data.lid[i], mesh_info_data.group);
                       return;
                   }
                }
            }
            // Gửi lệnh mesh xuống node khác
            if (mesh_info_data.addr != gateway[0].addr) {
                ESP_LOGI(TAG, "[GROUP] Gửi lệnh group tới node: addr=%d group=%d lid=%s", mesh_info_data.addr, mesh_info_data.group, mesh_info_data.lid);
                oxii_mesh_tid_control_onoff_group_set(mesh_info_data.addr, mesh_info_data.group, mesh_info_data.act, mesh_info_data.lid);
            }
        } else { // Remove group
            for (int i = 0; i < 4 && mesh_info_data.lid[i] != 0; ++i) {
                if (mesh_info_data.addr == gateway[0].addr) {
                    // Xóa group cho nút
                    uint8_t btn_id = mesh_info_data.lid[i];
                    if (btn_id > 0 && btn_id <= oxii_button_led_get_max_button()) {
                        // Xóa group khỏi nút
                        for (int j = 0; j < 4; ++j) {
                            if (btn_label_group.btn_group[btn_id - 1][j] == mesh_info_data.group) {
                                btn_label_group.btn_group[btn_id - 1][j] = 0;
                                oxii_database_write_btn_label_group(btn_label_group);
                                oxii_mqtt_publish_mesh_confirm_group(mesh_info_data.addr, mesh_info_data.group, 1);
                                oxii_ble_mesh_unsubcribe_group_addr(mesh_info_data.addr, mesh_info_data.group);
                                oxii_ble_mesh_sync_model_group_subscriptions(btn_label_group.btn_label, 
                                                                oxii_button_led_get_max_button());
                                ESP_LOGI(TAG, "[GROUP] Xóa nút local: addr=%d lid=%d khỏi group %d", mesh_info_data.addr, btn_id, mesh_info_data.group);
                                break;
                            }
                        }
                    }
                } 
            }
            // Gửi lệnh mesh xuống node khác
            if (mesh_info_data.addr != gateway[0].addr) {
                ESP_LOGI(TAG, "[GROUP] Gửi lệnh xóa group tới node: addr=%d group=%d lid=%s", mesh_info_data.addr, mesh_info_data.group, mesh_info_data.lid);
                oxii_mesh_tid_control_onoff_group_set(mesh_info_data.addr, mesh_info_data.group, mesh_info_data.act, mesh_info_data.lid);
            }
        }
    } else if (strcmp(mesh_info_data.property, "group_bleMesh") == 0) {
        ESP_LOGI(TAG, "[GROUP] Nhận lệnh group (group_bleMesh): %d", mesh_info_data.u);
        oxii_mesh_tid_control_onoff_group_sync(mesh_info_data.u, mesh_info_data.u, mesh_info_data.v);
        vTaskDelay(pdMS_TO_TICKS(1000));
        oxii_mesh_tid_control_onoff_group_sync(mesh_info_data.u, mesh_info_data.u, mesh_info_data.v);
    } else if (strcmp(mesh_info_data.property, "bleMesh_connectMulti") == 0) {
        ESP_LOGI(TAG, "[CONNECT MULTI] Nhận lệnh connect multi (bleMesh_connectMulti): %d", mesh_info_data.group);
        if (mesh_info_data.act == 1) { // Add Group
            if (mesh_info_data.lid[0] <= oxii_button_led_get_max_button()) {
                if (mesh_info_data.addr == gateway[0].addr) {
                    // Tìm slot trống để thêm group
                    bool slot_found = false;
                    for (int j = 0; j < 4; ++j) {
                        if (btn_label_group.btn_group[mesh_info_data.lid[0] - 1][j] == 0) {
                            btn_label_group.btn_group[mesh_info_data.lid[0] - 1][j] = mesh_info_data.group;
                            oxii_database_write_btn_label_group(btn_label_group);
                            oxii_mqtt_publish_mesh_confirm_connect_multi(mesh_info_data.addr, mesh_info_data.group, 1);
                            oxii_ble_mesh_subcribe_group_addr(mesh_info_data.addr, mesh_info_data.group);
                            oxii_ble_mesh_sync_model_group_subscriptions(btn_label_group.btn_label, 
                                                                    oxii_button_led_get_max_button());
                            ESP_LOGI(TAG, "[GROUP] Thêm nút %d: addr=%d vào group %d", mesh_info_data.lid[0], mesh_info_data.addr, mesh_info_data.group);
                            slot_found = true;
                            break;
                        }
                    }
                    // ✅ BÁO LỖI KHI KHÔNG CÓ SLOT TRỐNG
                    if (!slot_found) {
                        ESP_LOGW(TAG, "❌ [GROUP] Lỗi: Nút %d đã đầy 4 group, không thể thêm group %d", 
                                mesh_info_data.lid[0], mesh_info_data.group);
                        return;
                    }
                }
                else {
                    // Gửi lệnh mesh xuống node khác
                    ESP_LOGI(TAG, "[GROUP] Gửi lệnh group tới node: addr=%d group=%d id=%d", mesh_info_data.addr, mesh_info_data.group, mesh_info_data.lid[0]);
                    oxii_mesh_tid_control_onoff_group_set_linked_device(mesh_info_data.addr, mesh_info_data.group, mesh_info_data.act, mesh_info_data.lid);
                }
            }
        }
        else { // Remove Group
            if (mesh_info_data.lid[0] <= oxii_button_led_get_max_button()) {
                if (mesh_info_data.addr == gateway[0].addr) {
                    // Xóa group cho nút
                    for (int j = 0; j < 4; ++j) {
                        if (btn_label_group.btn_group[mesh_info_data.lid[0] - 1][j] == mesh_info_data.group) {
                            // Đếm số button còn lại trong group trước khi xóa
                            int group_count = 0;
                            for (int btn = 0; btn < oxii_button_led_get_max_button(); ++btn) {
                                for (int grp = 0; grp < 4; ++grp) {
                                    if (btn_label_group.btn_group[btn][grp] == mesh_info_data.group) {
                                        group_count++;
                                    }
                                }
                            }
                            
                            btn_label_group.btn_group[mesh_info_data.lid[0] - 1][j] = 0;
                            oxii_database_write_btn_label_group(btn_label_group);
                            oxii_mqtt_publish_mesh_confirm_connect_multi(mesh_info_data.addr, mesh_info_data.group, 1);
                            
                            // Chỉ unsubscribe khi group chỉ còn 1 element (đang được xóa)
                            if (group_count == 1) {
                                oxii_ble_mesh_unsubcribe_group_addr(mesh_info_data.addr, mesh_info_data.group);
                                ESP_LOGI(TAG, "[GROUP] Unsubscribe group %d vì chỉ còn 1 element", mesh_info_data.group);
                            }
                            
                            oxii_ble_mesh_sync_model_group_subscriptions(btn_label_group.btn_label, 
                                                                    oxii_button_led_get_max_button());
                            ESP_LOGI(TAG, "[GROUP] Xóa nút %d: addr=%d khỏi group %d (còn %d elements)", 
                                     mesh_info_data.lid[0], mesh_info_data.addr, mesh_info_data.group, group_count - 1);
                            break;  
                        }
                    }
                }
                else {
                    // Gửi lệnh mesh xuống node khác
                    ESP_LOGI(TAG, "[GROUP] Gửi lệnh xóa group tới node: addr=%d group=%d id=%d", mesh_info_data.addr, mesh_info_data.group, mesh_info_data.lid[0]);
                    oxii_mesh_tid_control_onoff_group_set_linked_device(mesh_info_data.addr, mesh_info_data.group, mesh_info_data.act, mesh_info_data.lid);
                }
            }
        }
    } else if (strcmp(mesh_info_data.property, "IRhvac") == 0) {
        oxii_mqtt_mesh_ir_hvac_t ir_hvac_data = {0};
        if (oxii_parse_json_mesh_ir_hvac_data((char*)evt_payload->data, evt_payload->len, &ir_hvac_data)) {
            // Gửi lệnh IR HVAC xuống node khác qua mesh
            ESP_LOGI(TAG, "[IR HVAC] Gửi lệnh IR HVAC tới node: addr=%d vendor=%d power=%d mode=%d temp=%d fan_speed=%d swing_h=%d swing_v=%d", 
                    (int)ir_hvac_data.addr, (int)ir_hvac_data.vendor, (int)ir_hvac_data.power, (int)ir_hvac_data.mode, (int)ir_hvac_data.temp, (int)ir_hvac_data.fan_speed, (int)ir_hvac_data.swing_h, (int)ir_hvac_data.swing_v);
                    oxii_mesh_tid_control_ir_hvac(ir_hvac_data.addr, ir_hvac_data.vendor, ir_hvac_data.power, ir_hvac_data.mode, ir_hvac_data.temp, ir_hvac_data.fan_speed, ir_hvac_data.swing_h, ir_hvac_data.swing_v);
        }
    } else if (strcmp(mesh_info_data.property, "IRsend") == 0) {
        oxii_mqtt_mesh_ir_send_t ir_send_data = {0};
        if (oxii_parse_json_mesh_ir_send_data((char*)evt_payload->data, evt_payload->len, &ir_send_data)) {
            // Gửi lệnh IR SEND xuống node khác qua mesh
            ESP_LOGI(TAG, "[IR SEND] Gửi lệnh IR SEND tới node: addr=%d protocol=%d data=0x%08X bits=%d repeat=%d", 
                    (int)ir_send_data.addr, (int)ir_send_data.protocol, (unsigned int)ir_send_data.data, (int)ir_send_data.bits, (int)ir_send_data.repeat);
            oxii_mesh_tid_control_ir_send(ir_send_data.addr, ir_send_data.protocol, ir_send_data.data, ir_send_data.bits, ir_send_data.repeat);
        }
    }
}


// ============== HÀM SMART RETRY CHO MESH COMMANDS ==============
typedef enum {
    SMART_RETRY_TYPE_ON_ALL = 1,
    SMART_RETRY_TYPE_OFF_ALL = 2,
    SMART_RETRY_TYPE_ONOFF_SET = 3,
    SMART_RETRY_TYPE_LABEL_SET = 4,
    SMART_RETRY_TYPE_LABEL_SYNC = 5
} smart_retry_type_t;

static struct {
    smart_retry_type_t type;
    uint8_t expected_state;
    uint16_t target_addr;       // Cho ONOFF_SET và LABEL_SET
    uint8_t switch_id;          // Cho ONOFF_SET
    uint8_t switch_state;       // Cho ONOFF_SET
    uint8_t label;              // Cho LABEL_SET  
    uint8_t button_id;          // Cho LABEL_SET
    uint32_t check_timestamp;
    bool active;
    uint8_t check_count;
} smart_retry_command = {0, 0, 0, 0, 0, 0, 0, 0, false, 0};

static void schedule_smart_retry_all_command(uint8_t target_state, uint32_t delay_ms)
{
    smart_retry_command.type = (target_state == 0xFF) ? SMART_RETRY_TYPE_ON_ALL : SMART_RETRY_TYPE_OFF_ALL;
    smart_retry_command.expected_state = target_state;
    smart_retry_command.check_timestamp = pdTICKS_TO_MS(xTaskGetTickCount()) + delay_ms;
    smart_retry_command.active = true;
    smart_retry_command.check_count = 0;
    
    ESP_LOGI(TAG, "📅 Scheduled smart retry check in %lu ms for %s", 
            delay_ms, (target_state == 0xFF) ? "ON ALL" : "OFF ALL");
}

static void schedule_smart_retry_onoff_set(uint16_t addr, uint8_t switch_id, uint8_t switch_state, uint32_t delay_ms)
{
    smart_retry_command.type = SMART_RETRY_TYPE_ONOFF_SET;
    smart_retry_command.target_addr = addr;
    smart_retry_command.switch_id = switch_id;
    smart_retry_command.switch_state = switch_state;
    smart_retry_command.check_timestamp = pdTICKS_TO_MS(xTaskGetTickCount()) + delay_ms;
    smart_retry_command.active = true;
    smart_retry_command.check_count = 0;
    
    ESP_LOGI(TAG, "📅 Scheduled smart retry check in %lu ms for ONOFF_SET node %d", delay_ms, addr);
}

static void schedule_smart_retry_label_set(uint16_t addr, uint8_t label, uint8_t button_id, uint32_t delay_ms)
{
    smart_retry_command.type = SMART_RETRY_TYPE_LABEL_SET;
    smart_retry_command.target_addr = addr;
    smart_retry_command.label = label;
    smart_retry_command.button_id = button_id;
    smart_retry_command.check_timestamp = pdTICKS_TO_MS(xTaskGetTickCount()) + delay_ms;
    smart_retry_command.active = true;
    smart_retry_command.check_count = 0;
    
    ESP_LOGI(TAG, "📅 Scheduled smart retry check in %lu ms for LABEL_SET node %d", delay_ms, addr);
}

static void schedule_smart_retry_label_sync(uint16_t addr, uint8_t label, uint8_t state, uint32_t delay_ms)
{
    smart_retry_command.type = SMART_RETRY_TYPE_LABEL_SYNC;
    smart_retry_command.target_addr = addr;
    smart_retry_command.label = label;
    smart_retry_command.switch_state = state;
    smart_retry_command.check_timestamp = pdTICKS_TO_MS(xTaskGetTickCount()) + delay_ms;
    smart_retry_command.active = true;
    smart_retry_command.check_count = 0;
    
    ESP_LOGI(TAG, "📅 Scheduled smart retry check in %lu ms for LABEL_SYNC (label=%d, state=%d)", 
            delay_ms, label, state);
}

static void process_smart_retry_command(void)
{
    if (!smart_retry_command.active) return;
    
    uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
    
    // Chưa đến thời gian check
    if (current_time < smart_retry_command.check_timestamp) {
        return;
    }
    
    bool needs_retry = false;
    smart_retry_command.check_count++;
    
    // Xử lý theo loại command
    switch (smart_retry_command.type) {
        case SMART_RETRY_TYPE_ON_ALL:
        case SMART_RETRY_TYPE_OFF_ALL: {
            // Check tất cả nodes có sync với expected state không
            uint8_t expected_buttons = (smart_retry_command.expected_state == 0xFF) ? 0x0F : 0x00;
            uint8_t unsynced_count = 0;
            
            for (size_t i = 1; i < number_of_node; i++) {
                if (!gateway[i].is_alive) continue;
                
                uint8_t current_buttons = gateway[i].button_state & 0x0F;
                if (current_buttons != expected_buttons) {
                    ESP_LOGD(TAG, "📍 Node %d chưa sync (có: 0x%02X, cần: 0x%02X)", 
                            gateway[i].addr, current_buttons, expected_buttons);
                    unsynced_count++;
                    needs_retry = true;
                }
            }
            
            if (needs_retry && smart_retry_command.check_count < 2) {
                ESP_LOGW(TAG, "🔄 %d nodes chưa sync - retry %s lần %d/2", 
                        unsynced_count, 
                        (smart_retry_command.type == SMART_RETRY_TYPE_ON_ALL) ? "ON ALL" : "OFF ALL",
                        smart_retry_command.check_count);
                
                if (smart_retry_command.type == SMART_RETRY_TYPE_ON_ALL) {
                    oxii_mesh_tid_control_onoff_on_off_all(TID_CTRL_ONOFF_ON_ALL, OXII_MESH_GROUP_ADDR_ALL);
                } else {
                    oxii_mesh_tid_control_onoff_on_off_all(TID_CTRL_ONOFF_OFF_ALL, OXII_MESH_GROUP_ADDR_ALL);
                }
            }
            break;
        }
        
        case SMART_RETRY_TYPE_ONOFF_SET: {
            // Check node cụ thể có sync với switch state không
            int8_t node_idx = tid_check_mesh_node_exist(smart_retry_command.target_addr);
            if (node_idx > 0 && gateway[node_idx].is_alive) {
                uint8_t current_state = gateway[node_idx].button_state & 0x0F;
                uint8_t expected_state = smart_retry_command.switch_state;
                
                // Check từng bit của switch được điều khiển
                for (uint8_t btn_idx = 0; btn_idx < 4; btn_idx++) {
                    if ((smart_retry_command.switch_id >> btn_idx) & 0x01) {
                        uint8_t current_bit = (current_state >> btn_idx) & 0x01;
                        uint8_t expected_bit = (expected_state >> btn_idx) & 0x01;
                        if (current_bit != expected_bit) {
                            needs_retry = true;
                            break;
                        }
                    }
                }
                
                if (needs_retry && smart_retry_command.check_count < 3) {
                    ESP_LOGW(TAG, "🔄 Node %d chưa sync ONOFF_SET - retry lần %d/3", 
                            smart_retry_command.target_addr, smart_retry_command.check_count);
                    oxii_mesh_tid_control_onoff_set(smart_retry_command.target_addr, 
                                                    smart_retry_command.switch_id, 
                                                    smart_retry_command.switch_state);
                }
            }
            break;
        }
        
        case SMART_RETRY_TYPE_LABEL_SET: {
            // LABEL_SET không có response để check, chỉ retry blind
            if (smart_retry_command.check_count < 3) {
                ESP_LOGW(TAG, "🔄 Retry LABEL_SET node %d - lần %d/3", 
                        smart_retry_command.target_addr, smart_retry_command.check_count);
                oxii_mesh_tid_control_onoff_label_set(smart_retry_command.target_addr, 
                                                     smart_retry_command.label, 
                                                     smart_retry_command.button_id);
                needs_retry = true; // Luôn retry để chắc chắn
            }
            break;
        }
        
        case SMART_RETRY_TYPE_LABEL_SYNC: {
            // Check tất cả nodes có label này
            uint8_t unsynced_count = 0;
            
            for (size_t i = 1; i < number_of_node; i++) {
                if (!gateway[i].is_alive) continue;
                
                // Kiểm tra node có nút nào được gán label này không
                bool has_label = false;
                uint8_t expected_state = 0;
                
                for (size_t btn = 0; btn < 4; btn++) {
                    if (btn_label_group.btn_label[btn] == smart_retry_command.label) {
                        has_label = true;
                        if (smart_retry_command.switch_state) {
                            expected_state |= (1 << btn);
                        }
                    }
                }
                
                if (has_label) {
                    uint8_t current_state = gateway[i].button_state & 0x0F;
                    if (current_state != expected_state) {
                        ESP_LOGD(TAG, "📍 Node %d chưa sync label %d (có: 0x%02X, cần: 0x%02X)", 
                                gateway[i].addr, smart_retry_command.label, current_state, expected_state);
                        unsynced_count++;
                        needs_retry = true;
                    }
                }
            }
            
            if (needs_retry && smart_retry_command.check_count < 2) {
                ESP_LOGW(TAG, "🔄 %d nodes chưa sync label %d - retry lần %d/2", 
                        unsynced_count, smart_retry_command.label, smart_retry_command.check_count);
                
                // Sử dụng rate limiting khi gửi retry
                send_mesh_command_with_limit(smart_retry_command.target_addr,
                                          smart_retry_command.label,
                                          smart_retry_command.switch_state);
            }
            break;
        }
    }
    
    // Xử lý kết quả
    if (!needs_retry) {
        ESP_LOGI(TAG, "✅ Smart retry thành công sau %d checks", smart_retry_command.check_count);
        smart_retry_command.active = false;
    } else if (smart_retry_command.check_count >= 2) {
        ESP_LOGW(TAG, "⚠️ Smart retry timeout sau 2 checks");
        smart_retry_command.active = false;
    } else {
        // Schedule check tiếp theo sau 1 giây
        smart_retry_command.check_timestamp = current_time + 5000;
        ESP_LOGI(TAG, "📅 Retry sent - check tiếp theo sau 2s (%d/2)", smart_retry_command.check_count);
    }
}

// ✅ Implementation của handle_mesh_set_cronjob
void handle_mesh_set_cronjob(const char* json_data, size_t length)
{
    oxii_cron_job_t new_cronjob = {0};
    bool ret = oxii_cronjob_parse_from_json(json_data, length, &new_cronjob);
    
    if (ret) {
        oxii_print_cronjob_data(&new_cronjob);
        
        // ✅ Xử lý action đúng cách
        if (new_cronjob.action == 3) {  // Lệnh xóa
            new_cronjob.schedule.enable = 0;
            ESP_LOGI(TAG, "🗑️ Xóa cronjob index %d", new_cronjob.index);
        } else {
            ESP_LOGI(TAG, "✅ Thêm/sửa cronjob index %d", new_cronjob.index);
        }
    
        if (cronjob_semaphore && xSemaphoreTake(cronjob_semaphore, portMAX_DELAY) == pdTRUE) {
            bool add_result = oxii_cronjob_add_to_list(cronjob_list, &new_cronjob);
            if (add_result) {
                oxii_cronjob_write_list_to_database(cronjob_list);
                ESP_LOGI(TAG, "💾 Đã lưu cronjob vào database");
            } else {
                ESP_LOGW(TAG, "❌ Không thể thêm cronjob vào list");
            }
            xSemaphoreGive(cronjob_semaphore);
        }
        
        ESP_LOGI(TAG, "📅 Cronjob %s: idx=%d, enable=%d", 
                new_cronjob.action == 3 ? "DELETED" : "SET", 
                new_cronjob.index, new_cronjob.schedule.enable);
        
        oxii_mqtt_publish_mesh_confirm_tid(gateway[0].addr, TID_SYSTEM_CRONJOB_SET, 0);
    } else {
        ESP_LOGE(TAG, "❌ Parse cronjob JSON thất bại");
    }
}

// Thêm rate limiting cho mesh commands
#define MESH_CMD_TOKEN_MAX      10  // Số token tối đa
#define MESH_CMD_REFILL_MS     100  // Thời gian refill token (100ms = 10 cmd/s)

static struct {
    uint8_t tokens;
    uint32_t last_refill;
} mesh_cmd_limiter = {
    .tokens = MESH_CMD_TOKEN_MAX,
    .last_refill = 0
};

static bool consume_mesh_cmd_token(void) {
    uint32_t now = pdTICKS_TO_MS(xTaskGetTickCount());
    
    // Refill tokens theo thời gian
    uint32_t time_passed = now - mesh_cmd_limiter.last_refill;
    uint8_t tokens_to_add = time_passed / MESH_CMD_REFILL_MS;
    
    if (tokens_to_add > 0) {
        mesh_cmd_limiter.tokens = MIN(MESH_CMD_TOKEN_MAX, 
                                    mesh_cmd_limiter.tokens + tokens_to_add);
        mesh_cmd_limiter.last_refill = now;
    }
    
    // Tiêu thụ token nếu có
    if (mesh_cmd_limiter.tokens > 0) {
        mesh_cmd_limiter.tokens--;
        return true;
    }
    
    return false;
}

// Wrap hàm gửi mesh command với rate limiting
static void send_mesh_command_with_limit(uint16_t addr, uint8_t label, uint8_t state) {
    if (!consume_mesh_cmd_token()) {
        ESP_LOGW(TAG, "🚫 Rate limit - đợi token...");
        vTaskDelay(pdMS_TO_TICKS(MESH_CMD_REFILL_MS));
    }
    
    oxii_mesh_tid_control_onoff_label_sync(addr, label, state);
}

