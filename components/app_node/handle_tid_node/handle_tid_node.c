#include "handle_tid_node.h"
#include "oxii_ir_remote.h"
#include "tid_json.h"

// ============== HỆ THỐNG DUPLICATE DETECTION ==============
#define DUPLICATE_WINDOW_MS 500
#define MAX_RECENT_COMMANDS 10

typedef struct {
    uint8_t tid;
    uint16_t src_addr;
    uint32_t timestamp;
    uint8_t state;
} recent_node_command_t;

static recent_node_command_t recent_commands[MAX_RECENT_COMMANDS];
static uint8_t recent_cmd_index = 0;

static const char *TAG = "NODE_TID";

// Khai báo extern cho các biến từ app_node
extern oxii_button_command_t button_cmd;

// Extern cho node_flags struct từ oxii_app_node.c
extern struct {
    bool is_sync_timestamp;
    bool is_timer_done;
    bool is_sync_device_info;
    bool is_sync_btn;
    bool is_init_wifi_mqtt;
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
    {TID_CTRL_ONOFF_OFF_ALL, node_handle_onoff_all},
    {TID_CTRL_WIFI_WAKEUP, node_handle_wifi_wakeup},
    {TID_CTRL_ONOFF_GROUP_SYNC, node_handle_onoff_group_sync},
    {TID_CTRL_ONOFF_GROUP_SET, node_handle_onoff_group_set},
    {TID_CTRL_ONOFF_GROUP_SET_LINKED_DEVICE, node_handle_onoff_group_set_linked_device},
    {TID_CTRL_IR_SEND, node_handle_ir_send},
    {TID_CTRL_IR_HVAC, node_handle_ir_hvac},
};

#define NODE_TID_HANDLER_MAP_SIZE (sizeof(node_tid_handler_map) / sizeof(node_tid_handler_map[0]))

// ============== HÀM DUPLICATE DETECTION ==============
static bool is_duplicate_node_command(uint8_t tid, uint16_t addr, uint8_t state) {
    uint32_t now = xTaskGetTickCount();
    
    for (uint8_t i = 0; i < MAX_RECENT_COMMANDS; i++) {
        if (recent_commands[i].tid == tid && 
            recent_commands[i].src_addr == addr &&
            recent_commands[i].state == state &&
            (now - recent_commands[i].timestamp) < pdMS_TO_TICKS(DUPLICATE_WINDOW_MS)) {
            
            ESP_LOGD(TAG, "🔄 Phát hiện lệnh duplicate: TID=%d, State=%d", tid, state);
            return true;  // Phát hiện duplicate
        }
    }
    
    // Ghi lại lệnh mới
    recent_commands[recent_cmd_index] = (recent_node_command_t){
        .tid = tid,
        .src_addr = addr,
        .timestamp = now,
        .state = state
    };
    recent_cmd_index = (recent_cmd_index + 1) % MAX_RECENT_COMMANDS;
    
    return false;
}

// Smart response với staggered timing để tránh collision
static void smart_node_response(uint8_t button_id, uint8_t button_state) {
    // Tính delay dựa trên node address để tránh collision
    uint32_t base_delay = 30;  // 30ms cơ bản cho mọi node
    uint32_t random_jitter = oxii_common_random_int_range(0, 300);  // 0-300ms jitter ngẫu nhiên
    
    uint32_t total_delay = base_delay + random_jitter;
    
    // ESP_LOGW(TAG, "🔄 Smart response delay: %lums (addr=%d)", total_delay, node_prov.addr);
    vTaskDelay(pdMS_TO_TICKS(total_delay));
    
    oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, button_id, button_state);
    ESP_LOGI(TAG, "🔄 Đã gửi lệnh đồng bộ button %d với trạng thái %d", button_id, button_state);
}

// ===== Định nghĩa các hàm xử lý cho từng TID =====

void node_handle_onoff_set(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t button_id = (msg->data[2] >> 4) & 0x0f;
    uint8_t button_state = msg->data[2] & 0x0f;

    // ESP_LOGW(TAG, "🔍 button_id: %d", button_id);
    // ESP_LOGW(TAG, "🔍 button_state: %d", button_state);
    
    // ✅ KIỂM TRA DUPLICATE COMMAND
    if (is_duplicate_node_command(msg->data[0], msg->addr, msg->data[2])) {
        ESP_LOGD(TAG, "🚫 Bỏ qua lệnh duplicate onoff_set: ID=%d, State=%d", button_id, button_state);
        return;
    }
    
    uint8_t btn_s = 0;
    for (size_t j = 0; j < oxii_button_led_get_max_button(); j++) {
        if ((button_id >> j) & 0x01) {
            btn_s = (button_state >> j) & 0x01;
            oxii_button_led_set_switch_state(j+1, btn_s);
            // oxii_button_led_set_command(j, btn_s, false);
            
            // Cập nhật button state trực tiếp
            if (btn_s == 0) {
                button_cmd.button_state &= ~(1 << j);
            } else {
                button_cmd.button_state |= (1 << j);
            }
            
            vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(30,40)));
        }
    }
    
    // ✅ SMART RESPONSE với staggered timing
    smart_node_response(button_cmd.button_id, button_cmd.button_state);

    // Tìm Id của nút nhấn
    uint8_t btn_id = 0;
    for (size_t i = 0; i < oxii_button_led_get_max_button(); i++) {
        if (button_id & (1 << i)) {
            btn_id = i + 1;
        }
    }
    
    // Gửi lệnh đồng bộ cho group liên kết đa thiết bị
    for (int i = 0; i < oxii_button_led_get_max_button(); i++) {
        if (node_flags.btn_label_group.btn_group[btn_id - 1][i] != 0 \
            && node_flags.btn_label_group.btn_group[btn_id - 1][i] >= OXII_MESH_GROUP_ADDR_LINKED_DEVICE) {
            oxii_mesh_tid_control_onoff_group_sync(node_flags.btn_label_group.btn_group[btn_id - 1][i],
                node_flags.btn_label_group.btn_group[btn_id - 1][i], btn_s);
            ESP_LOGW(TAG, "🔍 btn_label_group.btn_group[%d][%d]: %d", btn_id - 1, i, node_flags.btn_label_group.btn_group[btn_id - 1][i]);
        }
    }
    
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
    
    ESP_LOGW(TAG, "Timestamp đã được đặt, bật cronjob check");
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
    ESP_LOGI(TAG, "🔍 DEBUG: Node nhận cronjob msg, length=%d", msg->length);
    
    // Debug: In ra dữ liệu nhận được
    ESP_LOGI(TAG, "🔍 DEBUG: Data nhận được:");
    for (int i = 0; i < msg->length && i < 20; i++) {
        ESP_LOGI(TAG, "  data[%d] = 0x%02X ('%c')", i, msg->data[i], 
                (msg->data[i] >= 32 && msg->data[i] <= 126) ? msg->data[i] : '?');
    }
    
    char buffer[200] = {};

    for (size_t i = 2; i < msg->length; i++) {
        buffer[i-2] = msg->data[i];
    }
    
    ESP_LOGI(TAG, "📅 Node xử lý cronjob JSON: %s", buffer);
    handle_mesh_set_cronjob(buffer, msg->length - 2);
}

void node_handle_onoff_label_sync(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t label = msg->data[2];
    uint8_t state = msg->data[3];
    
    // ✅ KIỂM TRA DUPLICATE COMMAND (dùng label làm key)
    uint8_t command_key = (label << 1) | state;  // Unique key cho label+state
    if (is_duplicate_node_command(msg->data[0], msg->addr, command_key)) {
        ESP_LOGD(TAG, "🚫 Bỏ qua lệnh duplicate label_sync: Label=%d, State=%d", label, state);
        return;
    }
    
    for (size_t i = 0; i < oxii_button_led_get_max_button(); ++i) {
        if (node_flags.btn_label_group.btn_label[i] == label) {
            oxii_button_led_set_switch_state(i + 1, state);
            button_cmd.button_state &= ~(0x01 << i); // Xóa bit cũ
            button_cmd.button_state |= (state << i); // Đặt bit mới
            vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(30,40)));
        }
    }
    ESP_LOGI(TAG, "Nhận lệnh đồng bộ nhãn %d với trạng thái %d", label, state);
    
    // ✅ SMART RESPONSE với staggered timing
    smart_node_response(button_cmd.button_id, button_cmd.button_state);
    
    node_flags.is_sync_btn = false;
    node_flags.last_rx_tick = xTaskGetTickCount();
}

void node_handle_onoff_label_set(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t is_ack = msg->data[1];
    uint8_t label = msg->data[2];
    uint8_t btn_id = msg->data[3];
    
    // ✅ KIỂM TRA DUPLICATE COMMAND (dùng label+btn_id làm key)
    uint8_t command_key = (label << 4) | btn_id;  // Unique key cho label+btn_id
    if (is_duplicate_node_command(msg->data[0], msg->addr, command_key)) {
        ESP_LOGD(TAG, "🚫 Bỏ qua lệnh duplicate label_set: Label=%d, Btn=%d", label, btn_id);
        return;
    }
    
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
    
    // ✅ KIỂM TRA DUPLICATE COMMAND
    if (is_duplicate_node_command(tid, msg->addr, state)) {
        ESP_LOGD(TAG, "🚫 Bỏ qua lệnh duplicate: %s tất cả", state ? "Bật" : "Tắt");
        return;  // Bỏ qua xử lý lệnh duplicate
    }
    
    // Thiết lập tất cả các nút
    for (size_t i = 1; i <= oxii_button_led_get_max_button(); i++) {
        oxii_button_led_set_switch_state(i, state);
        vTaskDelay(pdMS_TO_TICKS(30));
    }
    
    button_cmd.button_state = state ? 0x0f : 0x00;
    ESP_LOGI(TAG, "%s tất cả", state ? "Bật" : "Tắt");
    
    // ✅ SMART RESPONSE với staggered timing
    smart_node_response(button_cmd.button_id, button_cmd.button_state);
    
    node_flags.is_sync_btn = false;
    node_flags.last_rx_tick = xTaskGetTickCount();
}

void node_handle_wifi_wakeup(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t wifi_wakeup = msg->data[2];
    ESP_LOGI(TAG, "🔄 Nhận lệnh Wifi Wakeup: %d", wifi_wakeup);
    if (wifi_wakeup) {
        node_flags.is_init_wifi_mqtt = true;
    }
}

void node_handle_onoff_group_sync(ble_mesh_tx_rx_msg_t *msg)
{
   // Xử lý đồng bộ trạng thái theo group
   if (msg->length >= 4) {
        uint16_t group = (msg->data[2] << 8) | msg->data[3];
        uint8_t state = msg->data[4];
        
        // Tìm trong btn_label_group.btn_group
        for (size_t i = 0; i < 4; ++i) {
            for (size_t j = 0; j < 4; ++j) {
                if (node_flags.btn_label_group.btn_group[i][j] == group) {
                    ESP_LOGW(TAG, "🔍 node_flags.btn_label_group.btn_group[%d][%d]: %d", i, j, node_flags.btn_label_group.btn_group[i][j]);
                    // Cập nhật trạng thái của nút nhấn theo group
                    oxii_button_led_set_switch_state(i + 1, state);
                    button_cmd.button_state &= ~(0x01 << i); // Xóa bit cũ
                    button_cmd.button_state |= (state << i); // Đặt bit mới
                    vTaskDelay(pdMS_TO_TICKS(30));
                }
            }
        }

        ESP_LOGI(TAG, "Nhận lệnh đồng bộ group %d với trạng thái %d", group, state);

        // ✅ SMART RESPONSE với staggered timing
        smart_node_response(button_cmd.button_id, button_cmd.button_state);
        
        node_flags.is_sync_btn = false;
        node_flags.last_rx_tick = xTaskGetTickCount();
    }
}


void node_handle_onoff_group_set(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t is_ack = msg->data[1];
    uint16_t group = (msg->data[2] << 8) | msg->data[3];
    uint8_t act = msg->data[4];
    uint8_t lid[4] = {0};
    for (size_t i = 0; i < 4; i++) {
        lid[i] = msg->data[5 + i];
    }

    if (act == 1) {    
        // ✅ KIỂM TRA DUPLICATE COMMAND (dùng label+btn_id làm key)
        // Unique key cho group+btn_id
        uint8_t command_key = (group << 8) | lid[0]; 
        if (is_duplicate_node_command(msg->data[0], msg->addr, command_key)) {
            ESP_LOGD(TAG, "🚫 Bỏ qua lệnh duplicate group_set: Group=%d, Btn=%d", group, lid[0]);
            return;
        }
        
        if (lid[0] <= oxii_button_led_get_max_button()) {
            for (size_t i = 0; i < 4 && lid[i] != 0; ++i) {
                // Tìm slot trống để thêm group
                bool slot_found = false;
                for (size_t j = 0; j < 4; ++j) {    
                    if (node_flags.btn_label_group.btn_group[lid[i] - 1][j] == 0) {
                        node_flags.btn_label_group.btn_group[lid[i] - 1][j] = group;
                        oxii_database_write_btn_label_group(node_flags.btn_label_group);
                        oxii_ble_mesh_subcribe_group_addr(msg->addr, group);
                        oxii_ble_mesh_sync_model_group_subscriptions(node_flags.btn_label_group.btn_label, 
                                                                    oxii_button_led_get_max_button());
                        ESP_LOGI(TAG, "[GROUP] Thêm nút %d: addr=%d vào group %d", lid[i], msg->addr, group);   
                        slot_found = true;
                        break;
                    }
                }   
                
                // ✅ BÁO LỖI KHI KHÔNG CÓ SLOT TRỐNG
                if (!slot_found) {
                    ESP_LOGW(TAG, "❌ [GROUP] Lỗi: Nút %d đã đầy 4 group, không thể thêm group %d", 
                            lid[i], group);
                    return;
                }
            }
            
        } else {
            ESP_LOGW(TAG, "[GROUP] Nút %d không hợp lệ", lid[0]);
        }
    } else {
        // Xóa nút khỏi group
        for (size_t i = 0; i < 4 && lid[i] != 0; ++i) {
            for (size_t j = 0; j < 4; ++j) {
                if (node_flags.btn_label_group.btn_group[lid[i] - 1][j] == group) {
                    node_flags.btn_label_group.btn_group[lid[i] - 1][j] = 0;
                    oxii_database_write_btn_label_group(node_flags.btn_label_group);
                    oxii_ble_mesh_unsubcribe_group_addr(msg->addr, group);
                    oxii_ble_mesh_sync_model_group_subscriptions(node_flags.btn_label_group.btn_label, 
                                                                oxii_button_led_get_max_button());
                    ESP_LOGI(TAG, "[GROUP] Xóa nút %d: addr=%d khỏi group %d", lid[i], msg->addr, group);   
                    break;
                }
            }
        }
    }

    if (is_ack == OXII_MESH_FLAG_ACK) {
        oxii_mesh_tid_system_confirm_ack(OXII_MESH_GATEWAY_G_ADDR, msg->data[0]);
    }
}

void node_handle_onoff_group_set_linked_device(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t is_ack = msg->data[1];
    uint16_t group = (msg->data[2] << 8) | msg->data[3];
    uint8_t act = msg->data[4];
    uint8_t lid[4] = {0};
    for (size_t i = 0; i < 4; i++) {
        lid[i] = msg->data[5 + i];
    }

    if (act == 1) {    
        // ✅ KIỂM TRA DUPLICATE COMMAND (dùng label+btn_id làm key)
        // Unique key cho group+btn_id
        uint8_t command_key = (group << 8) | lid[0]; 
        if (is_duplicate_node_command(msg->data[0], msg->addr, command_key)) {
            ESP_LOGD(TAG, "🚫 Bỏ qua lệnh duplicate group_set: Group=%d, Btn=%d", group, lid[0]);
            return;
        }
        
        if (lid[0] <= oxii_button_led_get_max_button()) {
            for (size_t i = 0; i < 4 && lid[i] != 0; ++i) {
                // Tìm slot trống để thêm group
                bool slot_found = false;
                for (size_t j = 0; j < 4; ++j) {    
                    if (node_flags.btn_label_group.btn_group[lid[i] - 1][j] == 0) {
                        node_flags.btn_label_group.btn_group[lid[i] - 1][j] = group;
                        oxii_database_write_btn_label_group(node_flags.btn_label_group);
                        oxii_ble_mesh_subcribe_group_addr(msg->addr, group);
                        oxii_ble_mesh_sync_model_group_subscriptions(node_flags.btn_label_group.btn_label, 
                                                                    oxii_button_led_get_max_button());
                        ESP_LOGI(TAG, "[GROUP] Thêm nút %d: addr=%d vào group %d", lid[i], msg->addr, group);   
                        slot_found = true;
                        break;
                    }
                }   
                
                // ✅ BÁO LỖI KHI KHÔNG CÓ SLOT TRỐNG
                if (!slot_found) {
                    ESP_LOGW(TAG, "❌ [GROUP] Lỗi: Nút %d đã đầy 4 group, không thể thêm group %d", 
                            lid[i], group);
                    return;
                }
            }
            
        } else {
            ESP_LOGW(TAG, "[GROUP] Nút %d không hợp lệ", lid[0]);
        }
    } else {
        // Xóa nút khỏi group
        for (size_t i = 0; i < 4 && lid[i] != 0; ++i) {
            for (size_t j = 0; j < 4; ++j) {
                if (node_flags.btn_label_group.btn_group[lid[i] - 1][j] == group) {
                    // Đếm số element còn lại trong group trước khi xóa
                    int group_count = 0;
                    for (int btn = 0; btn < oxii_button_led_get_max_button(); ++btn) {
                        for (int grp = 0; grp < 4; ++grp) {
                            if (node_flags.btn_label_group.btn_group[btn][grp] == group) {
                                group_count++;
                            }
                        }
                    }
                    
                    node_flags.btn_label_group.btn_group[lid[i] - 1][j] = 0;
                    oxii_database_write_btn_label_group(node_flags.btn_label_group);
                    ESP_LOGW(TAG, "Xoa nút %d khỏi group %d", lid[i], group);
                    
                    // Chỉ unsubscribe khi group chỉ còn 1 element
                    if (group_count == 2) {
                        oxii_ble_mesh_unsubcribe_group_addr(msg->addr, group);
                        ESP_LOGI(TAG, "[GROUP] Unsubscribe group %d vì chỉ còn 1 element", group);
                    }
                    
                    oxii_ble_mesh_sync_model_group_subscriptions(node_flags.btn_label_group.btn_label, 
                                                                oxii_button_led_get_max_button());
                    ESP_LOGI(TAG, "[GROUP] Xóa nút %d: addr=%d khỏi group %d (còn %d elements)", 
                             lid[i], msg->addr, group, group_count - 1);   
                    break;
                }
            }
        }
    }

    if (is_ack == OXII_MESH_FLAG_ACK) {
        oxii_mesh_tid_system_confirm_ack(OXII_MESH_GATEWAY_G_ADDR, msg->data[0]);
    }
}

void node_handle_ir_send(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t is_ack = msg->data[1];
    uint8_t protocol = msg->data[2];
    uint32_t data = (msg->data[3] << 24) | (msg->data[4] << 16) | (msg->data[5] << 8) | msg->data[6];
    uint8_t bits = msg->data[7];
    uint8_t repeat = msg->data[8];
    oxii_ir_non_ac_cmd_t ir_cmd = {0};

    ESP_LOGI(TAG, "🔄 Nhận lệnh IR SEND: Protocol=%d, Data=0x%08X, Bits=%d, Repeat=%d", 
            (int)protocol, (unsigned int)data, (int)bits, (int)repeat);  

    // Mapping từ protocol sang string tương ứng
    switch (protocol) {
        case PROTOCOL_SAMSUNG:
            strncpy(ir_cmd.protocol, "SAMSUNG", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_PANASONIC:
            strncpy(ir_cmd.protocol, "PANASONIC", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_LG:
            strncpy(ir_cmd.protocol, "LG", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_TCL:
            strncpy(ir_cmd.protocol, "TCL", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_TOSHIBA:
            strncpy(ir_cmd.protocol, "TOSHIBA", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_WHIRLPOOL:
            strncpy(ir_cmd.protocol, "WHIRLPOOL", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_GREE:
            strncpy(ir_cmd.protocol, "GREE", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_MIDEA:
            strncpy(ir_cmd.protocol, "MIDEA", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_FUJITSU:
            strncpy(ir_cmd.protocol, "FUJITSU", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_HITACHI:
            strncpy(ir_cmd.protocol, "HITACHI", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_SANYO:    
            strncpy(ir_cmd.protocol, "SANYO", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_FUNIKI:
            strncpy(ir_cmd.protocol, "FUNIKI", sizeof(ir_cmd.protocol));
            break;
        case PROTOCOL_ELECTRA:  
            strncpy(ir_cmd.protocol, "ELECTRA", sizeof(ir_cmd.protocol));
            break;
        default:
            ESP_LOGW(TAG, "❌ [IR SEND] Protocol %d không hợp lệ", protocol);
            break;
    }

    ir_cmd.data = data;
    ir_cmd.bits = bits;
    ir_cmd.repeat = repeat;

    // Gửi lệnh IR tới IR bridge    
    esp_err_t ret = oxii_ir_send_code(ir_cmd.protocol, ir_cmd.data, ir_cmd.bits);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "✅ IR command sent successfully");
    } else {
        ESP_LOGE(TAG, "❌ Failed to send IR command: %s", esp_err_to_name(ret));
    }

    if (is_ack == OXII_MESH_FLAG_ACK) {
        oxii_mesh_tid_system_confirm_ack(OXII_MESH_GATEWAY_G_ADDR, msg->data[0]);
    }   
}

void node_handle_ir_hvac(ble_mesh_tx_rx_msg_t *msg)
{
    uint8_t is_ack = msg->data[1];
    uint8_t vendor = msg->data[2];
    uint8_t power = msg->data[3];
    uint8_t mode = msg->data[4];
    uint8_t temp = msg->data[5];
    uint8_t fan_speed = msg->data[6];
    uint8_t swing_h = msg->data[7];
    uint8_t swing_v = msg->data[8];
    oxii_ir_ac_cmd_t ir_cmd = {0};

    ESP_LOGI(TAG, "🔄 Nhận lệnh IR HVAC: Vendor=%d, Power=%d, Mode=%d, Temp=%d, Fan=%d, SwingH=%d, SwingV=%d", 
            vendor, power, mode, temp, fan_speed, swing_h, swing_v);
   
    // Mapping từ vendor, mode, temp, fan_speed sang string tương ứng
    switch (vendor) {
        case VENDOR_DAIKIN:
            strncpy(ir_cmd.vendor, "DAIKIN", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_SAMSUNG:
            strncpy(ir_cmd.vendor, "SAMSUNG", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_PANASONIC:
            strncpy(ir_cmd.vendor, "PANASONIC", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_LG:
            strncpy(ir_cmd.vendor, "LG", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_TCL:
            strncpy(ir_cmd.vendor, "TCL", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_TOSHIBA:
            strncpy(ir_cmd.vendor, "TOSHIBA", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_WHIRLPOOL:
            strncpy(ir_cmd.vendor, "WHIRLPOOL", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_GREE:
            strncpy(ir_cmd.vendor, "GREE", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_MIDEA:
            strncpy(ir_cmd.vendor, "MIDEA", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_FUJITSU:
            strncpy(ir_cmd.vendor, "FUJITSU", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_HITACHI:    
            strncpy(ir_cmd.vendor, "HITACHI", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_SANYO:
            strncpy(ir_cmd.vendor, "SANYO", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_FUNIKI: 
            strncpy(ir_cmd.vendor, "FUNIKI", sizeof(ir_cmd.vendor));
            break;
        case VENDOR_ELECTRA:
            strncpy(ir_cmd.vendor, "ELECTRA", sizeof(ir_cmd.vendor));
            break;
        default:
            ESP_LOGW(TAG, "❌ [IR HVAC] Vendor %d không hợp lệ", vendor);
            break;
    }

    // Mapping từ mode sang string tương ứng
    switch (mode) {
        case MODE_COOL:
            strncpy(ir_cmd.mode, "Cool", sizeof(ir_cmd.mode));
            break;
        case MODE_HEAT:
            strncpy(ir_cmd.mode, "Heat", sizeof(ir_cmd.mode));
            break;
        case MODE_DRY:
            strncpy(ir_cmd.mode, "Dry", sizeof(ir_cmd.mode));
            break;
        case MODE_FAN:
            strncpy(ir_cmd.mode, "Fan", sizeof(ir_cmd.mode));
            break;
        case MODE_AUTO:
            strncpy(ir_cmd.mode, "Auto", sizeof(ir_cmd.mode));
            break;
        default:
            ESP_LOGW(TAG, "❌ [IR HVAC] Mode %d không hợp lệ", mode);
            break;
    }

    // Mapping từ power sang string tương ứng
    switch (power) {
        case POWER_ON:
            strncpy(ir_cmd.power, "On", sizeof(ir_cmd.power));
            break;
        case POWER_OFF:
            strncpy(ir_cmd.power, "Off", sizeof(ir_cmd.power));
            break;
    }

    // Mapping từ temp(nhiet do) sang string
    char temp_str[16] = {0};
    snprintf(temp_str, sizeof(temp_str), "%d", temp);
    strncpy(ir_cmd.temp, temp_str, sizeof(ir_cmd.temp));

    // Mapping từ fan_speed sang string tương ứng
    switch (fan_speed) {
        case FAN_SPEED_LOW:
            strncpy(ir_cmd.fan_speed, "Low", sizeof(ir_cmd.fan_speed));
            break;
        case FAN_SPEED_MEDIUM:
            strncpy(ir_cmd.fan_speed, "Medium", sizeof(ir_cmd.fan_speed));
            break;
        case FAN_SPEED_HIGH:
            strncpy(ir_cmd.fan_speed, "High", sizeof(ir_cmd.fan_speed));
            break;
        default:
            ESP_LOGW(TAG, "❌ [IR HVAC] Fan speed %d không hợp lệ", fan_speed);
            break;
    }

    // Mapping từ swing_h sang string tương ứng
    switch (swing_h) {
        case SWING_H_OFF:
            strncpy(ir_cmd.swing_h, "Off", sizeof(ir_cmd.swing_h));
            break;
        case SWING_H_ON:
            strncpy(ir_cmd.swing_h, "On", sizeof(ir_cmd.swing_h));
            break;
    }

    // Mapping từ swing_v sang string tương ứng
    switch (swing_v) {
        case SWING_V_OFF:
            strncpy(ir_cmd.swing_v, "Off", sizeof(ir_cmd.swing_v));
            break;
        case SWING_V_ON:
            strncpy(ir_cmd.swing_v, "On", sizeof(ir_cmd.swing_v));
            break;
    }

    // Gửi lệnh IR AC tới IR bridge
    esp_err_t ret = oxii_ir_ac_send_std(&ir_cmd);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "✅ AC command sent successfully");
        // Lưu lệnh AC gần nhất để VOICE dùng lại cấu hình vendor/mode/temp/fan
        oxii_ir_set_last_ac_cmd(&ir_cmd);
    } else {
        ESP_LOGE(TAG, "❌ Failed to send AC command: %s", esp_err_to_name(ret));
    }   

    if (is_ack == OXII_MESH_FLAG_ACK) {
        oxii_mesh_tid_system_confirm_ack(OXII_MESH_GATEWAY_G_ADDR, msg->data[0]);
    }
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