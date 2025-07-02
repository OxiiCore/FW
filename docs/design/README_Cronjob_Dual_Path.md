# 🕐 Cronjob System - Dual Communication Paths (MQTT + GATT Proxy)

## 📋 Tổng Quan

Hệ thống hẹn giờ (Cronjob) trong OXII ESP32 BLE Mesh hỗ trợ **2 kênh communication** chính:

1. **📡 MQTT Path**: Remote control qua internet
2. **🔗 GATT Proxy Path**: Local control qua BLE trực tiếp

## 🏗️ Architecture Overview

```
Mobile App
    ↕️
┌─────────────────┬─────────────────┐
│   MQTT Path     │  GATT Proxy     │
│   (Internet)    │   (Local BLE)   │
└─────────────────┴─────────────────┘
    ↕️                    ↕️
MQTT Broker         BLE GATT Proxy
    ↕️                    ↕️
ESP32 Gateway ←─────────────┘
    ↕️
BLE Mesh Network
    ↕️
ESP32 Nodes
```

## 🔄 Communication Paths

### **1. MQTT Path (Remote Control)**

#### **Configuration Flow:**
```
Mobile App → MQTT Broker → Gateway → BLE Mesh → Node
```

#### **Key Features:**
- **Remote Access**: Control từ bất kỳ đâu có internet
- **Persistent**: Commands được lưu trong MQTT broker
- **Scalable**: Support nhiều devices cùng lúc
- **Reliable**: Automatic retry và acknowledgment

#### **Message Format:**
```json
// MQTT Topic: d/{serial}/s/smarthiz/CP/1/tid_setting
{
  "d": {
    "tid": 90,
    "addr": 1000,
    "cmd": {
      "index": 0,
      "enabled": true,
      "schedule": "0 8 * * 1-5",
      "action": "switch_on"
    }
  }
}
```

### **2. GATT Proxy Path (Local Control)**

#### **Configuration Flow:**
```
Mobile App → BLE GATT Proxy → Gateway → BLE Mesh → Node
```

#### **Key Features:**
- **Local Control**: Không cần internet
- **Real-time**: Immediate response
- **Low Latency**: Direct BLE communication
- **Offline Capable**: Hoạt động khi không có WiFi

#### **Message Format:**
```c
// BLE Characteristic: Data In (0x2ADB)
[TID_SYSTEM_CRONJOB_SET, FLAG, JSON_PAYLOAD]
```

## 📊 Comparison Table

| Feature | MQTT Path | GATT Proxy Path |
|---------|-----------|-----------------|
| **Range** | Global (Internet) | Local (BLE ~100m) |
| **Latency** | 100-500ms | 10-50ms |
| **Reliability** | High (with retry) | Medium (connection dependent) |
| **Power Usage** | High (WiFi) | Low (BLE) |
| **Setup Complexity** | Medium (MQTT config) | Low (BLE scan) |
| **Offline Support** | ❌ | ✅ |
| **Multi-device** | ✅ | ❌ (one-to-one) |
| **Real-time Updates** | Medium | High |

## 🔧 Technical Implementation

### **Gateway Dual Path Handler**

```c
// Gateway handles both MQTT and GATT paths
void oxii_mqtt_event_handler(oxii_mqtt_event_t event) {
    switch (event) {
        case OXII_MQTT_EVT_TID_SETTING:
            // Handle MQTT cronjob configuration
            handle_mesh_set_cronjob(event.data, event.length);
            break;
    }
}

void oxii_ble_mesh_callback(esp_ble_mesh_model_cb_event_t event, 
                           esp_ble_mesh_model_cb_param_t *param) {
    if (param->model_operation.opcode == OXII_MESH_MODEL_OP_DATA_RAW) {
        // Handle GATT proxy cronjob configuration
        if (param->model_operation.msg[0] == TID_SYSTEM_CRONJOB_SET) {
            handle_mesh_set_cronjob(param->model_operation.msg + 2, 
                                   param->model_operation.length - 2);
        }
    }
}
```

### **Response Path Selection**

```c
// Gateway automatically selects response path
void send_cronjob_confirmation(uint16_t addr, uint8_t tid, uint8_t status) {
    // Check if Mobile App connected via GATT
    if (is_send_to_mobile) {
        // Send via GATT Proxy (real-time)
        oxii_ble_mesh_send_data_to_mobile(confirmation_data, length);
    }
    
    // Always send via MQTT (persistent)
    oxii_mqtt_publish_mesh_confirm_tid(addr, tid, status);
}
```

## 🕐 Time Synchronization

### **Gateway Time Sync**
```c
// Gateway: SNTP sync with Vietnamese timezone
void oxii_rtc_time_init(bool enable_sntp) {
    setenv("TZ", "ICT-7", 1);  // Vietnam timezone
    if (enable_sntp) {
        esp_sntp_config_t config = {
            .sntp_server_name = "vn.pool.ntp.org",
            .sync_interval = 3600000,  // 1 hour
        };
        esp_sntp_init(&config);
    }
}
```

### **Node Time Sync**
```c
// Node: Sync time from Gateway via mesh
void node_time_sync_request() {
    if (!is_time_synced()) {
        // Request timestamp from Gateway
        oxii_mesh_tid_system_timestamp_get();
    }
}
```

## 🎮 Cronjob Execution

### **Execution Loop**
```c
// Both Gateway and Node run execution loops
void cronjob_execution_task(void *arg) {
    while (1) {
        // Get current time
        uint32_t current_time = oxii_rtc_time_get_timestamp();
        
        // Check all cronjobs
        for (int i = 0; i < OXII_CRONJOB_MAX_LENGTH; i++) {
            if (cronjob_list[i].enabled && 
                oxii_cronjob_is_time_match(&cronjob_list[i], current_time)) {
                
                // Execute cronjob action
                execute_cronjob_action(&cronjob_list[i]);
            }
        }
        
        // Wait for next check (30s Gateway, 31s Node)
        vTaskDelay(pdMS_TO_TICKS(30000));
    }
}
```

### **Action Types**
1. **Switch Control**: Turn on/off switches
2. **IR Command**: Send IR signals to devices
3. **Custom Action**: Execute custom commands

## 📱 Mobile App Integration

### **Dual Path Detection**
```javascript
// Mobile App automatically detects available paths
class CronjobManager {
    async configureCronjob(cronjobData) {
        if (this.isGattConnected) {
            // Use GATT Proxy for immediate response
            return await this.sendViaGatt(cronjobData);
        } else if (this.isMqttConnected) {
            // Use MQTT for remote control
            return await this.sendViaMqtt(cronjobData);
        } else {
            throw new Error("No communication path available");
        }
    }
}
```

### **Real-time Monitoring**
```javascript
// Mobile App receives updates via both paths
class StatusMonitor {
    onGattUpdate(data) {
        // Real-time updates via GATT
        this.updateUI(data);
    }
    
    onMqttUpdate(data) {
        // Persistent updates via MQTT
        this.updateUI(data);
    }
}
```

## ⚠️ Error Handling

### **Path Failover**
```c
// Automatic failover between paths
void handle_communication_failure(communication_path_t path) {
    switch (path) {
        case MQTT_PATH:
            // Fallback to GATT if available
            if (is_send_to_mobile) {
                send_via_gatt_proxy();
            }
            break;
            
        case GATT_PATH:
            // Fallback to MQTT if available
            if (mqtt_connected) {
                send_via_mqtt();
            }
            break;
    }
}
```

### **Connection Recovery**
```c
// Automatic connection recovery
void gatt_connection_handler(esp_gap_ble_cb_event_t event) {
    switch (event) {
        case ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT:
            if (connection_lost) {
                // Attempt reconnection
                esp_ble_gap_start_scanning();
            }
            break;
    }
}
```

## 📈 Performance Optimization

### **Timer Intervals**
- **Gateway**: 30 seconds (optimized for SNTP sync)
- **Node**: 31 seconds (avoid collision with Gateway)

### **Memory Management**
- **Cronjob Storage**: NVS flash storage
- **Semaphore Protection**: Thread-safe operations
- **Queue Management**: Non-blocking message handling

### **Power Optimization**
- **GATT Proxy**: Low power BLE communication
- **MQTT**: Efficient message batching
- **Sleep Mode**: Nodes can sleep between checks

## 🔒 Security Considerations

### **Authentication**
- **MQTT**: AWS IoT certificate-based authentication
- **GATT**: BLE pairing and encryption

### **Data Integrity**
- **Message Validation**: CRC checks and format validation
- **Time Validation**: Timestamp verification
- **Access Control**: Role-based permissions

## 📊 Monitoring & Debugging

### **Log Levels**
```c
// Comprehensive logging for both paths
ESP_LOGI(TAG, "MQTT: Cronjob configured - Index: %d, Schedule: %s", index, schedule);
ESP_LOGI(TAG, "GATT: Cronjob configured - Index: %d, Schedule: %s", index, schedule);
ESP_LOGI(TAG, "EXEC: Cronjob executed - Index: %d, Action: %s", index, action);
```

### **Status Indicators**
- **LED Patterns**: Visual feedback for connection status
- **MQTT Status**: Connection health monitoring
- **GATT Status**: BLE connection monitoring

## 🚀 Future Enhancements

### **Planned Features**
1. **Cloud Backup**: Cronjob configuration backup
2. **Advanced Scheduling**: Complex cron expressions
3. **Conditional Actions**: Weather-based triggers
4. **Multi-zone Support**: Timezone-aware scheduling

### **Scalability Improvements**
1. **Hierarchical Time Sync**: Sub-gateway support
2. **Load Balancing**: Distributed cronjob execution
3. **Edge Computing**: Local decision making

---

**Files liên quan:**
- `docs/design/06_cronjob_mesh_sequence.mmd` - MQTT path sequence
- `docs/design/07_cronjob_gatt_proxy_sequence.mmd` - GATT proxy path sequence
- `docs/flow/flow_13_cronjob_mesh_detailed.mmd` - MQTT flowchart
- `docs/flow/flow_14_cronjob_dual_path.mmd` - Dual path flowchart
- `components/app_mpack_data/cronjob/` - Cronjob implementation
- `components/rtc_time/` - Time management 