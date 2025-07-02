# 🕐 Luồng Hẹn Giờ Qua Mesh Network

## 📋 Tổng Quan

Hệ thống hẹn giờ (Cronjob) trong OXII ESP32 BLE Mesh hoạt động theo mô hình **distributed scheduling** với **time synchronization** qua mesh network.

## 🏗️ Kiến Trúc Hệ Thống

### **Thành Phần Chính:**
- **Gateway**: Time master với SNTP sync, quản lý cronjob cho toàn mạng
- **Nodes**: Time clients, thực thi cronjob local với time sync từ Gateway
- **Mobile App**: Cấu hình và monitoring cronjob qua MQTT
- **BLE Mesh**: Communication channel cho time sync và cronjob distribution

### **Time Hierarchy:**
```
Internet NTP → Gateway (SNTP) → BLE Mesh → Nodes (RTC)
```

## 🔄 Luồng Hoạt Động Chi Tiết

### **1. Khởi Tạo Hệ Thống Thời Gian**

#### **Gateway Time Setup:**
```c
// Gateway khởi tạo với SNTP
oxii_rtc_time_init(true);
setenv("TZ", "ICT-7", 1);  // Múi giờ Việt Nam
oxii_rtc_time_sntp_init(); // Sync với vn.pool.ntp.org
```

#### **Node Time Setup:**
```c
// Node khởi tạo local RTC
oxii_rtc_time_init(false);
setenv("TZ", "ICT-7", 1);  // Múi giờ Việt Nam
// Time sync sẽ được thực hiện qua mesh
```

### **2. Cấu Hình Cronjob Từ Mobile App**

#### **MQTT Command Format:**
```json
{
  "d": {
    "tid": 90,
    "addr": 1000,
    "cmd": {
      "index": 0,
      "enabled": true,
      "type": "switch",
      "time": "08:30",
      "days": [1,2,3,4,5],
      "action": {
        "switch_id": 1,
        "state": 1
      }
    }
  }
}
```

#### **Mesh Distribution Flow:**
1. **Mobile App** → **MQTT** → **Gateway**
2. **Gateway** → **BLE Mesh** → **Target Node**
3. **Node** → **Database** → **Confirm** → **Gateway** → **Mobile App**

### **3. Time Synchronization**

#### **Node Time Sync Process:**
```c
// Node check time sync status
if (!is_time_synced()) {
    // Request time from Gateway
    oxii_mesh_tid_system_timestamp_get();
    
    // Gateway respond with accurate time
    // Node update local RTC
    oxii_rtc_time_set_timestamp(gateway_timestamp);
}
```

#### **Sync Frequency:**
- **First boot**: Immediate sync request
- **Periodic check**: Every 31 seconds (Node timer)
- **Offline recovery**: Exponential backoff retry

### **4. Cronjob Execution**

#### **Gateway Execution Loop (30s):**
```c
void gateway_cronjob_task() {
    while (1) {
        uint32_t current_time = oxii_rtc_time_get_timestamp();
        oxii_cronjob_check_and_execute(current_time);
        vTaskDelay(pdMS_TO_TICKS(30000));  // 30 seconds
    }
}
```

#### **Node Execution Loop (31s):**
```c
void node_cronjob_task() {
    while (1) {
        // Ensure time sync
        if (!is_time_synced()) {
            request_time_sync();
        }
        
        uint32_t current_time = oxii_rtc_time_get_timestamp();
        oxii_cronjob_check_and_execute(current_time);
        vTaskDelay(pdMS_TO_TICKS(31000));  // 31 seconds
    }
}
```

### **5. Action Execution**

#### **Switch Control Action:**
```c
// Node executes switch action
oxii_button_led_set_switch_state(switch_id, state);

// Sync state to Gateway
oxii_mesh_tid_control_onoff_sync(switch_id, state);

// Gateway publishes to MQTT
oxii_mqtt_publish_mesh_switch_status(addr, state);
```

#### **IR Command Action:**
```c
// Node sends IR signal
oxii_ir_remote_send_command(ir_code, ir_protocol);

// Log execution
ESP_LOGI(TAG, "IR command executed: %d", ir_code);
```

## 📊 Cronjob Data Structure

### **Cronjob Entry:**
```c
typedef struct {
    bool enabled;           // Cronjob có active không
    uint8_t index;          // Index trong list (0-9)
    uint8_t type;           // Action type: switch, ir, custom
    uint8_t hour;           // Giờ thực thi (0-23)
    uint8_t minute;         // Phút thực thi (0-59)
    uint8_t days;           // Bitmap các ngày trong tuần
    uint32_t last_exec;     // Timestamp lần thực thi cuối
    uint8_t action_data[32]; // Action specific data
} oxii_cron_job_t;
```

### **Database Storage:**
- **Gateway**: `OXII_DATABASE_NAME_SPACE_CRONJOB` với 10 slots
- **Node**: Local database với 10 slots riêng biệt
- **Persistence**: NVS storage với automatic backup

## 🔧 TID Commands Cho Cronjob

### **Cronjob Configuration:**
- **TID_SYSTEM_CRONJOB_SET (90)**: Set cronjob configuration
- **TID_SYSTEM_CRONJOB_GET (91)**: Get cronjob status
- **TID_SYSTEM_CRONJOB_STATUS (92)**: Response với cronjob data

### **Time Synchronization:**
- **TID_SYSTEM_TIMESTAMP_GET (93)**: Request current time
- **TID_SYSTEM_TIMESTAMP_SET (94)**: Set timestamp

## ⚠️ Error Handling

### **Time Sync Failures:**
```c
// Exponential backoff retry
static uint32_t sync_retry_delay = 1000;  // Start with 1s
if (sync_failed) {
    sync_retry_delay = MIN(sync_retry_delay * 2, 30000);  // Max 30s
    vTaskDelay(pdMS_TO_TICKS(sync_retry_delay));
}
```

### **Cronjob Execution Failures:**
- **Log error** và continue với cronjob khác
- **Mark as failed** để debugging
- **No blocking** - một cronjob fail không ảnh hưởng cronjob khác

## 📱 Mobile App Integration

### **Cronjob Management:**
- **Create/Edit**: MQTT TID_SETTING command
- **Delete**: Set enabled=false hoặc clear action data
- **Monitor**: MQTT CRONJOB_STATUS request
- **Real-time feedback**: Status updates qua MQTT

### **Status Monitoring:**
```json
{
  "d": {
    "total": 5,
    "active": 3,
    "failed": 1,
    "nodes": [
      {
        "addr": 1000,
        "cronjobs": [
          {
            "index": 0,
            "enabled": true,
            "last_exec": 1640995200,
            "status": "success"
          }
        ]
      }
    ]
  }
}
```

## 🎯 Performance Optimization

### **Timer Optimization:**
- **Gateway**: 30s interval để giảm CPU load
- **Node**: 31s interval để tránh collision với Gateway
- **Time sync**: Chỉ khi cần thiết, không phải mỗi cycle

### **Memory Management:**
- **Static allocation**: Cronjob list pre-allocated
- **Semaphore protection**: Thread-safe access
- **Minimal copying**: Direct pointer operations

### **Network Efficiency:**
- **Batched responses**: Aggregate multiple node responses
- **Selective queries**: Chỉ query khi Mobile App request
- **Cached status**: Gateway cache node status để giảm mesh traffic

## 🔍 Debugging & Monitoring

### **Log Levels:**
```c
ESP_LOGI(TAG, "Cronjob executed: index=%d, action=%d", index, action);
ESP_LOGW(TAG, "Time sync failed, retrying in %d ms", retry_delay);
ESP_LOGE(TAG, "Cronjob execution failed: %s", error_msg);
```

### **Status Indicators:**
- **LED patterns**: Different patterns cho time sync status
- **MQTT status**: Real-time cronjob execution status
- **Mesh health**: Time sync success rate monitoring

## 📈 Scalability Considerations

### **Network Size:**
- **Current limit**: 100 nodes per network
- **Cronjob limit**: 10 cronjobs per device
- **Time sync**: O(1) per node, không phụ thuộc network size

### **Future Enhancements:**
- **Hierarchical time sync**: Sub-gateways cho large networks
- **Dynamic cronjob allocation**: Load balancing across nodes
- **Cloud backup**: Cronjob configuration backup to cloud

---

**Files liên quan:**
- `docs/design/06_cronjob_mesh_sequence.mmd` - Sequence diagram chi tiết
- `docs/flow/flow_13_cronjob_mesh_detailed.mmd` - Flowchart tổng quan
- `components/app_mpack_data/cronjob/` - Cronjob implementation
- `components/rtc_time/` - RTC time management 