# 🗑️ **MESH DATA CLEANUP GUIDE**

## 📋 **Tổng quan**

Để giải quyết vấn đề **SeqAuth** và các lỗi mesh khác, có thể cần xóa TOÀN BỘ thông tin mạng MESH và khởi tạo lại từ đầu.

## 🔍 **So sánh các phương pháp**

### **1. Xóa một phần (cũ)**
```c
oxii_database_erase_mesh_core();  // Chỉ xóa ESP-IDF internal data
```
**❌ Vấn đề:** Chỉ xóa `mesh_core` namespace, còn lại nhiều thông tin mesh khác.

### **2. Xóa toàn bộ (mới)**
```c
oxii_database_erase_all_mesh_data();  // Xóa TẤT CẢ mesh data
```
**✅ Ưu điểm:** Xóa hoàn toàn mọi thông tin mesh.

## 📊 **Chi tiết thông tin được xóa**

### **ESP-IDF Mesh Core Data**
```
Namespace: "mesh_core"
- Network Keys (Primary, Secondary)
- Application Keys (Primary, Secondary) 
- Device Keys
- Replay Protection List (RPL)
- Sequence Numbers
- IV Index
- Friend/Low Power Node states
- Model bindings
- Group subscriptions
```

### **OXII Application Data**
```
Namespace: "DEVICE_GENARAL"
Key: "NODE_PROV" - oxii_mesh_node_prov_t:
- net_idx (Network Index)
- net_key[16] (Network Key)
- app_idx (Application Index) 
- app_key[16] (Application Key)
- addr (Unicast Address)
- g_addr (Gateway Address)
- g_mac[6] (Gateway MAC)
- role (Device Role)
```

### **Onboard và Network Data**
```
Namespace: "ONBOARD"
Key: "MESH_NODE" - oxii_database_node_of_gateway_t:
- num_of_node (Số nodes)
- role[100] (Roles của nodes)
- addr[100] (Addresses của nodes)

Key: "ONBOARD_PROCESS":
- Trạng thái onboarding (NONE/PROVISIONING/CFG_MESH_DONE)

Key: "MESH_ROLE":
- Vai trò mesh của device
```

## 🛠️ **Cách sử dụng**

### **Trong Hard Reset**
```c
// main/app_main.c
if (hard_rst == OXII_HARD_RST_ACTIVE) {
    ESP_LOGW(TAG, "🔥 Hard reset detected!");
    
    // Xóa TOÀN BỘ mesh data thay vì chỉ xóa mesh_core
    oxii_database_erase_all_mesh_data();
    
    esp_restart();
}
```

### **Trong BLE Manager Reset**
```c
// components/ble_manager/oxii_ble_manager.c
case OXII_GATT_CFG_CMD_EVT_SET_FACTORY_RST:
    ESP_LOGW(TAG, "📱 Factory reset command received");
    
    // Xóa toàn bộ mesh data
    oxii_database_erase_all_mesh_data();
    
    oxii_gatt_config_cmd_response(OXII_BLE_CMD_RESP_FACTORY_RST_OK);
    vTaskDelay(50 / portTICK_PERIOD_MS);
    esp_restart();
    break;
```

### **Khi gặp SeqAuth Error**
```c
// components/ble_mesh_manager/oxii_ble_mesh_manager.c
static void handle_seqauth_critical_error(void)
{
    static uint8_t seqauth_error_count = 0;
    seqauth_error_count++;
    
    if (seqauth_error_count >= 5) {
        ESP_LOGW(TAG, "🚨 Critical SeqAuth errors detected, full mesh reset!");
        
        // Xóa toàn bộ mesh data để giải quyết vấn đề
        oxii_database_erase_all_mesh_data();
        
        vTaskDelay(100 / portTICK_PERIOD_MS);
        esp_restart();
    }
}
```

### **Trước khi Re-provisioning**
```c
// components/ble_mesh_manager/oxii_ble_mesh_manager.c  
void oxii_ble_mesh_init(char *device_name, oxii_onboard_process_t ob_process)
{
    // Nếu bắt đầu quá trình onboard mới
    if (ob_process == OXII_ONBOARD_PROCESS_PROVISIONING) {
        
        // Backup role và gateway address trước khi xóa
        oxii_ble_mesh_role_t saved_role = oxii_database_read_mesh_node_prov().role;
        uint16_t saved_g_addr = oxii_database_read_mesh_node_prov().g_addr;
        
        // Xóa TOÀN BỘ mesh data cũ
        oxii_database_erase_all_mesh_data();
        
        // Restore role và gateway address 
        oxii_mesh_node_prov_t node_prov = {0};
        node_prov.role = saved_role;
        node_prov.g_addr = saved_g_addr;
        oxii_database_write_mesh_node_prov(node_prov);
        
        ESP_LOGW(TAG, "🗑️ Đã xóa TOÀN BỘ mesh data cũ!");
    }
    // ... rest of init
}
```

## 🔧 **Troubleshooting SeqAuth với Full Reset**

Khi gặp lỗi SeqAuth, thay vì chỉ reset một phần:

```c
// TRƯỚC (không hiệu quả):
bt_mesh_rpl_reset_single(1, true);
oxii_database_erase_mesh_core();

// SAU (hiệu quả):
oxii_database_erase_all_mesh_data();
esp_restart();  // Khởi động lại hoàn toàn
```

## ⚠️ **Lưu ý quan trọng**

1. **Backup Role:** Luôn backup `role` và `g_addr` trước khi xóa
2. **Restart Required:** Sau khi xóa mesh data, bắt buộc phải `esp_restart()`
3. **Re-onboarding:** Device sẽ cần onboard lại từ đầu
4. **Network Impact:** Tất cả connections với network cũ sẽ bị mất

## 🎯 **Kết quả mong đợi**

Sau khi sử dụng `oxii_database_erase_all_mesh_data()`:

✅ SeqAuth errors sẽ biến mất  
✅ Mesh network state được reset hoàn toàn  
✅ Device sẵn sàng cho provisioning mới  
✅ Không còn conflicts với old keys/addresses  
✅ Clean start cho toàn bộ mesh stack 