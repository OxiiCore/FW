#include "handle_tid.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_mqtt_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_common.h"
#include "oxii_database.h"
#include "oxii_network_quality.h"
#include "oxii_mqtt_manager.h"


static int8_t add_mesh_node(const oxii_ble_mesh_node_info_t *node_info);

// Khai báo extern cho các biến từ app_gateway cần truy cập
extern oxii_ble_mesh_node_info_t gateway[MAX_DEVICE_ON_BLE_MESH];
extern uint8_t number_of_node;
extern oxii_button_label_group_t btn_label_group;
extern bool is_mqtt_connected;
extern char net_key[35];
extern char app_key[35];



// Mapping table từ TID value sang handler function
typedef struct {
    uint8_t tid_value;
    tid_handler_t handler;
} tid_handler_map_t;

static const tid_handler_map_t tid_handler_map[] = {
    {TID_SYSTEM_ALIVE, handle_system_alive},
    {TID_SYSTEM_TIMESTAMP_GET, handle_timestamp_get},
    {TID_CTRL_ONOFF_SYNC, handle_onoff_sync},
    {TID_SYSTEM_DEVICE_INFO, handle_device_info},
    {TID_CTRL_ONOFF_LABEL_SYNC, handle_onoff_label_sync},
    {TID_SYSTEM_CRONJOB_SET, handle_cronjob_set},
    {TID_CTRL_ONOFF_LABEL_SET, handle_onoff_label_set},
    {TID_CTRL_ONOFF_GROUP_SYNC, handle_onoff_group_sync},
    {TID_CTRL_ONOFF_GROUP_SET, handle_onoff_group_set},
    {TID_CTRL_ONOFF_GROUP_SET_LINKED_DEVICE, handle_onoff_group_set_linked_device},
};

#define TID_HANDLER_MAP_SIZE (sizeof(tid_handler_map) / sizeof(tid_handler_map[0]))

// Cache cho node lookup
static struct {
    uint16_t addr;
    int8_t idx;
} node_cache = {0, -1};

// MQTT Batching để tránh spam cho cùng 1 node
static struct {
    uint16_t addr;
    uint8_t button_state;
    uint32_t last_publish_time;
    bool pending;
} mqtt_batch = {0, 0, 0, false};

#define MQTT_BATCH_DELAY_MS  500  // Batch MQTT messages trong 500ms

// ✅ Cải thiện: Multi-node batching với operation context
typedef struct {
    uint16_t addr;
    uint8_t button_state;
    uint32_t timestamp;
} mqtt_batch_item_t;

static struct {
    mqtt_batch_item_t items[10];  // Hỗ trợ tối đa 10 nodes cùng lúc
    uint8_t count;
    uint32_t operation_start_time;
    bool operation_active;
} mqtt_multi_batch = {0};

#define MQTT_MULTI_BATCH_DELAY_MS  800   // Tăng lên 800ms để bắt sequential operations
#define MQTT_OPERATION_TIMEOUT_MS  2000  // Timeout cho 1 operation

static void publish_batched_mqtt_if_needed(void)
{
    if (mqtt_batch.pending) {
        uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
        if (current_time - mqtt_batch.last_publish_time >= MQTT_BATCH_DELAY_MS) {
            oxii_mqtt_publish_mesh_switch_status(mqtt_batch.addr, mqtt_batch.button_state);
            // ESP_LOGI("TID_BATCH", "📤 Batched MQTT: Node %d, Final State=0x%02X (after %lu ms)", 
            //         mqtt_batch.addr, mqtt_batch.button_state, 
            //         current_time - mqtt_batch.last_publish_time);
            mqtt_batch.pending = false;
        }
    }
}

// ✅ Cải thiện: Multi-node batch processing
static void publish_multi_batch_if_needed(void)
{
    if (!mqtt_multi_batch.operation_active || mqtt_multi_batch.count == 0) {
        return;
    }
    
    uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
    uint32_t operation_elapsed = current_time - mqtt_multi_batch.operation_start_time;
    
    // Publish nếu timeout hoặc đã đủ delay
    if (operation_elapsed >= MQTT_MULTI_BATCH_DELAY_MS || 
        operation_elapsed >= MQTT_OPERATION_TIMEOUT_MS) {
        
        ESP_LOGI("TID_MULTI_BATCH", "📦 Multi-batch MQTT: %d nodes after %lu ms", 
                mqtt_multi_batch.count, operation_elapsed);
        
        for (uint8_t i = 0; i < mqtt_multi_batch.count; i++) {
            oxii_mqtt_publish_mesh_switch_status(mqtt_multi_batch.items[i].addr, 
                                                 mqtt_multi_batch.items[i].button_state);
            ESP_LOGI("TID_MULTI_BATCH", "  ├── Node %d: State=0x%02X", 
                    mqtt_multi_batch.items[i].addr, mqtt_multi_batch.items[i].button_state);
        }
        
        // Reset multi-batch
        mqtt_multi_batch.count = 0;
        mqtt_multi_batch.operation_active = false;
    }
}

// ✅ Cải thiện: Smart batching với multi-node support
static void schedule_smart_mqtt_batch(uint16_t addr, uint8_t button_state)
{
    uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
    
    // Detect nếu đây là part của 1 operation (nhiều nodes cùng thời điểm)
    bool is_part_of_operation = false;
    if (mqtt_multi_batch.operation_active) {
        uint32_t operation_elapsed = current_time - mqtt_multi_batch.operation_start_time;
        if (operation_elapsed <= MQTT_OPERATION_TIMEOUT_MS) {
            is_part_of_operation = true;
        }
    }
    
    if (is_part_of_operation || mqtt_multi_batch.count > 0) {
        // ✅ Multi-node operation mode
        
        // Tìm node đã tồn tại trong batch
        int8_t existing_idx = -1;
        for (uint8_t i = 0; i < mqtt_multi_batch.count; i++) {
            if (mqtt_multi_batch.items[i].addr == addr) {
                existing_idx = i;
                break;
            }
        }
        
        if (existing_idx >= 0) {
            // Update existing node state
            mqtt_multi_batch.items[existing_idx].button_state = button_state;
            mqtt_multi_batch.items[existing_idx].timestamp = current_time;
            ESP_LOGD("TID_MULTI_BATCH", "🔄 Update in batch: Node %d, State=0x%02X", addr, button_state);
        } else if (mqtt_multi_batch.count < 10) {
            // Add new node to batch
            mqtt_multi_batch.items[mqtt_multi_batch.count].addr = addr;
            mqtt_multi_batch.items[mqtt_multi_batch.count].button_state = button_state;
            mqtt_multi_batch.items[mqtt_multi_batch.count].timestamp = current_time;
            mqtt_multi_batch.count++;
            ESP_LOGD("TID_MULTI_BATCH", "➕ Add to batch: Node %d, State=0x%02X (total=%d)", 
                    addr, button_state, mqtt_multi_batch.count);
        }
        
        // Start operation if not active
        if (!mqtt_multi_batch.operation_active) {
            mqtt_multi_batch.operation_start_time = current_time;
            mqtt_multi_batch.operation_active = true;
            ESP_LOGI("TID_MULTI_BATCH", "🚀 Start multi-batch operation");
        }
        
    } else {
        // ✅ Single node mode (fallback to original logic)
        if (mqtt_batch.pending && mqtt_batch.addr == addr) {
            // Cùng node - update state và reset timer
            mqtt_batch.button_state = button_state;
            mqtt_batch.last_publish_time = current_time;
            // ESP_LOGD("TID_BATCH", "🔄 Single batch update: Node %d, State=0x%02X", addr, button_state);
        } else {
            // Publish previous nếu khác node
            if (mqtt_batch.pending) {
                oxii_mqtt_publish_mesh_switch_status(mqtt_batch.addr, mqtt_batch.button_state);
                // ESP_LOGI("TID_BATCH", "📤 Single publish previous: Node %d", mqtt_batch.addr);
            }
            
            // Start new single batch
            mqtt_batch.addr = addr;
            mqtt_batch.button_state = button_state;
            mqtt_batch.last_publish_time = current_time;
            mqtt_batch.pending = true;
            // ESP_LOGD("TID_BATCH", "🆕 New single batch: Node %d, State=0x%02X", addr, button_state);
        }
    }
}

static void schedule_batched_mqtt(uint16_t addr, uint8_t button_state)
{
    schedule_smart_mqtt_batch(addr, button_state);
}

static void check_alive_node(ble_mesh_tx_rx_msg_t *node, uint8_t btn_state)
{
    oxii_ble_mesh_node_info_t node_info = {
        .is_alive = true,
        .ttl = node->ttl,
        .rssi = node->rssi,
        .timeout_cnt = 0,
        .net_idx = node->net_idx,
        .app_idx = node->app_idx,
        .button_state = btn_state,
        .role = OXII_BLE_MESH_ROLE_NODE,
        .addr = node->addr,
        .last_alive_time = pdTICKS_TO_MS(xTaskGetTickCount())
    };
    
    // Khởi tạo retry arrays
    memset(node_info.data_to_send, 0, sizeof(node_info.data_to_send));
    memset(node_info.retry_cnt, 0, sizeof(node_info.retry_cnt));
    
    add_mesh_node(&node_info);
}

static int8_t check_mesh_node_exist(uint16_t addr) 
{
    // Kiểm tra cache trước
    if (node_cache.addr == addr) {
        return node_cache.idx;
    }

    for (uint8_t idx = 1; idx < number_of_node; idx++) {
        if (addr == gateway[idx].addr) {
            // Cập nhật cache
            node_cache.addr = addr;
            node_cache.idx = idx;
            return idx;
        }
    }
    return -1;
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
        gateway[idx].is_alive = true;
        gateway[idx].last_alive_time = pdTICKS_TO_MS(xTaskGetTickCount());
        gateway[idx].button_state = node_info->button_state;
        
        return idx;
    }

    // Thêm node mới vào cuối danh sách
    gateway[number_of_node] = *node_info;
    number_of_node++;

    ESP_LOGW("MESH_DISCOVERY", "🆕 Node mới tham gia: Addr=%d, Role=%d, Total=%d nodes", 
             node_info->addr, node_info->role, number_of_node);

    // Lưu danh sách node vào flash database khi có node mới
    save_node_list_to_database();

    // Cập nhật lên MQTT
    tid_update_list_node_to_mqtt();

    // Cập nhật trạng thái nút nhấn
    oxii_mqtt_publish_mesh_switch_status(node_info->addr, node_info->button_state);
    
    return number_of_node - 1;
}

// ===== Các hàm public (interface) =====

void tid_check_alive_node(ble_mesh_tx_rx_msg_t *node, uint8_t btn_state)
{
    check_alive_node(node, btn_state);
}

int8_t tid_check_mesh_node_exist(uint16_t addr)
{
    return check_mesh_node_exist(addr);
}

void tid_update_list_node_to_mqtt(void)
{
    ESP_LOGI("Gateway", "Số lượng node trong mạng===============");
    uint8_t alive_count = 0;
    for (uint8_t i = 0; i < number_of_node; i++) {
        const char* role_str = gateway[i].role == 1 ? "Gateway" :
                              gateway[i].role == 2 ? "Sub Gateway" : "Node";
        const char* status_str = gateway[i].is_alive ? "ONLINE" : "OFFLINE";
        
        ESP_LOGI("->", "%d. Addr: %d - %s [%s]", i+1, gateway[i].addr, role_str, status_str);
        
        if (gateway[i].is_alive) {
            alive_count++;
        }
    }
    ESP_LOGI("====", "Total: %d nodes (%d online, %d offline) ============", 
             number_of_node, alive_count, number_of_node - alive_count);

    if (!is_mqtt_connected) {
        ESP_LOGW("Gateway", "⚠️ MQTT chưa connected - bỏ qua gửi node list");
        return;
    }

    char *json = oxii_ble_node_info_to_json_string(gateway, number_of_node);
    time_t now;

    oxii_rtc_time_get_timestamp(&now);
    oxii_mqtt_publish_mesh_list_node_info(net_key, app_key, now, number_of_node, json);
    free(json);
}

// ===== Định nghĩa các hàm xử lý cho từng TID =====

void handle_system_alive(ble_mesh_tx_rx_msg_t *msg)
{
    check_alive_node(msg, msg->data[3]);
}

void handle_timestamp_get(ble_mesh_tx_rx_msg_t *msg)
{
    check_alive_node(msg, msg->data[3]);
    time_t time_now;
    if (oxii_rtc_time_get_timestamp(&time_now)) {
        oxii_mesh_tid_system_set_timestamp(msg->addr, (uint32_t)time_now);
    }
}

void handle_onoff_sync(ble_mesh_tx_rx_msg_t *msg)
{
    // ✅ Record mesh node RSSI sample cho network quality
    oxii_network_quality_add_mesh_rssi_sample(msg->rssi);
    
    // Đồng bộ trạng thái nút nhấn lên MQTT
    int8_t is_node_exist = check_mesh_node_exist(msg->addr); 
    if (is_node_exist > -1) {
        // Node đã tồn tại trong danh sách - cập nhật thông tin
        // Phân tích button response để xác định nút nào đã phản hồi
        uint8_t response_button_mask = (msg->data[2] >> 4) & 0x0f;
        uint8_t response_state = msg->data[2] & 0x0f;
        
        // Stop retry cho các nút đã phản hồi đúng
        for (uint8_t btn_idx = 0; btn_idx < 4; btn_idx++) {
            if ((response_button_mask >> btn_idx) & 0x01) {
                // Nút này đã phản hồi, kiểm tra state có đúng không
                if (gateway[is_node_exist].retry_cnt[btn_idx] > 0) {
                    uint8_t expected_state = (gateway[is_node_exist].data_to_send[btn_idx] & 0x0f) & (1 << btn_idx) ? 1 : 0;
                    uint8_t actual_state = (response_state >> btn_idx) & 0x01;
                    
                    if (expected_state == actual_state) {
                        // State đúng -> stop retry
                        gateway[is_node_exist].retry_cnt[btn_idx] = 0;
                        ESP_LOGI("TID_HANDLER0", "🟢 Nút %d node %d: state OK, stop retry", 
                                btn_idx + 1, msg->addr);
                        
                        // ✅ Record successful mesh command cho network quality
                        oxii_network_quality_record_mesh_command(true, 500); // Estimate 500ms response time
                    }
                }
            }
        }
        
        gateway[is_node_exist].timeout_cnt = 0;
        gateway[is_node_exist].button_state = msg->data[2];
        
        // ✅ Sử dụng batched MQTT thay vì direct publishing
        schedule_batched_mqtt(msg->addr, msg->data[2]);
        
    } else {
        // Node không tồn tại trong danh sách - thêm lại vào danh sách
        ESP_LOGW("TID_HANDLER", "🔄 Node %d đã bị xóa, thêm lại vào danh sách với trạng thái 0x%02X", 
                 msg->addr, msg->data[2]);
        
        // Thêm node vào lại danh sách và cập nhật trạng thái hiện tại
        check_alive_node(msg, msg->data[2]);
        
        // ❌ KHÔNG publish MQTT ở đây vì add_mesh_node() đã publish rồi
        ESP_LOGI("TID_HANDLER", "✅ Node %d đã được thêm lại vào danh sách (MQTT đã được gửi bởi add_mesh_node)", msg->addr);
    }
}

void handle_device_info(ble_mesh_tx_rx_msg_t *msg)
{
    // Xử lý thông tin thiết bị từ node - dữ liệu được nén
    if (msg->opcode == OXII_MESH_MODEL_OP_DATA_MPACK) {
        // Giải nén data từ length - 2
        oxii_device_info_t d_info = {0};
        if (oxii_app_mpack_data_decode_device_info(&d_info, msg->data, msg->length, 2)) {
            if (msg->data[1] == OXII_MESH_FLAG_ACK) {
                oxii_mesh_tid_system_confirm_ack(msg->addr, TID_SYSTEM_DEVICE_INFO);
            }
        }
    }
}

void handle_onoff_label_sync(ble_mesh_tx_rx_msg_t *msg)
{
    // Xử lý đồng bộ trạng thái theo label
    if (msg->length >= 4) {
        uint8_t label = msg->data[2];
        uint8_t state = msg->data[3];
        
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
    }
}

// ✅ NEW: Handle cronjob set commands from mobile app via BLE mesh
void handle_cronjob_set(ble_mesh_tx_rx_msg_t *msg)
{
    ESP_LOGI("TID_HANDLER", "🔍 DEBUG: Nhận cronjob msg từ node %d, length=%d", msg->addr, msg->length);
    
    // Debug: In ra dữ liệu nhận được
    ESP_LOGI("TID_HANDLER", "🔍 DEBUG: Data nhận được:");
    for (int i = 0; i < msg->length && i < 10; i++) {
        ESP_LOGI("TID_HANDLER", "  data[%d] = 0x%02X", i, msg->data[i]);
    }
    
    // Kiểm tra FLAG để phân biệt loại message
    if (msg->length == 2 && msg->data[1] == OXII_MESH_FLAG_CONFRM_ACK) {
        // Đây là confirmation message từ Node
        ESP_LOGI("TID_HANDLER", "✅ Nhận confirmation cronjob từ node %d", msg->addr);
        
        // ✅ GỬI CONFIRMATION LÊN MQTT ĐỂ BÁO CHO MOBILE APP
        oxii_mqtt_publish_mesh_confirm_tid(msg->addr, TID_SYSTEM_CRONJOB_SET, 0);
        
        ESP_LOGI("TID_HANDLER", "📱 Đã gửi confirmation lên MQTT cho Mobile App");
        return;
    }
    
    if (msg->length < 3) {
        ESP_LOGW("TID_HANDLER", "❌ Gói tin TID_SYSTEM_CRONJOB_SET quá ngắn: length=%d (cần >= 3)", msg->length);
        return;
    }

    // Đây là cronjob data message - xử lý JSON
    // Extract JSON data from message (skip TID and FLAG bytes)
    char buffer[200] = {0};
    size_t json_length = msg->length - 2;
    
    if (json_length > sizeof(buffer) - 1) {
        ESP_LOGE("TID_HANDLER", "❌ Cronjob data quá dài: %zu bytes", json_length);
        return;
    }

    // Copy JSON data
    for (size_t i = 2; i < msg->length; i++) {
        buffer[i-2] = msg->data[i];
    }
    buffer[json_length] = '\0';

    ESP_LOGI("TID_HANDLER", "📅 Nhận cronjob data từ node %d: %s", msg->addr, buffer);
    
    // Reuse existing handle_mesh_set_cronjob function from app_gateway
    extern void handle_mesh_set_cronjob(const char* json_data, size_t length);
    handle_mesh_set_cronjob(buffer, json_length);
}

void handle_onoff_label_set(ble_mesh_tx_rx_msg_t *msg)
{
    ESP_LOGI("TID_HANDLER", "🔍 DEBUG: Nhận lệnh onoff label set từ node %d, length=%d", msg->addr, msg->length);  

    oxii_mqtt_publish_mesh_confirm_tid(msg->addr, TID_CTRL_ONOFF_LABEL_SET, 0);
}

void handle_onoff_group_sync(ble_mesh_tx_rx_msg_t *msg)
{
    // Xử lý đồng bộ trạng thái theo group
    if (msg->length >= 4) {
        uint16_t group = (msg->data[2] << 8) | msg->data[3];
        uint8_t state = msg->data[4];
        
        // Tìm trong btn_label_group.btn_group
        for (size_t i = 0; i < 4; ++i) {
            for (size_t j = 0; j < 4; ++j) {
                if (btn_label_group.btn_group[i][j] == group) {
                    // Cập nhật trạng thái của nút nhấn theo group
                    oxii_button_led_set_switch_state(i + 1, state);
                    gateway[0].button_state &= ~(0x01 << i); // Xóa bit cũ
                    gateway[0].button_state |= (state << i); // Đặt bit mới
                    vTaskDelay(pdMS_TO_TICKS(30));
                }
            }
        }

        oxii_mqtt_publish_mesh_switch_status(gateway[0].addr, gateway[0].button_state);
    }
}

void handle_onoff_group_set(ble_mesh_tx_rx_msg_t *msg)
{
    ESP_LOGI("TID_HANDLER", "🔍 DEBUG: Nhận lệnh onoff group set từ node %d, length=%d", msg->addr, msg->length);
    oxii_mqtt_publish_mesh_confirm_group(msg->addr, msg->data[2] << 8 | msg->data[3], 1);   
}

void handle_onoff_group_set_linked_device(ble_mesh_tx_rx_msg_t *msg)
{
    ESP_LOGI("TID_HANDLER", "🔍 DEBUG: Nhận lệnh onoff group set linked device từ node %d, length=%d", msg->addr, msg->length);
    oxii_mqtt_publish_mesh_confirm_connect_multi(msg->addr, msg->data[2] << 8 | msg->data[3], 1);   
}


// ===== Bảng ánh xạ TID với các handler tương ứng =====

tid_handler_t get_tid_handler(uint8_t tid)
{    
    // Tìm kiếm trong mapping table
    for (uint8_t i = 0; i < TID_HANDLER_MAP_SIZE; i++) {
        if (tid_handler_map[i].tid_value == tid) {
            return tid_handler_map[i].handler;
        }
    }
    
    ESP_LOGW("TID_HANDLER", "❌ Không tìm thấy handler cho TID %d\r\n", tid);
    return NULL;
}

// ===== Hàm xử lý TID tối ưu - thay thế switch case =====

bool process_tid_message(ble_mesh_tx_rx_msg_t *msg)
{
    if (!msg || msg->length < 2) {
        return false;
    }
    
    uint8_t tid = msg->data[0];
    
    // Cache optimization - check if this is the same TID as before
    static uint8_t last_tid = 0xFF;
    static tid_handler_t cached_handler = NULL;
    
    tid_handler_t handler;
    if (tid == last_tid && cached_handler != NULL) {
        handler = cached_handler;
    } else {
        handler = get_tid_handler(tid);
        last_tid = tid;
        cached_handler = handler;
    }
    
    if (handler) {
        handler(msg);
        return true;
    }
    
    return false;
}

// ===== Public function để xử lý batched MQTT =====

void tid_process_batched_mqtt(void)
{
    publish_batched_mqtt_if_needed();      // Xử lý single-node batches
    publish_multi_batch_if_needed();       // Xử lý multi-node operation batches
}