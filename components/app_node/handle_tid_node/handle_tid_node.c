#include "handle_tid_node.h"

static const char *TAG = "NODE_TID";

// Khai báo extern cho các biến từ app_node
extern oxii_button_command_t button_cmd;

// Extern cho node_flags struct từ oxii_app_node.c
extern struct {
    bool is_sync_timestamp;
    bool is_timer_done;
    bool is_sync_device_info;
    bool is_sync_btn;
    uint32_t last_rx_tick;
    oxii_button_label_group_t btn_label_group;
} node_flags;

// Mapping table từ TID value sang handler function cho node
typedef struct {
    uint8_t tid_value;
    node_tid_handler_t handler;
} node_tid_handler_map_t;

static const node_tid_handler_map_t node_tid_handler_map[] = {
    {TID_CTRL_ONOFF_SET, node_handle_onoff_set},
    {TID_SYSTEM_TIMESTAMP_SET, node_handle_timestamp_set},
    {TID_SYSTEM_DEVICE_INFO, node_handle_device_info},
    {TID_SYSTEM_CRONJOB_SET, node_handle_cronjob_set},
    {TID_CTRL_ONOFF_LABEL_SYNC, node_handle_onoff_label_sync},
    {TID_CTRL_ONOFF_LABEL_SET, node_handle_onoff_label_set},
    {TID_CTRL_ONOFF_ON_ALL, node_handle_onoff_all},
    {TID_CTRL_ONOFF_OFF_ALL, node_handle_onoff_all}
};

#define NODE_TID_HANDLER_MAP_SIZE (sizeof(node_tid_handler_map) / sizeof(node_tid_handler_map[0]))

// Macro helpers
// #define TID_NODE_NEEDS_ACK(tid) ((tid) & 0x80)

// ===== Định nghĩa các hàm xử lý cho từng TID =====

void node_handle_onoff_set(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t button_id = (msg->data[2] >> 4) & 0x0f;
    uint8_t button_state = msg->data[2] & 0x0f;
    
    for (size_t j = 0; j < oxii_button_led_get_max_button(); j++) {
        if ((button_id >> j) & 0x01) {
            uint8_t btn_s = (button_state >> j) & 0x01;
            oxii_button_led_set_switch_state(j+1, btn_s);
            oxii_button_led_set_command(j, btn_s, false);
            
            // Cập nhật button state trực tiếp
            if (btn_s == 0) {
                button_cmd.button_state &= ~(1 << j);
            } else {
                button_cmd.button_state |= (1 << j);
            }
            
            vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(30,40)));
        }
    }
    oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, 
                                     button_cmd.button_id, 
                                     button_cmd.button_state);
    node_flags.is_sync_btn = false;
    node_flags.last_rx_tick = xTaskGetTickCount();
}

void node_handle_timestamp_set(ble_mesh_tx_rx_msg_t *msg)
{
    uint32_t time_now = (msg->data[2] << 24) + (msg->data[3] << 16) +
               (msg->data[4] << 8) + msg->data[5];
    oxii_rtc_time_set_timestamp(time_now);
    oxii_rtc_time_get_current();
    node_flags.is_sync_timestamp = true;
    
    ESP_LOGI(TAG, "Timestamp đã được đặt, bật cronjob check");
    // Chỉ bật Cronjob khi đã lấy được timestamp
    xTaskCreatePinnedToCore(node_cronjob_task, 
                    "node_cronjob_task", 
                    1024*3, NULL, 5, NULL, 1);
}

void node_handle_device_info(ble_mesh_tx_rx_msg_t *msg)
{
    if (msg->data[1] == OXII_MESH_FLAG_CONFRM_ACK) {
        node_flags.is_sync_device_info = true;
    }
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
        oxii_mesh_tid_system_confirm_ack(OXII_MESH_GATEWAY_G_ADDR, TID_SYSTEM_CRONJOB_SET);
    }
}

void node_handle_cronjob_set(ble_mesh_tx_rx_msg_t *msg)
{
    char buffer[200] = {};

    for (size_t i = 2; i < msg->length; i++) {
        buffer[i-2] = msg->data[i];
    }
    
    handle_mesh_set_cronjob(buffer, msg->length - 2);
}

void node_handle_onoff_label_sync(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t label = msg->data[2];
    uint8_t state = msg->data[3];
    
    for (size_t i = 0; i < oxii_button_led_get_max_button(); ++i) {
        if (node_flags.btn_label_group.btn_label[i] == label) {
            oxii_button_led_set_switch_state(i + 1, state);
            button_cmd.button_state &= ~(0x01 << i); // Xóa bit cũ
            button_cmd.button_state |= (state << i); // Đặt bit mới
            vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(30,40)));
        }
    }
    ESP_LOGI(TAG, "Nhận lệnh đồng bộ nhãn %d với trạng thái %d", label, state);
    oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, 
                                     button_cmd.button_id, 
                                     button_cmd.button_state);
    node_flags.is_sync_btn = false;
    node_flags.last_rx_tick = xTaskGetTickCount();
}

void node_handle_onoff_label_set(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t is_ack = msg->data[1];
    uint8_t label = msg->data[2];
    uint8_t btn_id = msg->data[3];
    
    if (btn_id <= oxii_button_led_get_max_button()) {
        node_flags.btn_label_group.btn_label[btn_id - 1] = label;
        oxii_database_write_btn_label_group(node_flags.btn_label_group);
        oxii_ble_mesh_sync_model_group_subscriptions(node_flags.btn_label_group.btn_label, 
                                                     ARRAY_SIZE(node_flags.btn_label_group.btn_label));
        
        
#if defined(OXII_SUPPORT_VOICE)
        // Đồng bộ button labels cho voice
        oxii_voice_sync_button_labels(node_flags.btn_label_group.btn_label);
#endif
        
        ESP_LOGW(TAG, "Cập nhật nhãn %d cho nút %d", label, btn_id);
    } else {
        ESP_LOGW(TAG, "Nút %d không hợp lệ", btn_id);
    }

    if (is_ack == OXII_MESH_FLAG_ACK) {
        oxii_mesh_tid_system_confirm_ack(OXII_MESH_GATEWAY_G_ADDR, msg->data[0]);
    }
}

void node_handle_onoff_all(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t tid = msg->data[0];
    uint8_t state = (tid == TID_CTRL_ONOFF_ON_ALL) ? 1 : 0;
    
    for (size_t i = 1; i <= oxii_button_led_get_max_button(); i++) {
        oxii_button_led_set_switch_state(i, state);
        vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(30,40)));
    }
    
    button_cmd.button_state = state ? 0x0f : 0x00;
    ESP_LOGI(TAG, "%s tất cả", state ? "Bật" : "Tắt");
    oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, 
                                     button_cmd.button_id, 
                                     button_cmd.button_state);
    node_flags.is_sync_btn = false;
    node_flags.last_rx_tick = xTaskGetTickCount();
}

// ===== Hàm get handler và process message =====

node_tid_handler_t node_get_tid_handler(uint8_t tid)
{
    // Tìm kiếm trong mapping table
    for (uint8_t i = 0; i < NODE_TID_HANDLER_MAP_SIZE; i++) {
        if (node_tid_handler_map[i].tid_value == tid) {
            return node_tid_handler_map[i].handler;
        }
    }
    ESP_LOGW("TID_HANDLER", "❌ Không tìm thấy handler cho TID %d\r\n", tid);
    return NULL;
}

bool node_process_tid_message(ble_mesh_tx_rx_msg_t *msg)
{
    if (!msg || msg->length < 2) {
        return false;
    }
    
    uint8_t tid = msg->data[0];
    
    // Sử dụng lookup table thay vì switch-case
    node_tid_handler_t handler = node_get_tid_handler(tid);
    if (handler) {
        handler(msg);
        return true;
    }
    
    return false; // TID không được hỗ trợ
} 