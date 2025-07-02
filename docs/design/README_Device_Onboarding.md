# 🔧 Device Onboarding Process - Luồng Thêm Thiết Bị

## 📋 Tổng Quan

Luồng thêm thiết bị (Device Onboarding) trong hệ thống OXII ESP32 BLE Mesh là quá trình cấu hình ban đầu để thiết lập thiết bị mới vào mạng mesh. Quá trình này bao gồm 3 giai đoạn chính:

1. **🔧 Configuration Phase**: Cấu hình cơ bản qua BLE
2. **🤝 Provisioning Phase**: Thiết lập BLE Mesh network
3. **🎉 Operation Phase**: Khởi động với vai trò cụ thể

## 🏗️ Architecture Overview

```
Mobile App
    ↕️
BLE GATT Config Service
    ↕️
ESP32 Device
    ↕️
NVS Database
    ↕️
BLE Mesh Stack
    ↕️
WiFi/MQTT (Gateway only)
```

## 🔄 Onboarding Flow Stages

### **Stage 1: Configuration Phase (OXII_ONBOARD_PROCESS_NONE)**

#### **1.1 BLE Advertising & Discovery**
```c
// ESP32 starts BLE advertising
esp_ble_gap_config_adv_data(&config_adv_data);
esp_ble_gap_start_advertising(&ble_adv_params);

// Device name format: "SMT-{serial}-M2"
// Service UUID: 0xAB12 (OXII Config Service)
```

#### **1.2 Device Information Exchange**
```c
// Mobile App requests device info
// Response format: [buttons][hw_ver][fw_ver][common_ver][model][warranty]
// Example: 72040BEB07E903000000
// - 0x70: Button configuration (111 101)
// - 0x04: Hardware version
// - 0x0BEB: Firmware version
// - 0x07E9: Common version
// - 0x03: Model type
// - 0x000000: Warranty info
```

#### **1.3 WiFi Configuration**
```c
// 1. Mobile App requests WiFi list
esp_wifi_scan_start();  // Scan available networks

// 2. User selects WiFi network
esp_wifi_set_config(WIFI_IF_STA, wifi_config);
esp_wifi_connect();     // Connect to selected network

// 3. Connection status feedback
if (connected) {
    oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_WIFI_OK);
} else {
    oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_WIFI_FALSE);
}
```

#### **1.4 Role Configuration**
```c
// Mobile App sends role configuration
// Format: "role_id,unicast_address"
// Example: "1,1000" (Gateway with unicast 1000)

oxii_mesh_node_prov_t node_prov = {0};
node_prov.role = role_id;  // 1=Gateway, 2=Node
if (role_id != OXII_BLE_MESH_ROLE_GATEWAY) {
    node_prov.g_addr = unicast;  // Gateway address for nodes
}
oxii_database_write_mesh_node_prov(node_prov);
```

#### **1.5 User ID Configuration**
```c
// Mobile App sends user ID
oxii_database_write_user_id(atoi(user_id));
```

#### **1.6 Complete Configuration**
```c
// Mobile App signals configuration complete
oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_PROVISIONING);
esp_restart();  // Restart with provisioning mode
```

### **Stage 2: Provisioning Phase (OXII_ONBOARD_PROCESS_PROVISIONING)**

#### **2.1 BLE Mesh Initialization**
```c
// Create device UUID from MAC address
uint8_t mac[6];
esp_read_mac(mac, ESP_MAC_BT);
memcpy(dev_uuid + 10, mac, 6);  // UUID format: xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx

// Initialize BLE Mesh stack
esp_ble_mesh_init(&provision, &composition);
esp_ble_mesh_register_prov_callback(oxii_ble_mesh_provisioning_cb);
```

#### **2.2 BLE Mesh Provisioning**
```c
// Mobile App acts as Provisioner
// 1. Send Network Key
// 2. Send App Key (PRIMARY)
// 3. Assign Unicast Address

// ESP32 receives provisioning data
case ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT:
    node_prov.addr = param->node_prov_complete.addr;
    node_prov.net_idx = param->node_prov_complete.net_idx;
    memcpy(node_prov.net_key, param->node_prov_complete.net_key, 16);
```

#### **2.3 Key Management & Model Binding**
```c
// Add PRIMARY App Key
esp_ble_mesh_node_add_local_app_key(app_key_primary, net_idx, app_idx);

// Bind models with PRIMARY key
esp_ble_mesh_node_bind_app_key_to_local_model(addr, CID_SMARTHIZ, 
                                             OXII_MESH_MODEL_ID_CLIENT, 
                                             OXII_BLE_MESH_KEY_INDEX_PRIMARY);

// Create SECONDARY Net Key (based on unicast address)
uint8_t net_key_secondary[16];
for (uint8_t i = 0; i < 16; i++) {
    net_key_secondary[i] = ((i % 2) == 0) ? low : high;
}
esp_ble_mesh_node_add_local_net_key(net_key_secondary, 
                                   OXII_BLE_MESH_KEY_INDEX_SECONDARY);

// Add SECONDARY App Key
esp_ble_mesh_node_add_local_app_key(app_key_secondary, 
                                   OXII_BLE_MESH_KEY_INDEX_SECONDARY, 
                                   OXII_BLE_MESH_KEY_INDEX_SECONDARY);

// Bind models with SECONDARY key
esp_ble_mesh_node_bind_app_key_to_local_model(addr, CID_SMARTHIZ, 
                                             OXII_MESH_MODEL_ID_CLIENT, 
                                             OXII_BLE_MESH_KEY_INDEX_SECONDARY);
```

#### **2.4 Save Provisioning Data**
```c
// Save completed provisioning data
oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_CFG_MESH_DONE);
oxii_database_write_mesh_node_prov(node_prov);
esp_restart();  // Restart with mesh ready
```

### **Stage 3: Operation Phase (OXII_ONBOARD_PROCESS_CFG_MESH_DONE)**

#### **3.1 Gateway Mode Setup**
```c
if (node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY) {
    // Enable GATT Proxy for mobile app communication
    esp_ble_mesh_proxy_gatt_enable();
    
    // Start Gateway task
    xTaskCreatePinnedToCore(oxii_app_gateway_task, 
                           "oxii_app_gateway_task", 
                           1024*6, &d_info, 5, NULL, 1);
    
    // Initialize WiFi and MQTT
    oxii_wifi_manager_init();
    oxii_mqtt_manager_init();
    oxii_mqtt_manager_start();
    
    // Publish initial status
    oxii_mqtt_publish_mesh_confirm_provision_state(net_key, app_key, true);
    oxii_mqtt_publish_mesh_confirm_role(net_key, app_key, addr, role);
}
```

#### **3.2 Node Mode Setup**
```c
if (node_prov.role == OXII_BLE_MESH_ROLE_NODE) {
    // Disable GATT Proxy (nodes don't need it)
    esp_ble_mesh_proxy_gatt_disable();
    
    // Start Node task
    xTaskCreatePinnedToCore(oxii_app_node_task, 
                           "oxii_app_node_task", 
                           1024*6, &d_info, 5, NULL, 1);
    
    // Subscribe to mesh groups
    esp_ble_mesh_model_subscribe_group_addr(addr, CID_SMARTHIZ,
                                           OXII_MESH_MODEL_ID_SERVER,
                                           OXII_MESH_GROUP_ADDR_ALL);
}
```

## 📊 Data Structures

### **Device Information**
```c
typedef struct {
    char serial_number[30];
    char password[30];
    uint16_t hw_version;
    uint16_t common_version;
} oxii_device_info_t;
```

### **Mesh Node Provisioning**
```c
typedef struct {
    uint16_t addr;           // Unicast address
    uint16_t net_idx;        // Network index
    uint8_t net_key[16];     // Network key
    uint8_t app_key[16];     // App key
    uint8_t app_idx;         // App key index
    uint8_t role;            // Device role
    uint16_t g_addr;         // Gateway address (for nodes)
} oxii_mesh_node_prov_t;
```

### **Onboarding Process States**
```c
typedef enum {
    OXII_ONBOARD_PROCESS_NONE = 0,           // Chưa onboard
    OXII_ONBOARD_PROCESS_PROVISIONING,       // Đang provisioning
    OXII_ONBOARD_PROCESS_CFG_MESH_DONE,      // Đã hoàn thành
} oxii_onboard_process_t;
```

## 🔑 Security Features

### **Secondary Key Generation**
```c
// Create unique secondary key based on unicast address
void create_secondary_net_key(uint16_t addr, uint8_t *net_key_secondary) {
    uint8_t low = addr & 0x00FF;
    uint8_t high = (addr >> 8) & 0x00FF;
    
    for (uint8_t i = 0; i < 16; i++) {
        net_key_secondary[i] = ((i % 2) == 0) ? low : high;
    }
}
```

### **Device UUID Generation**
```c
// Create unique device UUID from MAC address
void create_device_uuid(uint8_t *dev_uuid) {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_BT);
    
    // Standard UUID format with MAC in last 6 bytes
    memcpy(dev_uuid + 10, mac, 6);
}
```

## ⚠️ Error Handling

### **WiFi Connection Failure**
```c
// Retry mechanism for WiFi connection
if (wifi_connection_failed) {
    oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_WIFI_FALSE);
    // Mobile App shows error and allows retry
}
```

### **Provisioning Failure**
```c
// Handle provisioning timeout or failure
case ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT:
    if (param->node_prov_complete.err_code != 0) {
        ESP_LOGE(TAG, "Provisioning failed: %d", param->node_prov_complete.err_code);
        // Restart provisioning process
    }
```

### **Mesh Initialization Failure**
```c
// Handle mesh stack initialization errors
esp_err_t err = esp_ble_mesh_init(&provision, &composition);
if (err != ESP_OK) {
    ESP_LOGE(TAG, "Mesh init failed: %s", esp_err_to_name(err));
    // Reset to configuration phase
    oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_NONE);
    esp_restart();
}
```

## 📱 Mobile App Integration

### **BLE GATT Commands**
```c
// Command format for BLE GATT communication
typedef enum {
    OXII_GATT_CFG_CMD_EVT_GET_INFO = 0,     // Get device info
    OXII_GATT_CFG_CMD_EVT_GET_WIFI_LIST,    // Get WiFi list
    OXII_GATT_CFG_CMD_EVT_SET_WIFI,         // Set WiFi config
    OXII_GATT_CFG_CMD_EVT_SET_GATEWAY,      // Set device role
    OXII_GATT_CFG_CMD_EVT_SET_USER_ID,      // Set user ID
    OXII_GATT_CFG_CMD_EVT_SET_END,          // Complete config
    OXII_GATT_CFG_CMD_EVT_RESET_DONE,       // Factory reset
} oxii_gatt_cfg_cmd_evt_t;
```

### **Response Codes**
```c
typedef enum {
    OXII_BLE_CMD_RESP_WIFI_OK = 0,          // WiFi connected
    OXII_BLE_CMD_RESP_WIFI_FALSE,           // WiFi failed
    OXII_BLE_CMD_RESP_GATEWAY_OK,           // Role set OK
    OXII_BLE_CMD_RESP_USER_OK,              // User ID set OK
    OXII_BLE_CMD_RESP_RESET_OK,             // Reset OK
} oxii_ble_cmd_resp_t;
```

## 🔄 Restart Sequence

### **Configuration → Provisioning**
```c
// After configuration complete
oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_PROVISIONING);
vTaskDelay(50 / portTICK_PERIOD_MS);
esp_restart();
```

### **Provisioning → Operation**
```c
// After provisioning complete
oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_CFG_MESH_DONE);
oxii_database_write_mesh_node_prov(node_prov);
esp_restart();
```

## 📊 Monitoring & Debugging

### **Log Levels**
```c
// Comprehensive logging for onboarding process
ESP_LOGI(TAG, "Onboarding: Configuration phase started");
ESP_LOGI(TAG, "Onboarding: WiFi configured - SSID: %s", ssid);
ESP_LOGI(TAG, "Onboarding: Role set - Gateway: %d, Addr: %d", role, addr);
ESP_LOGI(TAG, "Onboarding: Provisioning started");
ESP_LOGI(TAG, "Onboarding: Provisioning complete - Addr: %d", addr);
ESP_LOGI(TAG, "Onboarding: Operation phase started - Role: %d", role);
```

### **Status Indicators**
- **LED Patterns**: Visual feedback during onboarding
- **BLE Advertising**: Device discoverability status
- **WiFi Status**: Connection health monitoring
- **Mesh Status**: Network connectivity status

## 🚀 Performance Optimization

### **Memory Management**
- **NVS Storage**: Efficient configuration storage
- **Stack Allocation**: Optimized task stack sizes
- **Queue Management**: Non-blocking message handling

### **Power Optimization**
- **BLE Advertising**: Optimized advertising intervals
- **WiFi Scanning**: Efficient network discovery
- **Sleep Mode**: Power saving during idle periods

## 🔒 Security Considerations

### **Data Protection**
- **NVS Encryption**: Secure storage of sensitive data
- **BLE Pairing**: Secure device pairing
- **Mesh Security**: Network and application key management

### **Access Control**
- **User Authentication**: User ID validation
- **Role-based Access**: Gateway vs Node permissions
- **Network Isolation**: Mesh network security

---

**Files liên quan:**
- `docs/design/08_device_onboarding_sequence.mmd` - Sequence diagram
- `docs/flow/flow_15_device_onboarding_detailed.mmd` - Flowchart
- `docs/flow/flow_11_onboarding_process.mmd` - Overview flowchart
- `components/ble_manager/` - BLE configuration
- `components/ble_mesh_manager/` - BLE Mesh provisioning
- `components/database/` - Configuration storage 