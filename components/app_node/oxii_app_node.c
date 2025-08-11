#include "oxii_app_node.h"
#include "handle_tid_node.h"
#include "oxii_network_config.h"
#include "oxii_ir_remote.h"


static const char *TAG = "APP_NODE";

// ============== ĐỊNH NGHĨA CONSTANTS (SỬ DỤNG CONFIG MỚI) ==============
#define TIMER_TO_SEND_BLE_MESH     OXII_NODE_TIMER_BASE_INTERVAL_MS        // Timer interval cơ bản
#define JITTER_PERCENT             OXII_NODE_TIMER_JITTER_PERCENT          // ±15%
#define CHECK_ALIVE_COUNTER        OXII_NODE_TIMER_CHECK_ALIVE_CYCLES     // 3 cycles

// 🔥 NEW: Adaptive alive system sử dụng config mới
#define ALIVE_BASE_INTERVAL        OXII_NODE_ALIVE_BASE_INTERVAL_MS        // 5 phút base interval
#define ALIVE_MAX_INTERVAL         OXII_NODE_ALIVE_MAX_INTERVAL_MS         // 10 phút max interval  
#define ALIVE_MIN_INTERVAL         OXII_NODE_ALIVE_MIN_INTERVAL_MS         // 3 phút min interval
#define NETWORK_SCALE_THRESHOLD    OXII_LARGE_NETWORK_THRESHOLD             // 10+ nodes = mạng lớn
#define STAGGER_RANGE_MS           OXII_STAGGER_RANGE_MS                   // 2 phút stagger range

// ============== KHAI BÁO CÁC HÀM STATIC ==============
static void node_operation_timer_callback(TimerHandle_t x_timer);
static void node_operation_interval_timer_process(void);
static uint32_t calculate_adaptive_alive_interval(uint16_t node_addr, uint8_t estimated_network_size);
static uint8_t get_adaptive_alive_counter(void);

static void app_node_init_wifi_mqtt_task(void *args);
static void app_node_mqtt_event_handler(void* handler_args,
                                        esp_event_base_t base,
                                        int32_t event_id, 
                                        void* event_data);
static void app_node_handle_ota_update(oxii_mqtt_event_data_t* evt_payload);

// ============== BIẾN QUẢN LÝ TRẠNG THÁI HỆ THỐNG ==============
struct {
    bool is_sync_timestamp;
    bool is_timer_done;
    bool is_sync_device_info;
    bool is_sync_btn;
    bool is_init_wifi_mqtt;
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
// 🔥 TỐI ƯU: Tối ưu xử lý đồng bộ button cho mạng lớn (30 nodes)
static void node_sync_button_to_gateway(void)
{
    if (!node_flags.is_sync_btn) {
        uint32_t final_delay = oxii_common_random_int_range(1000, 3000);

        uint32_t current_time = xTaskGetTickCount();
        static uint32_t last_sync_time = 0;
        
        if ((current_time - last_sync_time) > pdMS_TO_TICKS(final_delay)) {
            ESP_LOGD(TAG, "🔄 Đồng bộ button (độ trễ=%lums, kích thước mạng=%d, địa chỉ=%d)", 
                    final_delay, network_health.estimated_network_size, node_prov.addr);
            
            oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, 
                                            button_cmd.button_id, 
                                            button_cmd.button_state);
            node_flags.is_sync_btn = true;
            last_sync_time = current_time;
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
    oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_OFF);

    cronjob_semaphore = xSemaphoreCreateMutex();
    xSemaphoreGive(cronjob_semaphore);

    // Read data from database
    oxii_cronjob_get_list_from_database(cronjob_list);
    node_prov = oxii_database_read_mesh_node_prov();
    // Print node_prov
    ESP_LOGW(TAG, "Node prov: %d", node_prov.addr);
    ESP_LOGW(TAG, "Node role: %d", node_prov.role);
    ESP_LOGW(TAG, "Node g_addr: %d", node_prov.g_addr);

    oxii_ir_remote_init();
    ESP_LOGI(TAG, "🔴 IR Remote initialized");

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

    
    // 🚀 IMMEDIATE TIMESTAMP SYNC: Request timestamp ngay khi node boot
    // để đảm bảo cronjob có thời gian chính xác từ đầu
    ESP_LOGI(TAG, "⏰ Request immediate timestamp sync sau khi node khởi động");
    vTaskDelay(pdMS_TO_TICKS(2000));  // Đợi mesh network ổn định
    
    uint8_t initial_data = (button_cmd.button_id << 4) | (button_cmd.button_state & 0x0f);
    oxii_mesh_tid_system_get_timestamp(OXII_MESH_GATEWAY_G_ADDR, node_prov.role, initial_data);
    
    printf("Địa chỉ trong mạng mesh: %d ==============\r\n", node_prov.addr);

    ble_mesh_tx_rx_msg_t node_rx_msg;

    while (1)
    {
        // Xử lý button input
        oxii_button_command_t btn_tmp = oxii_button_led_get_command();
        if (btn_tmp.action == OXII_BUTTON_ACTION_SWITCH) {
            button_cmd.button_id = btn_tmp.button_id;
            button_cmd.button_state = btn_tmp.button_state;
            button_cmd.btn_id = btn_tmp.btn_id;
            button_cmd.btn_state = btn_tmp.btn_state;

            ESP_LOGW(TAG, "button_cmd.btn_id: %d", button_cmd.btn_id);
            ESP_LOGW(TAG, "button_cmd.btn_state: %d", button_cmd.btn_state);

            // Phát tới Gateway
            oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, 
                                            button_cmd.button_id, 
                                            button_cmd.button_state);

            // Đồng bộ trạng thái nút nhấn cho group linked device
            for (int i = 0; i < oxii_button_led_get_max_button(); i++) {
                if (node_flags.btn_label_group.btn_group[button_cmd.btn_id - 1][i] != 0 \
                    && node_flags.btn_label_group.btn_group[button_cmd.btn_id - 1][i] >= OXII_MESH_GROUP_ADDR_LINKED_DEVICE) {
                        ESP_LOGW(TAG, "🔍 btn_label_group.btn_group[%d][%d]: %d", button_cmd.btn_id - 1, i, node_flags.btn_label_group.btn_group[button_cmd.btn_id - 1][i]);
                        oxii_mesh_tid_control_onoff_group_sync(node_flags.btn_label_group.btn_group[button_cmd.btn_id - 1][i],
                            node_flags.btn_label_group.btn_group[button_cmd.btn_id - 1][i], button_cmd.btn_state);
                }
            }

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
        
        // Chỉ check sync mỗi 5s để giảm CPU overhead
        if ((current_time - last_sync_check) > pdMS_TO_TICKS(5000)) {
            node_sync_button_to_gateway();
            last_sync_check = current_time;
        }

        // Xử lý timer events
        if (node_flags.is_timer_done) {
            // Check for timeout and update network health using config thresholds
            uint32_t current_time = xTaskGetTickCount();
            if (network_health.last_mesh_rx_time > 0 && 
                (current_time - network_health.last_mesh_rx_time) > pdMS_TO_TICKS(OXII_NODE_NETWORK_ISSUE_DETECTION_INTERVAL_MS)) {
                network_health.consecutive_timeouts++;
                ESP_LOGW(TAG, "⚠️ Network timeout detected (count=%d, threshold=%d)", 
                        network_health.consecutive_timeouts, OXII_NODE_CONSECUTIVE_TIMEOUT_THRESHOLD);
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

        // Khởi tạo wifi và mqtt nếu có lệnh Wifi Wakeup
        if (node_flags.is_init_wifi_mqtt) {
            node_flags.is_init_wifi_mqtt = false;
            xTaskCreatePinnedToCore(app_node_init_wifi_mqtt_task, 
                                    "app_node_init_wifi_mqtt_task", 
                                    1024*6, NULL, 5, NULL, 1);
        }
    }
}

static void node_operation_interval_timer_process(void)
{
    // Đồng bộ thời gian với retry counter để tránh spam
    if (!node_flags.is_sync_timestamp) {
        static uint32_t timestamp_retry_count = 0;
        static uint32_t last_timestamp_request = 0;
        uint32_t current_time = xTaskGetTickCount();
        
        // Chỉ retry mỗi 5s và tối đa 10 lần
        if ((current_time - last_timestamp_request) > pdMS_TO_TICKS(5000) && timestamp_retry_count < 10) {
            uint8_t data = (button_cmd.button_id << 4) | (button_cmd.button_state & 0x0f);
            ESP_LOGW(TAG, "⏰ Chưa lấy được timestamp; Yêu cầu lại! (retry %lu/10)", timestamp_retry_count + 1);
            oxii_mesh_tid_system_get_timestamp(OXII_MESH_GATEWAY_G_ADDR, node_prov.role, data);
            
            timestamp_retry_count++;
            last_timestamp_request = current_time;
        }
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
        // Scale interval based on network size using config factors
        uint32_t scale_factor = estimated_network_size / OXII_SCALE_NODES_PER_GROUP;  // Mỗi nhóm nodes
        base_interval = ALIVE_BASE_INTERVAL + (scale_factor * OXII_SCALE_INTERVAL_INCREMENT_MS);  // Tăng theo config
        
        // Cap the maximum interval
        if (base_interval > ALIVE_MAX_INTERVAL) {
            base_interval = ALIVE_MAX_INTERVAL;
        }
        
        // Staggered timing based on node address to spread load
        uint32_t stagger_offset = (node_addr * 1000) % STAGGER_RANGE_MS;
        base_interval += stagger_offset;
        
        if (OXII_NETWORK_TIMING_DEBUG) {
            ESP_LOGI(TAG, "🌐 Large network mode: interval=%lu ms (%lu min), size=%d, stagger=%lu ms", 
                    base_interval, OXII_MS_TO_MINUTES(base_interval), estimated_network_size, stagger_offset);
        }
    } else {
        // Ensure minimum interval for small networks
        if (base_interval < ALIVE_MIN_INTERVAL) {
            base_interval = ALIVE_MIN_INTERVAL;
        }
        
        if (OXII_NETWORK_TIMING_DEBUG) {
            ESP_LOGI(TAG, "🏠 Normal network mode: interval=%lu ms (%lu min), size=%d", 
                    base_interval, OXII_MS_TO_MINUTES(base_interval), estimated_network_size);
        }
    }
    
    return base_interval;
}

// Adaptive check alive counter based on network conditions using config thresholds
static uint8_t get_adaptive_alive_counter(void)
{
    // Network issues - increase frequency temporarily (emergency mode)
    if (network_health.consecutive_timeouts > OXII_NODE_CONSECUTIVE_TIMEOUT_THRESHOLD) {
        return 1;  // Every cycle (fastest - emergency mode)
    }
    
    // High priority nodes report more frequently
    if (network_health.is_high_priority) {
        return 2;  // Every 2 cycles (faster)
    }
    
    // Very large network - reduce frequency significantly for scalability
    if (network_health.estimated_network_size > OXII_VERY_LARGE_NETWORK_THRESHOLD) {
        return 4;  // Every 4 cycles (much slower for 30+ nodes)
    }
    
    // Large network - reduce frequency for non-critical nodes
    if (network_health.estimated_network_size > NETWORK_SCALE_THRESHOLD) {
        return 3;  // Every 3 cycles (slower for 10+ nodes)
    }
    
    return CHECK_ALIVE_COUNTER;  // Default (3 cycles)
}

// Khởi tạo wifi và mqtt
static void app_node_init_wifi_mqtt_task(void *args)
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
                                    app_node_mqtt_event_handler, NULL);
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

// ============== TRIỂN KHAI CÁC HÀM HỖ TRỢ SỰ KIỆN MQTT ==============
static void app_node_mqtt_event_handler(void* handler_args,
                                        esp_event_base_t base,
                                        int32_t event_id, 
                                        void* event_data)
{
    switch (event_id)
    {
        // ============== SỰ KIỆN KẾT NỐI ==============
        case OXII_MQTT_EVT_CONNECTED: {
            ESP_LOGI(TAG, "🟢 MQTT Connected - Services started");
            oxii_ota_init();
            break;
        }

        // ============== SỰ KIỆN NGẮT KẾT NỐI ==============
        case OXII_MQTT_EVT_DISCONNECTED: {
            ESP_LOGW(TAG, "🔴 MQTT Disconnected - Reset sync flags");
            break;
        }

        // ============== SỰ KIỆN ĐIỀU KHIỂN THIẾT BỊ ==============
        case OXII_MQTT_EVT_SWITCH_CONTROL: {
            ESP_LOGI(TAG, "🟢 MQTT Switch Control");
            break;
        }

        // ============== SỰ KIỆN KHÓA/MỞ CẢM ỨNG ==============
        case OXII_MQTT_EVT_LOCK_TOUCH: {
            ESP_LOGI(TAG, "🟢 MQTT Lock Touch");
            break;
        }

        // ============== SỰ KIỆN OTA UPDATE ==============
        case OXII_MQTT_EVT_OTA_UPDATE: {
            oxii_mqtt_event_data_t* evt_payload = (oxii_mqtt_event_data_t*)event_data;
            app_node_handle_ota_update(evt_payload);
            break;
        }

        // ============== SỰ KIỆN QUẢN LÝ MESH ==============
        case OXII_MQTT_EVT_MESH_GET_LIST_NODE:
            ESP_LOGI(TAG, "🟢 MQTT Get List Node");
            break;

        case OXII_MQTT_EVT_MESH_COMMAND_TID: {
            ESP_LOGI(TAG, "🟢 MQTT Command TID");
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

static void app_node_handle_ota_update(oxii_mqtt_event_data_t* evt_payload)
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

