#include "oxii_app_node.h"
#include "handle_tid_node.h"


static const char *TAG = "APP_NODE";

// ============== ĐỊNH NGHĨA CONSTANTS ==============
#define TIMER_TO_SEND_BLE_MESH     15000
#define JITTER_PERCENT             15       // ±15%
#define CHECK_ALIVE_COUNTER        2

// ============== KHAI BÁO CÁC HÀM STATIC ==============
static void node_operation_timer_callback(TimerHandle_t x_timer);
static void node_operation_interval_timer_process(void);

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
// ============== CÁC HÀM INLINE TỐI ƯU ==============
// Tối ưu xử lý button sync
static void node_sync_button_to_gateway(void)
{
    if (!node_flags.is_sync_btn && 
        (xTaskGetTickCount() - node_flags.last_rx_tick) > pdMS_TO_TICKS(oxii_common_random_int_range(3000, 4000))) {
        oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, 
                                        button_cmd.button_id, 
                                        button_cmd.button_state);
        node_flags.is_sync_btn = true;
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

    // Tạo timer với jitter để tránh collision
    float jitter_factor = oxii_common_get_precise_jitter(JITTER_PERCENT);
    operation_timer = xTimerCreate(
        "Time operation timer",                 
        pdMS_TO_TICKS(TIMER_TO_SEND_BLE_MESH * jitter_factor),        
        pdTRUE,                 
        (void *)2,               
        node_operation_timer_callback
    );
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

        // Đồng bộ button state tới gateway
        node_sync_button_to_gateway();

        // Xử lý timer events
        if (node_flags.is_timer_done) {
            node_operation_interval_timer_process();
            node_flags.is_timer_done = false;
        }

        // Xử lý tin nhắn từ BLE mesh
        if (xQueueReceive(mesh_msg_queue, &node_rx_msg, pdMS_TO_TICKS(10))) {
            // Sử dụng module TID tối ưu thay vì switch case
            // Khi nhận được gói tin ble mesh thì không cần phải gửi
            // check alive
            check_alive_cnt = 0;
            if (!node_process_tid_message(&node_rx_msg)) {
                ESP_LOGW(TAG, "TID không được hỗ trợ: %d", node_rx_msg.data[0]);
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

    // Gửi alive tới Gateway với counter để giảm tần suất
    check_alive_cnt++;
    if (check_alive_cnt >= CHECK_ALIVE_COUNTER) {
        check_alive_cnt = 0;
        uint8_t data = (button_cmd.button_id << 4) | (button_cmd.button_state & 0x0f);
        oxii_mesh_tid_system_report_alive(OXII_MESH_GATEWAY_G_ADDR, node_prov.role, data);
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



