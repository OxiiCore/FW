#include "handle_tid.h"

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
};

#define TID_HANDLER_MAP_SIZE (sizeof(tid_handler_map) / sizeof(tid_handler_map[0]))

// Cache cho node lookup
static struct {
    uint16_t addr;
    int8_t idx;
} node_cache = {0, -1};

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
                    }
                }
            }
        }
        
        gateway[is_node_exist].timeout_cnt = 0;
        gateway[is_node_exist].button_state = msg->data[2];
        
        // Direct MQTT publishing
        oxii_mqtt_publish_mesh_switch_status(msg->addr, msg->data[2]);  
        
    } else {
        // Node không tồn tại trong danh sách - thêm lại vào danh sách
        ESP_LOGW("TID_HANDLER", "🔄 Node %d đã bị xóa, thêm lại vào danh sách với trạng thái 0x%02X", 
                 msg->addr, msg->data[2]);
        
        // Thêm node vào lại danh sách và cập nhật trạng thái hiện tại
        check_alive_node(msg, msg->data[2]);
        
        // MQTT status đã được publish trong add_mesh_node, không cần publish lại
        ESP_LOGI("TID_HANDLER", "✅ Node %d đã được thêm lại vào danh sách thành công", msg->addr);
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
    uint8_t is_ack = msg->data[1];

    // Xử lý các TID đặc biệt
    if (tid == TID_CTRL_ONOFF_LABEL_SET || tid == TID_SYSTEM_CRONJOB_SET) {
        if (is_ack == OXII_MESH_FLAG_CONFRM_ACK) {
            oxii_mqtt_publish_mesh_confirm_tid(msg->addr, tid, 0);
        }
        return true;
    }
    
    tid_handler_t handler = get_tid_handler(tid);
    if (handler) {
        handler(msg);
        return true;
    }
    
    return false;
}