# 📊 OXII ESP32 BLE Mesh Touch Voice - System Flowcharts

Tập hợp các sơ đồ luồng hoạt động chi tiết của firmware OXII ESP32.

## 📋 Danh sách sơ đồ

### 🌟 [Sơ đồ Tổng Quan](flow_01_system_overview.mmd)
Khởi động hệ thống, onboarding và phân chia vai trò Gateway/Node

### 📶 [WiFi Manager](flow_02_wifi_manager.mmd)  
Quản lý kết nối WiFi, scan mạng và xử lý sự kiện

### 📡 [MQTT Manager](flow_03_mqtt_manager.mmd)
Kết nối AWS IoT, publish/subscribe và SSL certificate

### 🎤 [Voice Control](flow_04_voice_control.mmd)
Điều khiển giọng nói tiếng Việt qua UART

### 🎮 [Button/LED Control](flow_05_button_led_control.mmd)
Xử lý nút bấm, LED indicator và Hard Reset

### 🏠 [Gateway Operation](flow_06_gateway_operation.mmd)
Hoạt động Gateway: quản lý Node, MQTT, Cronjob

### 📡 [Node Operation](flow_07_node_operation.mmd)
Hoạt động Node: đồng bộ với Gateway, Cronjob local

### 🌐 [BLE Mesh Manager](flow_08_ble_mesh_manager.mmd)
Provisioning, cấu hình Mesh và truyền tin

### 💾 [Database Management](flow_09_database_management.mmd)
NVS storage: Device info, Mesh config, Cronjob

### 📡 [IR Remote Control](flow_10_ir_remote_control.mmd)
Điều khiển hồng ngoại cho TV, điều hòa, quạt

### 🔧 [Onboarding Process](flow_11_onboarding_process.mmd)
Quy trình cấu hình thiết bị lần đầu qua Mobile App

### ⏰ [Time & Cronjob System](flow_12_time_cronjob_system.mmd)
Đồng bộ thời gian và hệ thống lập lịch tự động

---

## 🚀 Cách sử dụng

### 📋 Xem sơ đồ:
1. **GitHub**: Mở file `.mmd` trực tiếp trên GitHub (auto-render)
2. **VS Code**: Cài extension "Mermaid Preview" 
3. **Online**: Copy nội dung vào [Mermaid Live Editor](https://mermaid.live/)

### 📊 Xuất hình ảnh:
```bash
# Cài đặt Mermaid CLI
npm install -g @mermaid-js/mermaid-cli

# Xuất PNG
mmdc -i flow_01_system_overview.mmd -o flow_01.png

# Xuất SVG
mmdc -i flow_01_system_overview.mmd -o flow_01.svg

# Xuất PDF
mmdc -i flow_01_system_overview.mmd -o flow_01.pdf
```

### 🔧 Chỉnh sửa:
- File `.mmd` chứa code Mermaid thuần túy
- Có thể edit trực tiếp và preview ngay
- Syntax highlighting tốt hơn so với Markdown

---

## 📈 Thống kê hệ thống

| Component | Files | Functions | Features |
|-----------|-------|-----------|----------|
| **System** | 12 flows | 100+ functions | Complete ecosystem |
| **Voice** | Vietnamese | 8+ commands | Real-time processing |
| **Mesh** | BLE 1.0.1 | Gateway/Node | Auto-discovery |
| **Database** | NVS Flash | 4 namespaces | Persistent storage |
| **Protocol** | MQTT 3.1.1 | AWS IoT Core | SSL/TLS security |

---

*Tài liệu được tạo tự động từ source code OXII ESP32 firmware* 