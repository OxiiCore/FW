#include "oxii_app_node.h"
#include "handle_tid_node.h"


static const char *TAG = "APP_NODE";

// ============== ĐỊNH NGHĨA CONSTANTS ==============
#define TIMER_TO_SEND_BLE_MESH     15000
#define JITTER_PERCENT             15       // ±15%
#define CHECK_ALIVE_COUNTER        2

// 🔥 NEW: Adaptive alive system for large networks (5+ nodes)
#define ALIVE_BASE_INTERVAL        75000    // 75s base interval
#define ALIVE_MAX_INTERVAL         120000   // 2 min max interval  
#define ALIVE_MIN_INTERVAL         60000    // 60s min interval (1 phút)
#define NETWORK_SCALE_THRESHOLD    5        // Threshold to enable adaptive timing (mạng lớn từ 5 nodes)
#define STAGGER_RANGE_MS           30000    // 30s stagger range for large networks

// ============== KHAI BÁO CÁC HÀM STATIC ==============
static void node_operation_timer_callback(TimerHandle_t x_timer);
static void node_operation_interval_timer_process(void);
static uint32_t calculate_adaptive_alive_interval(uint16_t node_addr, uint8_t estimated_network_size);
static uint8_t get_adaptive_alive_counter(void);

// ============== BIẾN QUẢN LÝ TRẠNG THÁI HỆ THỐNG ==============
struct {
    bool is_sync_timestamp;
    bool is_timer_done;
    bool is_sync_device_info;
    bool is_sync_btn;
    uint32_t last_rx_tick;
    oxii_button_label_group_t btn_label_group;
} node_flags = {0};

static oxii_device_info_t *device_info = NULL;

// ============== BIẾN QUẢN LÝ BLE MESH ==============
oxii_mesh_node_prov_t node_prov;
static QueueHandle_t mesh_msg_queue;

// ============== BIẾN QUẢN LÝ TIMER ==============
static TimerHandle_t operation_timer = NULL;
static uint8_t check_alive_cnt;

// ============== BIẾN QUẢN LÝ CRONJOB ==============
oxii_cron_job_t cronjob_list[OXII_CRONJOB_MAX_LENGTH];
SemaphoreHandle_t cronjob_semaphore = NULL;

// ============== BIẾN QUẢN LÝ BUTTON VÀ LABEL ==============
#if defined(OXII_SOCKET_M2_V1)
oxii_button_command_t button_cmd = {
        .button_id = 1,
        .button_state = 0,
    };
#elif defined(OXII_SWITCH_V4)
oxii_button_command_t button_cmd = {0};
#endif

// ============== BIẾN QUẢN LÝ NETWORK HEALTH ==============
// Network health monitoring - Optimized for max 30 nodes
static struct {
    uint32_t last_mesh_rx_time;
    uint8_t estimated_network_size;
    uint8_t consecutive_timeouts;
    bool is_high_priority;  // Critical nodes (switches, sensors)
    uint32_t last_size_update;  // Track when we last updated network size
} network_health = {0, 15, 0, false, 0};  // Start with estimated 15 nodes cho mạng trung bình

// ============== CÁC HÀM INLINE TỐI ƯU ==============
// 🔥 OPTIMIZED: Tối ưu xử lý button sync cho mạng lớn (30 nodes)
static void node_sync_button_to_gateway(void)
{
    // Skip nếu network đang bận hoặc có vấn đề
    if (network_health.consecutive_timeouts > 3) {
        ESP_LOGD(TAG, "🚫 Skip sync - network issues (timeouts=%d)", network_health.consecutive_timeouts);
        return;
    }
    
    if (!node_flags.is_sync_btn) {
        // 🌐 Network-aware adaptive delay cho 30 nodes
        uint32_t base_delay = 4000;  // Base 4s cho mạng lớn
        uint32_t network_factor = (network_health.estimated_network_size > 10) ? 
                                  (network_health.estimated_network_size * 200) : 1000;  // +200ms per node > 10
        
        // Node address based staggering để spread load
        uint32_t node_stagger = (node_prov.addr % 30) * 100;  // 0-2.9s stagger based on address
        
        uint32_t adaptive_delay = base_delay + network_factor + node_stagger;
        uint32_t random_range = adaptive_delay / 4;  // ±25% jitter
        uint32_t final_delay = oxii_common_random_int_range(
            adaptive_delay - random_range, 
            adaptive_delay + random_range
        );
        
        // Cap maximum delay
        if (final_delay > 15000) final_delay = 15000;  // Max 15s
        
        if ((xTaskGetTickCount() - node_flags.last_rx_tick) > pdMS_TO_TICKS(final_delay)) {
            // 📊 Rate limiting: Không sync quá 1 lần trong 10s
            static uint32_t last_sync_time = 0;
            uint32_t current_time = xTaskGetTickCount();
            
            if ((current_time - last_sync_time) > pdMS_TO_TICKS(10000)) {
                ESP_LOGD(TAG, "🔄 Button sync (delay=%lums, net_size=%d, addr=%d)", 
                        final_delay, network_health.estimated_network_size, node_prov.addr);
                
                oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, 
                                                button_cmd.button_id, 
                                                button_cmd.button_state);
                node_flags.is_sync_btn = true;
                last_sync_time = current_time;
            }
        }
    }
}

// ============== TRIỂN KHAI CÁC HÀM ==============

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Xử lý BLE mesh
void oxii_app_node_task(void *args)
{
    device_info = (oxii_device_info_t*)args;

    // Tạo Queue để nhận dữ liệu từ BLE mesh
    mesh_msg_queue = xQueueCreate(20, sizeof(ble_mesh_tx_rx_msg_t));
    oxii_ble_mesh_queue_init(mesh_msg_queue);

    oxii_rtc_time_init(false);
    oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_MESH_NODE);

    cronjob_semaphore = xSemaphoreCreateMutex();
    xSemaphoreGive(cronjob_semaphore);

    // Read data from database
    oxii_cronjob_get_list_from_database(cronjob_list);
    node_prov = oxii_database_read_mesh_node_prov();

    vTaskDelay(pdMS_TO_TICKS(1500));
    node_flags.btn_label_group = oxii_database_read_btn_label_group();
    oxii_ble_mesh_sync_model_group_subscriptions(node_flags.btn_label_group.btn_label, 
                                                    oxii_button_led_get_max_button());

    // 🔥 NEW: Adaptive timer với network-aware interval
    uint32_t adaptive_interval = calculate_adaptive_alive_interval(node_prov.addr, network_health.estimated_network_size);
    float jitter_factor = oxii_common_get_precise_jitter(JITTER_PERCENT);
    
    // Sử dụng adaptive interval thay vì TIMER_TO_SEND_BLE_MESH cố định
    uint32_t timer_interval = (adaptive_interval / 3) * jitter_factor;  // Chia 3 vì check_alive_counter mặc định = 2-3
    
    operation_timer = xTimerCreate(
        "Time operation timer",                 
        pdMS_TO_TICKS(timer_interval),        
        pdTRUE,                 
        (void *)2,               
        node_operation_timer_callback
    );
    
    ESP_LOGI(TAG, "🎯 Timer created: interval=%lu ms (adaptive=%lu ms)", 
             timer_interval, adaptive_interval);
    xTimerStart(operation_timer, 0);
    
    printf("Địa chỉ trong mạng mesh: %d ==============\r\n", node_prov.addr);

    ble_mesh_tx_rx_msg_t node_rx_msg;

    while (1)
    {
        // Xử lý button input
        oxii_button_command_t btn_tmp = oxii_button_led_get_command();
        if (btn_tmp.action == OXII_BUTTON_ACTION_SWITCH) {
            button_cmd.button_id = btn_tmp.button_id;
            button_cmd.button_state = btn_tmp.button_state;
            // Phát tới Gateway
            oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, 
                                            button_cmd.button_id, 
                                            button_cmd.button_state);
            check_alive_cnt = 0;
            node_flags.is_sync_btn = false;
            node_flags.last_rx_tick = xTaskGetTickCount();
        } else if (btn_tmp.action == OXII_BUTTON_ACTION_HARD_RESET) {
            ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
            oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_NONE);
            oxii_database_write_is_hard_rst(OXII_HARD_RST_PREPARE);
            vTaskDelay(300 / portTICK_PERIOD_MS);
            esp_restart();
        }

        // 🔥 OPTIMIZED: Đồng bộ button state tới gateway (throttled)
        static uint32_t last_sync_check = 0;
        uint32_t current_time = xTaskGetTickCount();
        
        // Chỉ check sync mỗi 2s để giảm CPU overhead
        if ((current_time - last_sync_check) > pdMS_TO_TICKS(2000)) {
            node_sync_button_to_gateway();
            last_sync_check = current_time;
        }

        // Xử lý timer events
        if (node_flags.is_timer_done) {
            // Check for timeout and update network health
            uint32_t current_time = xTaskGetTickCount();
            if (network_health.last_mesh_rx_time > 0 && 
                (current_time - network_health.last_mesh_rx_time) > pdMS_TO_TICKS(120000)) {  // 2 min timeout
                network_health.consecutive_timeouts++;
                ESP_LOGW(TAG, "⚠️ Network timeout detected (count=%d)", network_health.consecutive_timeouts);
            }
            
            node_operation_interval_timer_process();
            node_flags.is_timer_done = false;
        }

        // Xử lý tin nhắn từ BLE mesh
        if (xQueueReceive(mesh_msg_queue, &node_rx_msg, pdMS_TO_TICKS(10))) {
            // Update network health monitoring
            network_health.last_mesh_rx_time = xTaskGetTickCount();
            network_health.consecutive_timeouts = 0;  // Reset timeout counter
            
            // Sử dụng module TID tối ưu thay vì switch case
            // Khi nhận được gói tin ble mesh thì không cần phải gửi
            // check alive
            check_alive_cnt = 0;
            if (!node_process_tid_message(&node_rx_msg)) {
                ESP_LOGW(TAG, "TID không được hỗ trợ: %d", node_rx_msg.data[0]);
            } else {
                // Update estimated network size from Gateway info if available
                // Gateway có thể gửi network size info trong một số TID messages
                // Điều này giúp node estimate network size để adjust behavior
            }
        }
    }
}

static void node_operation_interval_timer_process(void)
{
    // Đồng bộ thời gian
    if (!node_flags.is_sync_timestamp) {
        uint8_t data = (button_cmd.button_id << 4) | (button_cmd.button_state & 0x0f);
        ESP_LOGW(TAG, "Chưa lấy được timestamp; Yêu cầu lại!");
        oxii_mesh_tid_system_get_timestamp(OXII_MESH_GATEWAY_G_ADDR, node_prov.role, data);
        return;
    }

    // 🔥 MỚI: Báo cáo alive thích ứng với thời gian nhận biết mạng
    check_alive_cnt++;
    uint8_t adaptive_counter = get_adaptive_alive_counter();
    
    if (check_alive_cnt >= adaptive_counter) {
        check_alive_cnt = 0;
        uint8_t data = (button_cmd.button_id << 4) | (button_cmd.button_state & 0x0f);
        
        // Thêm thông tin kích thước mạng vào tin nhắn alive để Gateway theo dõi
        // Gateway có thể sử dụng để ước tính tổng kích thước mạng
        oxii_mesh_tid_system_report_alive(OXII_MESH_GATEWAY_G_ADDR, node_prov.role, data);
        
        ESP_LOGI(TAG, "💓 Alive sent (adaptive counter=%d, net_size=%d)", 
                adaptive_counter, network_health.estimated_network_size);
    }
}

void node_cronjob_task(void *args)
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
                                button_cmd.button_state |= (1 << j);
                            } else {
                                button_cmd.button_state &= ~(1 << j);
                            }
                            oxii_button_led_set_switch_state(j+1, cronjob_list[i].buttons[j].state);
                            vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(30, 50)));
                            oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, 
                                                            button_cmd.button_id, 
                                                            button_cmd.button_state);
                            node_flags.is_sync_btn = false;
                            node_flags.last_rx_tick = xTaskGetTickCount();
                            
                        }
                    }
                }
            }
            xSemaphoreGive(cronjob_semaphore);
        }

        vTaskDelay(31000 / portTICK_PERIOD_MS);       
    }
}

// Callback function cho auto-reload timer
static void node_operation_timer_callback(TimerHandle_t x_timer)
{
    node_flags.is_timer_done = true;
}

// Calculate adaptive alive interval based on network size and node address
static uint32_t calculate_adaptive_alive_interval(uint16_t node_addr, uint8_t estimated_network_size)
{
    uint32_t base_interval = ALIVE_BASE_INTERVAL;
    
    if (estimated_network_size > NETWORK_SCALE_THRESHOLD) {
        // Scale interval based on network size
        uint32_t scale_factor = estimated_network_size / 5;  // Every 5 nodes = +1 scale
        base_interval = ALIVE_BASE_INTERVAL + (scale_factor * 10000);  // +10s per 5 nodes
        
        // Cap the maximum interval
        if (base_interval > ALIVE_MAX_INTERVAL) {
            base_interval = ALIVE_MAX_INTERVAL;
        }
        
        // Staggered timing based on node address to spread load
        uint32_t stagger_offset = (node_addr * 1000) % STAGGER_RANGE_MS;
        base_interval += stagger_offset;
        
        ESP_LOGI(TAG, "🌐 Large network mode: interval=%lu ms (size=%d, stagger=%lu)", 
                base_interval, estimated_network_size, stagger_offset);
    } else {
        // Ensure minimum interval for small networks
        if (base_interval < ALIVE_MIN_INTERVAL) {
            base_interval = ALIVE_MIN_INTERVAL;
        }
    }
    
    return base_interval;
}

// Adaptive check alive counter based on network conditions
static uint8_t get_adaptive_alive_counter(void)
{
    // High priority nodes report more frequently
    if (network_health.is_high_priority) {
        return 2;  // Every 2 cycles (faster)
    }
    
    // Large network - reduce frequency for non-critical nodes
    if (network_health.estimated_network_size > NETWORK_SCALE_THRESHOLD) {
        return 3;  // Every 3 cycles (slower)
    }
    
    // Network issues - increase frequency temporarily
    if (network_health.consecutive_timeouts > 2) {
        return 1;  // Every cycle (fastest)
    }
    
    return CHECK_ALIVE_COUNTER;  // Default
}



