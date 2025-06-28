# ⚠️ CRITICAL: Node bị xóa khỏi flash sau 30 phút timeout

## 🎯 **TRẢ LỜI CÂU HỎI**
**CÓ** - Node BỊ XÓA VĨNH VIỄN khỏi flash khi timeout 30 phút!

## 🔍 **FLOW XÁC NHẬN**

### 1. Timeout Logic
```c
// Check mỗi 7.5 phút trong app_process_timer_check_nodes()
if (elapsed > 30_phút) {
    gateway[i].timeout_cnt++;
    if (timeout_cnt > 1) {  // COUNTER_TO_CHECK_ALIVE = 1
        app_remove_mesh_node(gateway[i].addr);  // 🚨 XÓA!
    }
}
```

### 2. Remove Process
```c
static int8_t app_remove_mesh_node(uint16_t addr) {
    // 1. Remove khỏi memory array
    number_of_node--;
    // 2. 🚨 LƯU VÀO FLASH - XÓA VĨNH VIỄN!
    save_node_list_to_database();
    // 3. Update MQTT
    tid_update_list_node_to_mqtt();
}
```

### 3. Flash Update
```c
void save_node_list_to_database(void) {
    // Copy current array (đã remove node) vào database
    db_list.num_of_node = number_of_node;  // Đã giảm!
    oxii_database_write_mesh_node_list(db_list);  // Ghi đè flash!
}
```

## ⚠️ **VẤN ĐỀ NGHIÊM TRỌNG**

### **Timeline thực tế:**
- **30-37.5 phút**: Node offline → BỊ XÓA khỏi flash
- **Node comeback**: KHÔNG thể auto-rejoin, phải setup lại từ đầu

### **Impact:**
- ❌ **Mất hoàn toàn** node configuration
- ❌ **Mất button labels**, cronjobs, settings
- ❌ **Phải onboarding lại** như node mới
- ❌ **KHÔNG phù hợp production** cho smart home

### **Scenarios bị ảnh hưởng:**
- Mất điện > 30 phút
- Network issue > 30 phút  
- Firmware update > 30 phút
- Maintenance > 30 phút

## 🛠️ **GIẢI PHÁP ĐỀ XUẤT**

### **Option 1: Persistent Offline Storage**
```c
// Mark offline thay vì xóa
typedef struct {
    uint16_t addr;
    bool is_available;     // false = offline, true = online
    uint32_t offline_time; // timestamp offline
} node_entry_t;
```

### **Option 2: Extend Timeout**
```c
#define TIMEOUT_HOURS    2    // 2 giờ thay vì 30 phút
#define RETRY_COUNT      3    // 3 lần thay vì 1 lần
```

### **Option 3: Smart Recovery**
- Detect node rejoin
- Auto-restore previous configurations
- Background sync settings

## 🚨 **SEVERITY: CRITICAL**
System hiện tại **KHÔNG ready cho production** do data loss nghiêm trọng! 