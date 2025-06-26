# Sequence Diagrams - Luồng Bản Tin ESP32 BLE Mesh

Tài liệu này mô tả các luồng bản tin chính trong hệ thống ESP32 BLE Mesh touch voice với IDF 5.4.

## 📁 Danh Sách Files

### 1. `01_mobile_to_node_control.mmd`
**Luồng Điều Khiển Chính từ Mobile App đến Node**
- Mô tả quy trình từ khi mobile app gửi lệnh cho đến khi node thực hiện và phản hồi
- Bao gồm:
  - MQTT message processing
  - TID command creation
  - BLE Mesh transmission
  - Node execution và response
  - Status feedback qua cả MQTT và BLE Proxy

### 2. `02_node_health_monitoring.mmd`
**Hệ Thống Health Monitoring và Check Alive**
- Mô tả cơ chế theo dõi sức khỏe network và các nodes
- Bao gồm:
  - Adaptive alive reporting (45s-120s)
  - Timestamp synchronization
  - Timeout detection và node removal
  - Network health score calculation
  - Adaptive timeout adjustment theo network size

### 3. `03_mesh_command_advanced.mmd`
**Các Lệnh Mesh Nâng Cao**
- Mô tả các loại TID commands phức tạp
- Bao gồm:
  - `TID_CTRL_ONOFF_SET`: Điều khiển specific nodes
  - `TID_CTRL_ONOFF_ON_ALL/OFF_ALL`: Broadcast commands
  - `TID_CTRL_ONOFF_LABEL_SYNC`: Group/Label-based control
  - `TID_SYSTEM_CRONJOB_SET`: Scheduled task management
  - JSON parsing và command routing

### 4. `04_network_management.mmd`
**Quản Lý Mạng BLE Mesh**
- Mô tả quy trình quản lý nodes trong mạng
- Bao gồm:
  - Node discovery và auto-addition
  - Network topology management
  - Node list publishing
  - Remove nodes (timeout/hard reset)
  - Database persistence
  - Adaptive network optimization

### 5. `05_dual_communication_paths.mmd`
**Dual Communication Paths: MQTT + BLE Proxy**
- Mô tả hệ thống kết nối kép cho redundancy
- Bao gồm:
  - MQTT path (cloud-based)
  - BLE GATT Proxy path (local)
  - Connection failure handling
  - Smart routing và load balancing
  - Performance optimization

## 🎯 Các TID Commands Chính

| TID | Tên | Mô Tả | File Liên Quan |
|-----|-----|-------|----------------|
| `0` | `TID_CTRL_ONOFF_SET` | Điều khiển on/off | 01, 03 |
| `1` | `TID_CTRL_ONOFF_SYNC` | Đồng bộ trạng thái | 01, 02 |
| `2` | `TID_CTRL_ONOFF_ON_ALL` | Bật tất cả | 03 |
| `3` | `TID_CTRL_ONOFF_OFF_ALL` | Tắt tất cả | 03 |
| `8` | `TID_CTRL_ONOFF_LABEL_SET` | Cài đặt label | 04 |
| `9` | `TID_CTRL_ONOFF_LABEL_SYNC` | Điều khiển theo label | 03 |
| `0x80` | `TID_SYSTEM_ALIVE` | Check alive | 02 |
| `0x81` | `TID_SYSTEM_TIMESTAMP_GET` | Lấy timestamp | 02 |
| `0x82` | `TID_SYSTEM_TIMESTAMP_SET` | Đặt timestamp | 02 |
| `0x85` | `TID_SYSTEM_CRONJOB_SET` | Cài đặt lịch trình | 03 |

## 🔧 Adaptive Systems

### 1. **Adaptive Timeout System**
- **Small Network** (< 15 nodes): 45s timeout
- **Large Network** (≥ 15 nodes): 60s-180s timeout
- Auto-adjustment theo network health score
- Scale factor: +30s cho mỗi 5 nodes thêm

### 2. **Dual Communication Redundancy**
- **MQTT Path**: Reliability, remote access, logging
- **BLE Proxy Path**: Speed, local control, immediate feedback
- Automatic failover khi một path bị lỗi

### 3. **Network Health Monitoring**
- Real-time health score (0-100%)
- Automatic node discovery/removal
- Connection quality tracking
- Performance optimization

## 🚀 Performance Features

- **Smart Queue Management**: Priority cho mobile messages
- **Retry Logic**: Intelligent retry với stop conditions
- **Connection Caching**: Giảm lookup time
- **Jitter**: Prevent collision trong large networks
- **Parallel Processing**: Simultaneous execution

## 📊 Network Topology

```
Mobile App ←→ Cloud Server ←→ MQTT Broker ←→ ESP32 Gateway
                                                   ↓
                                              BLE Mesh Network
                                                   ↓
                                         [Node A] [Node B] [Node C] ...
```

## 🔗 Quan Hệ Giữa Các Files

1. **01** → **03**: Control commands → Advanced commands
2. **02** → **04**: Health monitoring → Network management  
3. **01** → **05**: Basic control → Dual path optimization
4. **02** → **05**: Health monitoring → Connection reliability
5. **04** → **05**: Network management → Communication paths

Mỗi file .mmd có thể được sử dụng độc lập để hiểu một khía cạnh cụ thể của hệ thống, hoặc kết hợp để có cái nhìn toàn diện về architecture. 