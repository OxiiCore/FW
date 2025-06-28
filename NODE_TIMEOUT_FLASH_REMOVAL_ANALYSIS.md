# ⚠️ Node Timeout Flash Removal Analysis - Critical Issue

## 🎯 **Câu hỏi gốc**: Node bị loại bỏ sau 30 phút có bị xóa khỏi flash không?

## ✅ **Câu trả lời**: **CÓ** - Node BỊ XÓA KHỎI FLASH khi timeout!

---

## 🔍 **Chi tiết cơ chế timeout và removal**

### 1. **Timeout Configuration**
```c
// components/oxii_common/include/oxii_network_config.h
#define OXII_GATEWAY_NODE_TIMEOUT_FIXED_MINUTES     30          // 30 phút cố định
#define OXII_GATEWAY_NODE_TIMEOUT_FIXED_MS          (30 * 60 * 1000)  // 1,800,000ms
#define OXII_GATEWAY_TIMEOUT_COUNT_THRESHOLD        1           // 1 lần timeout = loại ngay
#define OXII_GATEWAY_CHECK_INTERVAL_MS              (7.5 * 60 * 1000) // Check mỗi 7.5 phút

// components/app_gateway/oxii_app_gateway.c  
#define COUNTER_TO_CHECK_ALIVE        OXII_GATEWAY_TIMEOUT_COUNT_THRESHOLD  // 1 lần timeout
```

### 2. **Timeout Logic Flow**
```c
// app_process_timer_check_nodes() - gọi mỗi 7.5 phút
static void app_process_timer_check_nodes(void)
{
    uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
    
    for (size_t i = 1; i < number_of_node; i++) {
        if (!gateway[i].is_alive) continue;
        
        uint32_t elapsed = current_time - gateway[i].last_alive_time;
        uint32_t timeout_threshold = gateway_network_monitor.adaptive_timeout_interval;  // 30 phút
        
        if (elapsed > timeout_threshold) {  // > 30 phút không phản hồi
            gateway[i].timeout_cnt++;       // Tăng counter
            
            if (gateway[i].timeout_cnt > COUNTER_TO_CHECK_ALIVE) {  // > 1 = remove ngay
                gateway[i].timeout_cnt = 0;
                gateway[i].is_alive = false;
                ESP_LOGW(TAG, "Node %d không hoạt động. Gỡ ra khỏi mạng", gateway[i].addr);
                
                app_remove_mesh_node(gateway[i].addr);  // 🚨 XÓA KHỎI FLASH!
            }
        }
    }
}
```

### 3. **Node Removal Process**
```c
static int8_t app_remove_mesh_node(uint16_t addr) 
{
    int8_t idx = tid_check_mesh_node_exist(addr);
    if (idx == -1) return -1;
    
    // 1. Giảm số lượng node
    number_of_node--;
    
    // 2. Cập nhật memory array (dịch chuyển elements)
    for (uint8_t i = idx + 1; i < number_of_node; i++) {
        gateway[i] = gateway[i + 1];
    }
    
    // 3. 🚨 LƯU VÀO FLASH DATABASE - XÓA VĨNH VIỄN!
    save_node_list_to_database();
    
    // 4. Cập nhật lên MQTT
    tid_update_list_node_to_mqtt();
    
    return 0;
}
```

### 4. **Flash Database Update**
```c
void save_node_list_to_database(void)
{
    oxii_database_node_of_gateway_t db_list = {0};
    
    // Copy data từ gateway array vào database structure
    db_list.num_of_node = number_of_node;  // SỐ LƯỢNG ĐÃ GIẢM!
    for (uint8_t i = 0; i < number_of_node && i < 100; i++) {
        db_list.addr[i] = gateway[i].addr;  // NODE BỊ REMOVE KHÔNG CÓ TRONG ARRAY!
        db_list.role[i] = (uint8_t)gateway[i].role;
    }
    
    // 🚨 LƯU VÀO FLASH - NODE BỊ XÓA VĨNH VIỄN!
    oxii_database_write_mesh_node_list(db_list);
    ESP_LOGI(TAG, "💾 Đã lưu danh sách %d nodes vào flash database", number_of_node);
}
```

---

## ⚠️ **VẤN ĐỀ NGHIÊM TRỌNG**

### 1. **Node bị xóa vĩnh viễn khỏi flash**
- ✅ **Xác nhận**: Node bị remove SAU 30 phút không phản hồi
- ✅ **Xác nhận**: `save_node_list_to_database()` được gọi → ghi đè flash
- ✅ **Xác nhận**: Node KHÔNG còn trong database khi gateway reboot

### 2. **Timeline chính xác**
```
Node không phản hồi → Timeout tính từ last_alive_time
├── 0 phút: Node hoạt động bình thường  
├── 30 phút: Node vượt timeout_threshold
├── 30 phút + X: gateway[i].timeout_cnt++ (X = thời điểm check tiếp theo)
└── 30 phút + X: timeout_cnt > 1 → REMOVE & XÓA KHỎI FLASH
```

**Thời gian thực tế**: **30-37.5 phút** (tùy thuộc check interval 7.5 phút)

### 3. **Recovery Flow khi gateway reboot**
```c
// Khôi phục từ flash khi gateway khởi động
oxii_database_node_of_gateway_t db_list = oxii_database_read_mesh_node_list();
ESP_LOGI(TAG, "💾 Database có %d nodes đã lưu từ lần trước", db_list.num_of_node);

if (db_list.num_of_node > 1) {
    // Khôi phục nodes từ database
    for (uint8_t i = 1; i < number_of_node && i < 100; i++) {
        gateway[i].addr = db_list.addr[i];  // NODE BỊ XÓA SẼ KHÔNG CÓ TẠI ĐÂY!
        gateway[i].role = (oxii_ble_mesh_role_t)db_list.role[i];
        gateway[i].is_alive = true;   // Assume alive
    }
}
```

---

## 🚨 **IMPACT ANALYSIS**

### **Scenario: Node tạm thời offline 35 phút**

#### **Timeline:**
```
00:00 - Node hoạt động bình thường
30:00 - Node offline (mất điện, lỗi network, etc.)
30:00-37:30 - Gateway vẫn chưa remove (chờ check cycle tiếp theo)
37:30 - Gateway check → elapsed > 30 phút → timeout_cnt++
37:30 - timeout_cnt > 1 → app_remove_mesh_node() → XÓA KHỎI FLASH
35:00 - Node comeback online, cố gắng reconnect
```

#### **Kết quả:**
- ❌ **Node KHÔNG thể tự động rejoin**
- ❌ **Gateway không nhận ra node (không có trong flash)**  
- ❌ **Node phải pairing/onboarding lại từ đầu**
- ❌ **Mất tất cả settings/configurations**
- ❌ **Mất button labels, cronjobs, customizations**

### **Use Cases bị ảnh hưởng:**
1. **Mất điện tạm thời** > 30 phút → Node bị remove
2. **Network issue** > 30 phút → Node bị remove  
3. **Firmware update** lâu > 30 phút → Node bị remove
4. **Maintenance** > 30 phút → Node bị remove
5. **Environmental factors** (nhiệt độ, độ ẩm) → Node bị remove

---

## 🛠️ **SOLUTIONS & RECOMMENDATIONS**

### **Option 1: Persistent Storage (Recommended)**
```c
// Thay vì xóa hoàn toàn, mark as "offline" trong database
typedef struct {
    uint16_t addr;
    uint8_t role;
    bool is_available;           // NEW: false = offline, true = online
    uint32_t last_seen_time;     // NEW: timestamp cuối cùng thấy node
    uint32_t offline_duration;   // NEW: thời gian offline tính cumulative
} node_database_entry_t;
```

### **Option 2: Grace Period Extension**
```c
// Tăng timeout lên 2-4 tiếng cho stable network
#define OXII_GATEWAY_NODE_TIMEOUT_FIXED_HOURS       2           // 2 giờ thay vì 30 phút
#define OXII_GATEWAY_TIMEOUT_COUNT_THRESHOLD        3           // 3 lần timeout thay vì 1
```

### **Option 3: Smart Recovery**
```c
// Thêm mechanism phát hiện node comeback
static void handle_node_rejoin(uint16_t addr) {
    // Check database cho previously known nodes
    // Auto-restore settings nếu node đã từng join
    // Send configuration back to node
}
```

### **Option 4: Backup Configuration**
```c
// Lưu node config separately từ active node list  
typedef struct {
    uint16_t addr;
    uint8_t button_labels[4];
    oxii_cronjob_t cronjobs[MAX_CRONJOBS];
    // ... other persistent settings
} node_backup_config_t;
```

---

## 🎯 **RECOMMENDATION**

### **Immediate Action (High Priority)**
1. **Document behavior** cho users - cảnh báo 30 phút timeout
2. **Implement Option 1**: Persistent storage với offline marking
3. **Add rejoin mechanism** để restore configurations

### **Long-term Solutions (Medium Priority)**  
1. **Extend timeout** to 2-4 hours cho production stability
2. **Implement smart retry** với exponential backoff
3. **Add manual recovery** commands qua MQTT/mobile app

### **User Impact Mitigation (Immediate)**
```c
// Add warning logs
ESP_LOGW(TAG, "⚠️ Node %d sẽ bị remove khỏi mạng sau 30 phút không phản hồi!");
ESP_LOGW(TAG, "⚠️ Node cần reconnect và reconfigure nếu comeback sau khi bị remove!");
```

---

## 📊 **SEVERITY ASSESSMENT**

| Aspect | Impact | Severity |
|--------|--------|----------|
| **Data Loss** | Complete node configuration loss | 🔴 **CRITICAL** |
| **User Experience** | Manual reconfiguration required | 🔴 **CRITICAL** | 
| **Network Stability** | Nodes can't auto-recover | 🟡 **HIGH** |
| **Production Ready** | Not suitable for commercial deployment | 🔴 **CRITICAL** |

---

**🏠 Kết luận**: Hiện tại system **KHÔNG phù hợp cho production** vì node bị xóa vĩnh viễn khỏi flash sau 30 phút offline. Cần implement persistent storage + recovery mechanism để đảm bảo reliability cho smart home system! ⚠️ 