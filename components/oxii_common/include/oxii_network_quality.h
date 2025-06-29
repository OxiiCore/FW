#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// ============== NETWORK QUALITY METRICS ==============

typedef enum {
    NETWORK_QUALITY_EXCELLENT = 4,  // 90-100%
    NETWORK_QUALITY_GOOD = 3,       // 70-89%
    NETWORK_QUALITY_FAIR = 2,       // 50-69%
    NETWORK_QUALITY_POOR = 1,       // 20-49%
    NETWORK_QUALITY_CRITICAL = 0    // 0-19%
} network_quality_level_t;

// WiFi Quality Metrics
typedef struct {
    int8_t rssi;                    // Current RSSI (-30 to -100 dBm)
    int8_t rssi_avg;                // 5-minute average RSSI
    int8_t rssi_min;                // Minimum RSSI in last hour
    uint8_t connection_stability;   // 0-100% (based on disconnection events)
    uint16_t disconnection_count;   // Number of disconnections in 24h
    uint32_t uptime_ms;            // WiFi connection uptime
    uint8_t quality_score;         // Overall WiFi quality (0-100)
} wifi_quality_metrics_t;

// BLE Mesh Quality Metrics
typedef struct {
    uint8_t nodes_online;          // Number of online nodes
    uint8_t nodes_total;           // Total number of nodes
    uint8_t responsiveness_score;  // 0-100% (based on response time)
    uint16_t avg_response_time_ms; // Average mesh command response time
    uint8_t message_success_rate;  // 0-100% (successful vs failed messages)
    uint16_t retry_rate;           // Retries per 100 messages
    int8_t avg_mesh_rssi;          // Average RSSI from mesh nodes
    uint8_t network_congestion;    // 0-100% (based on queue depth)
    uint8_t quality_score;         // Overall mesh quality (0-100)
} mesh_quality_metrics_t;

// System Quality Metrics
typedef struct {
    uint32_t free_heap_kb;         // Free heap in KB
    uint32_t min_free_heap_kb;     // Minimum free heap ever
    uint8_t heap_fragmentation;    // 0-100% fragmentation level
    uint8_t cpu_usage;             // 0-100% CPU usage
    uint32_t uptime_hours;         // System uptime in hours
    uint16_t restart_count;        // Number of restarts in 30 days
    uint8_t quality_score;         // Overall system quality (0-100)
} system_quality_metrics_t;

// Combined Network Quality Assessment
typedef struct {
    wifi_quality_metrics_t wifi;
    mesh_quality_metrics_t mesh;
    system_quality_metrics_t system;
    
    uint8_t overall_score;         // 0-100 combined score
    network_quality_level_t level; // Quality level enum
    
    uint32_t last_update_time;     // Last assessment timestamp
    bool is_valid;                 // Assessment validity flag
} network_quality_assessment_t;

// Historical Data for Trending
typedef struct {
    uint8_t scores[24];            // Hourly scores for last 24 hours
    uint8_t current_hour;          // Current hour index (0-23)
    uint8_t daily_avg;             // Daily average score
    uint8_t weekly_avg;            // Weekly average score (7 days)
} network_quality_history_t;

// ============== FUNCTION DECLARATIONS ==============

// Initialize network quality monitoring
void oxii_network_quality_init(void);

// Update network quality metrics (call periodically)
void oxii_network_quality_update(void);

// Get current network quality assessment
network_quality_assessment_t oxii_network_quality_get_current(void);

// Get quality level as string
const char* oxii_network_quality_level_to_string(network_quality_level_t level);

// Get quality color for UI (RGB hex)
uint32_t oxii_network_quality_get_color(network_quality_level_t level);

// Print detailed quality report
void oxii_network_quality_print_report(void);

// Get quality trend (improving/stable/degrading)
int8_t oxii_network_quality_get_trend(void);

// Set WiFi metrics from WiFi manager
void oxii_network_quality_set_wifi_metrics(int8_t rssi, bool is_connected);

// Set mesh metrics from mesh manager
void oxii_network_quality_set_mesh_metrics(uint8_t nodes_online, uint8_t nodes_total, 
                                          uint16_t avg_response_ms, uint8_t success_rate);

// Add mesh node RSSI sample
void oxii_network_quality_add_mesh_rssi_sample(int8_t rssi);

// Record mesh command result
void oxii_network_quality_record_mesh_command(bool success, uint16_t response_time_ms);

// Get network recommendations
void oxii_network_quality_get_recommendations(char* buffer, size_t buffer_size);

#ifdef __cplusplus
}
#endif 