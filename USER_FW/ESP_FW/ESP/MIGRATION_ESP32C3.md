# Migration từ ESP32 sang ESP32-C3 (ESP-IDF 5.2.3)

## Tổng quan
Project đã được migrate từ ESP32 (ESP-IDF 4.1.3) sang ESP32-C3 (ESP-IDF 5.2.3).

## Các thay đổi chính

### 1. CMakeLists.txt
- Cập nhật `cmake_minimum_required` từ 3.5 lên 3.16
- Cải thiện format của `idf_component_register` cho dễ đọc

### 2. sdkconfig
- Thay đổi target từ `esp32` sang `esp32c3`
- Cập nhật toolchain từ `xtensa-esp32-elf-` sang `riscv32-esp-elf-`
- Thêm các config đặc thù cho ESP32-C3

### 3. API Updates
- Cập nhật `esp_event_loop_init` deprecated sang `esp_event_loop_create_default`
- Thêm `esp_netif.h` include
- Cập nhật event handler registration

### 4. Partitions
- Cập nhật comment từ ESP32 sang ESP32-C3

## Cách build

### Yêu cầu
- ESP-IDF 5.2.3 hoặc mới hơn
- Toolchain cho ESP32-C3 (riscv32-esp-elf-)

### Lệnh build
```bash
# Setup ESP-IDF environment
. $IDF_PATH/export.sh

# Clean và set target
idf.py fullclean
idf.py set-target esp32c3

# Build
idf.py build
```

Hoặc sử dụng script:
```bash
./build_esp32c3.bat
```

## Lưu ý quan trọng

### 1. GPIO Mapping
ESP32-C3 có GPIO mapping khác với ESP32. Cần kiểm tra:
- RMT pins
- UART pins  
- GPIO pins cho các chức năng khác

### 2. Memory Layout
- ESP32-C3 có ít RAM hơn ESP32
- Cần kiểm tra memory usage
- Có thể cần optimize code

### 3. BLE Features
- ESP32-C3 hỗ trợ BLE 5.0
- Một số BLE features có thể khác

### 4. WiFi Features
- ESP32-C3 chỉ hỗ trợ WiFi 802.11 b/g/n
- Không hỗ trợ WiFi 802.11 ac như ESP32

## Troubleshooting

### Lỗi thường gặp
1. **Toolchain not found**: Cần cài đặt riscv32-esp-elf toolchain
2. **Memory allocation failed**: Cần optimize memory usage
3. **GPIO conflicts**: Cần kiểm tra GPIO mapping

### Debug
```bash
# Xem chi tiết lỗi build
idf.py build -v

# Monitor serial output
idf.py monitor
```

## Files đã thay đổi
- `CMakeLists.txt`
- `main/CMakeLists.txt` 
- `components/IRremote_lib/CMakeLists.txt`
- `sdkconfig`
- `partitions.csv`
- `main/SW_Interface/WifiRepeater/wifi_repeater.cpp`
- `main/HW_Interface/BLE/BLE_handler.cpp`

## Test
Sau khi build thành công, cần test:
1. WiFi connection
2. BLE functionality  
3. IR remote control
4. UART communication
5. Flash operations
6. OTA updates
