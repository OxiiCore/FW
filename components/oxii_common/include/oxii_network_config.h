#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* ============== CẤU HÌNH NETWORK TIMING (CÓ THỂ THAY ĐỔI DỄ DÀNG) ============== */

// ====== GATEWAY TIMEOUT CONFIGURATION ======
#define OXII_GATEWAY_NODE_TIMEOUT_FIXED_MINUTES     30          // 30 phút cố định để loại node ra khỏi mạng
#define OXII_GATEWAY_NODE_TIMEOUT_FIXED_MS          (OXII_GATEWAY_NODE_TIMEOUT_FIXED_MINUTES * 60 * 1000)  // 1,800,000ms = 30 phút

// Gateway sẽ kiểm tra node health với interval này
#define OXII_GATEWAY_CHECK_INTERVAL_FACTOR          4           // Kiểm tra mỗi timeout/4 = 7.5 phút 1 lần
#define OXII_GATEWAY_CHECK_INTERVAL_MS              (OXII_GATEWAY_NODE_TIMEOUT_FIXED_MS / OXII_GATEWAY_CHECK_INTERVAL_FACTOR)

// Số lần timeout liên tiếp trước khi loại node (1 lần timeout = 30 phút)
#define OXII_GATEWAY_TIMEOUT_COUNT_THRESHOLD        1           // 1 lần timeout = loại ngay (30 phút)

// ====== NODE ALIVE INTERVAL CONFIGURATION ======
// Node gửi alive message với interval thích ứng
#define OXII_NODE_ALIVE_BASE_INTERVAL_MINUTES       5           // 5 phút base interval 
#define OXII_NODE_ALIVE_BASE_INTERVAL_MS            (OXII_NODE_ALIVE_BASE_INTERVAL_MINUTES * 60 * 1000)

#define OXII_NODE_ALIVE_MIN_INTERVAL_MINUTES        3           // Tối thiểu 3 phút
#define OXII_NODE_ALIVE_MIN_INTERVAL_MS             (OXII_NODE_ALIVE_MIN_INTERVAL_MINUTES * 60 * 1000)

#define OXII_NODE_ALIVE_MAX_INTERVAL_MINUTES        9           // Tối đa 9 phút (an toàn với 30 phút timeout)
#define OXII_NODE_ALIVE_MAX_INTERVAL_MS             (OXII_NODE_ALIVE_MAX_INTERVAL_MINUTES * 60 * 1000)

// ====== NETWORK SCALE CONFIGURATION ======
// Ngưỡng để coi là mạng lớn (số node)
#define OXII_LARGE_NETWORK_THRESHOLD                10          // 10+ nodes = mạng lớn
#define OXII_VERY_LARGE_NETWORK_THRESHOLD           30          // 30+ nodes = mạng rất lớn

// Số node tối đa hỗ trợ (không giới hạn, chỉ để cấp phát memory)
#define OXII_MAX_NETWORK_SIZE                       100         // Hỗ trợ tối đa 100 nodes

// Stagger range để spread load trong mạng lớn
#define OXII_STAGGER_RANGE_MINUTES                  2           // 2 phút stagger range
#define OXII_STAGGER_RANGE_MS                       (OXII_STAGGER_RANGE_MINUTES * 60 * 1000)

// ====== ADAPTIVE SCALING FACTORS ======
// Mỗi X nodes sẽ tăng interval lên Y giây
#define OXII_SCALE_NODES_PER_GROUP                  5           // Mỗi 5 nodes
#define OXII_SCALE_INTERVAL_INCREMENT_SECONDS       30          // Tăng 30s
#define OXII_SCALE_INTERVAL_INCREMENT_MS            (OXII_SCALE_INTERVAL_INCREMENT_SECONDS * 1000)

// ====== NODE TIMER CONFIGURATION ======
// Node timer callback frequency (để check alive counter)
#define OXII_NODE_TIMER_CHECK_ALIVE_CYCLES          3           // Node gửi alive sau 3 timer cycles
#define OXII_NODE_TIMER_INTERVAL_FACTOR             (OXII_NODE_TIMER_CHECK_ALIVE_CYCLES)
#define OXII_NODE_TIMER_BASE_INTERVAL_MS            (OXII_NODE_ALIVE_BASE_INTERVAL_MS / OXII_NODE_TIMER_INTERVAL_FACTOR)

// Jitter percentage để tránh collision
#define OXII_NODE_TIMER_JITTER_PERCENT              15          // ±15%

// ====== NETWORK HEALTH MONITORING ======
// Health score thresholds
#define OXII_NETWORK_HEALTH_POOR_THRESHOLD          60          // < 60% = mạng kém
#define OXII_NETWORK_HEALTH_EXCELLENT_THRESHOLD     90          // > 90% = mạng tốt

// Penalty/bonus cho network health (seconds)
#define OXII_NETWORK_HEALTH_POOR_PENALTY_SECONDS    60          // +1 phút cho mạng kém
#define OXII_NETWORK_HEALTH_EXCELLENT_BONUS_SECONDS 30          // -30s cho mạng tốt

// ====== NODE PRIORITY CONFIGURATION ======
// Các loại node có priority khác nhau
typedef enum {
    OXII_NODE_PRIORITY_NORMAL = 0,      // Node thường
    OXII_NODE_PRIORITY_HIGH = 1,        // Node quan trọng (switch, sensor)
    OXII_NODE_PRIORITY_CRITICAL = 2,    // Node cực quan trọng (gateway backup)
} oxii_node_priority_t;

// Priority multipliers cho alive interval
#define OXII_PRIORITY_HIGH_FACTOR                   0.7         // High priority gửi nhanh hơn 30%
#define OXII_PRIORITY_CRITICAL_FACTOR               0.5         // Critical priority gửi nhanh hơn 50%

// ====== NETWORK CONGESTION DETECTION ======
// Thresholds để detect network congestion
#define OXII_NODE_CONSECUTIVE_TIMEOUT_THRESHOLD     3           // 3 timeout liên tiếp = network issues
#define OXII_NODE_NETWORK_ISSUE_DETECTION_INTERVAL_MS  (2 * 60 * 1000)  // 2 phút timeout detection

// Emergency mode khi có network issues
#define OXII_EMERGENCY_ALIVE_INTERVAL_MINUTES       1           // 1 phút trong emergency mode
#define OXII_EMERGENCY_ALIVE_INTERVAL_MS            (OXII_EMERGENCY_ALIVE_INTERVAL_MINUTES * 60 * 1000)

// ====== CALCULATED VALUES (DO NOT MODIFY) ======
// These are automatically calculated from above parameters

// Gateway effective timeout (considering checking frequency)
#define OXII_GATEWAY_EFFECTIVE_TIMEOUT_MS           (OXII_GATEWAY_NODE_TIMEOUT_FIXED_MS * OXII_GATEWAY_TIMEOUT_COUNT_THRESHOLD)

// Node alive safety margin (node interval should be < gateway timeout / 3)
#define OXII_NODE_ALIVE_SAFETY_MARGIN_MS            (OXII_GATEWAY_NODE_TIMEOUT_FIXED_MS / 3)  // 10 phút margin

// Validate configuration at compile time
#if OXII_NODE_ALIVE_MAX_INTERVAL_MS > OXII_NODE_ALIVE_SAFETY_MARGIN_MS
#error "Node alive max interval too large! Must be less than gateway timeout / 3"
#endif

#if OXII_NODE_ALIVE_MIN_INTERVAL_MS >= OXII_NODE_ALIVE_BASE_INTERVAL_MS
#error "Node alive min interval must be less than base interval"
#endif

#if OXII_NODE_ALIVE_BASE_INTERVAL_MS >= OXII_NODE_ALIVE_MAX_INTERVAL_MS
#error "Node alive base interval must be less than max interval"
#endif

// ====== DEBUG/LOGGING CONFIGURATION ======
#define OXII_NETWORK_TIMING_DEBUG                   1           // Enable debug logs for timing
#define OXII_NETWORK_HEALTH_DEBUG                   1           // Enable debug logs for health monitoring

// ====== UTILITY MACROS ======
#define OXII_MS_TO_MINUTES(ms)                      ((ms) / (60 * 1000))
#define OXII_MINUTES_TO_MS(min)                     ((min) * 60 * 1000)
#define OXII_SECONDS_TO_MS(sec)                     ((sec) * 1000)

#ifdef __cplusplus
}
#endif 