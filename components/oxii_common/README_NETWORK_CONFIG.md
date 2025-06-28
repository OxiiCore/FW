# OXII Network Configuration Guide

## Tổng quan

File `oxii_network_config.h` cung cấp một hệ thống cấu hình mạng linh hoạt cho dự án OXII ESP32 BLE Mesh. Tất cả các thông số timing và network scaling đã được centralize để dễ dàng điều chỉnh.

## Các thông số chính

### 1. Gateway Timeout Configuration

```c
#define OXII_GATEWAY_NODE_TIMEOUT_FIXED_MINUTES     30          // 30 phút cố định
#define OXII_GATEWAY_CHECK_INTERVAL_FACTOR          4           // Kiểm tra mỗi 7.5 phút
#define OXII_GATEWAY_TIMEOUT_COUNT_THRESHOLD        1           // 1 lần timeout = loại node
```

**Kết quả**: Node sẽ bị loại ra khỏi mạng sau 30 phút không phản hồi.

### 2. Node Alive Interval Configuration

```c
#define OXII_NODE_ALIVE_BASE_INTERVAL_MINUTES       5           // 5 phút cơ bản
#define OXII_NODE_ALIVE_MIN_INTERVAL_MINUTES        3           // Tối thiểu 3 phút  
#define OXII_NODE_ALIVE_MAX_INTERVAL_MINUTES        9           // Tối đa 9 phút
```

**Kết quả**: Node gửi alive message từ 3-9 phút tùy thuộc vào kích thước mạng.

### 3. Network Scale Configuration

```c
#define OXII_LARGE_NETWORK_THRESHOLD                10          // 10+ nodes = mạng lớn
#define OXII_VERY_LARGE_NETWORK_THRESHOLD           30          // 30+ nodes = mạng rất lớn
#define OXII_MAX_NETWORK_SIZE                       100         // Hỗ trợ tối đa 100 nodes
```

### 4. Adaptive Scaling

```c
#define OXII_SCALE_NODES_PER_GROUP                  5           // Mỗi 5 nodes
#define OXII_SCALE_INTERVAL_INCREMENT_SECONDS       30          // Tăng 30s mỗi nhóm
```

**Logic**: Mỗi 5 nodes thêm vào mạng, alive interval sẽ tăng thêm 30 giây.

## Cách thay đổi thông số

### Để thay đổi timeout Gateway thành 45 phút:

```c
#define OXII_GATEWAY_NODE_TIMEOUT_FIXED_MINUTES     45          // Thay đổi từ 30 thành 45
```

### Để thay đổi alive interval của Node:

```c
#define OXII_NODE_ALIVE_BASE_INTERVAL_MINUTES       7           // Tăng từ 5 thành 7 phút
#define OXII_NODE_ALIVE_MAX_INTERVAL_MINUTES        15          // Tăng từ 9 thành 15 phút
```

### Để hỗ trợ mạng lớn hơn:

```c
#define OXII_MAX_NETWORK_SIZE                       200         // Tăng từ 100 thành 200 nodes
#define OXII_VERY_LARGE_NETWORK_THRESHOLD           50          // Điều chỉnh threshold
```

## Adaptive Behavior

### Mạng nhỏ (≤ 10 nodes):
- Node alive interval: 5 phút
- Gateway check: 7.5 phút
- Timeout: 30 phút

### Mạng lớn (10-30 nodes):
- Node alive interval: 5-8 phút (tùy size)
- Staggered timing để tránh collision
- Gateway check: 7.5 phút
- Timeout: 30 phút

### Mạng rất lớn (30+ nodes):
- Node alive interval: 8-9 phút
- Reduced frequency cho non-critical nodes
- Advanced staggering
- Gateway check: 7.5 phút
- Timeout: 30 phút

## Network Health Monitoring

### Health Score Thresholds:
```c
#define OXII_NETWORK_HEALTH_POOR_THRESHOLD          60          // < 60% = mạng kém
#define OXII_NETWORK_HEALTH_EXCELLENT_THRESHOLD     90          // > 90% = mạng tốt
```

### Emergency Mode:
```c
#define OXII_EMERGENCY_ALIVE_INTERVAL_MINUTES       1           // 1 phút trong emergency
#define OXII_NODE_CONSECUTIVE_TIMEOUT_THRESHOLD     3           // 3 timeout = emergency
```

## Debug Configuration

```c
#define OXII_NETWORK_TIMING_DEBUG                   1           // Bật debug timing
#define OXII_NETWORK_HEALTH_DEBUG                   1           // Bật debug health
```

Set thành `0` để tắt debug logs trong production.

## Compile-time Validation

File config có built-in validation để đảm bảo:
- Node alive interval < Gateway timeout / 3
- Min interval < Base interval < Max interval
- Các thông số hợp lệ

## Best Practices

1. **Test với mạng nhỏ trước**: Thử nghiệm với 2-3 nodes trước khi deploy mạng lớn.

2. **Monitor health score**: Theo dõi network health để điều chỉnh thông số.

3. **Gradual scaling**: Tăng kích thước mạng từ từ để test stability.

4. **Backup cấu hình**: Lưu lại cấu hình hoạt động tốt để rollback nếu cần.

5. **Emergency planning**: Đảm bảo có kế hoạch xử lý khi network issues xảy ra.

## Troubleshooting

### Node bị loại quá nhanh:
- Tăng `OXII_GATEWAY_NODE_TIMEOUT_FIXED_MINUTES`
- Giảm `OXII_NODE_ALIVE_MAX_INTERVAL_MINUTES`

### Mạng bị quá tải:
- Tăng `OXII_NODE_ALIVE_BASE_INTERVAL_MINUTES`
- Tăng `OXII_SCALE_INTERVAL_INCREMENT_SECONDS`
- Giảm debug logs

### Network không stable với nhiều nodes:
- Tăng `OXII_STAGGER_RANGE_MINUTES`
- Điều chỉnh `OXII_LARGE_NETWORK_THRESHOLD`
- Enable emergency mode với threshold thấp hơn

---

*Cập nhật lần cuối: [Ngày tạo config]* 