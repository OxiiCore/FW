#include "oxii_network_quality.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <math.h>

static const char *TAG = "NETWORK_QUALITY";

// ============== PRIVATE VARIABLES ==============

static network_quality_assessment_t current_assessment = {0};
static network_quality_history_t quality_history = {0};

// WiFi tracking variables
static struct {
    int8_t rssi_samples[60];        // 1-minute RSSI samples (1 sample/second)
    uint8_t sample_index;
    uint32_t last_disconnection_time;
    uint16_t disconnection_count_24h;
    uint32_t connection_start_time;
    bool is_connected;
} wifi_tracker = {0};

// Mesh tracking variables  
static struct {
    int8_t rssi_samples[100];       // Recent mesh RSSI samples
    uint8_t rssi_sample_count;
    uint16_t commands_sent;         // Commands sent in last period
    uint16_t commands_successful;   // Successful commands
    uint32_t total_response_time;   // Total response time for averaging
    uint16_t response_count;        // Number of responses received
    uint32_t last_stats_reset;      // Last time stats were reset
} mesh_tracker = {0};

// System tracking variables
static struct {
    uint32_t last_heap_check;
    uint32_t system_start_time;
    uint8_t cpu_samples[10];        // CPU usage samples
    uint8_t cpu_sample_index;
} system_tracker = {0};

// ============== PRIVATE FUNCTION DECLARATIONS ==============

static uint8_t calculate_wifi_quality_score(void);
static uint8_t calculate_mesh_quality_score(void);
static uint8_t calculate_system_quality_score(void);
static network_quality_level_t score_to_level(uint8_t score);
static void update_quality_history(uint8_t score);
static uint8_t calculate_cpu_usage(void);
static uint8_t calculate_heap_fragmentation(void);

// ============== PUBLIC FUNCTION IMPLEMENTATIONS ==============

void oxii_network_quality_init(void)
{
    ESP_LOGI(TAG, "🔍 Initializing Network Quality Assessment");
    
    // Initialize structures
    memset(&current_assessment, 0, sizeof(current_assessment));
    memset(&quality_history, 0, sizeof(quality_history));
    memset(&wifi_tracker, 0, sizeof(wifi_tracker));
    memset(&mesh_tracker, 0, sizeof(mesh_tracker));
    memset(&system_tracker, 0, sizeof(system_tracker));
    
    // Set initial values
    system_tracker.system_start_time = pdTICKS_TO_MS(xTaskGetTickCount());
    mesh_tracker.last_stats_reset = system_tracker.system_start_time;
    
    // Initialize assessment as invalid until first update
    current_assessment.is_valid = false;
    
    ESP_LOGI(TAG, "✅ Network Quality Assessment initialized");
}

void oxii_network_quality_update(void)
{
    uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
    
    // Update WiFi metrics
    current_assessment.wifi.quality_score = calculate_wifi_quality_score();
    
    // Update Mesh metrics
    current_assessment.mesh.quality_score = calculate_mesh_quality_score();
    
    // Update System metrics
    current_assessment.system.quality_score = calculate_system_quality_score();
    
    // Calculate overall score (weighted average)
    uint8_t wifi_weight = 30;   // 30% WiFi
    uint8_t mesh_weight = 50;   // 50% Mesh (most critical)
    uint8_t system_weight = 20; // 20% System
    
    current_assessment.overall_score = 
        (current_assessment.wifi.quality_score * wifi_weight +
         current_assessment.mesh.quality_score * mesh_weight +
         current_assessment.system.quality_score * system_weight) / 100;
    
    // Determine quality level
    current_assessment.level = score_to_level(current_assessment.overall_score);
    
    // Update history
    update_quality_history(current_assessment.overall_score);
    
    // Mark as valid and timestamp
    current_assessment.is_valid = true;
    current_assessment.last_update_time = current_time;
    
    ESP_LOGD(TAG, "📊 Quality Updated: Overall=%d%%, WiFi=%d%%, Mesh=%d%%, System=%d%%",
            current_assessment.overall_score,
            current_assessment.wifi.quality_score,
            current_assessment.mesh.quality_score,
            current_assessment.system.quality_score);
}

network_quality_assessment_t oxii_network_quality_get_current(void)
{
    return current_assessment;
}

const char* oxii_network_quality_level_to_string(network_quality_level_t level)
{
    switch (level) {
        case NETWORK_QUALITY_EXCELLENT: return "Excellent";
        case NETWORK_QUALITY_GOOD:      return "Good";
        case NETWORK_QUALITY_FAIR:      return "Fair";
        case NETWORK_QUALITY_POOR:      return "Poor";
        case NETWORK_QUALITY_CRITICAL:  return "Critical";
        default:                         return "Unknown";
    }
}

uint32_t oxii_network_quality_get_color(network_quality_level_t level)
{
    switch (level) {
        case NETWORK_QUALITY_EXCELLENT: return 0x00FF00; // Green
        case NETWORK_QUALITY_GOOD:      return 0x80FF00; // Light Green
        case NETWORK_QUALITY_FAIR:      return 0xFFFF00; // Yellow
        case NETWORK_QUALITY_POOR:      return 0xFF8000; // Orange
        case NETWORK_QUALITY_CRITICAL:  return 0xFF0000; // Red
        default:                         return 0x808080; // Gray
    }
}

void oxii_network_quality_print_report(void)
{
    if (!current_assessment.is_valid) {
        ESP_LOGW(TAG, "❌ Network quality assessment not available");
        return;
    }
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "============ NETWORK QUALITY REPORT ============");
    ESP_LOGI(TAG, "📈 Overall Score: %d%% (%s)", 
            current_assessment.overall_score,
            oxii_network_quality_level_to_string(current_assessment.level));
    ESP_LOGI(TAG, "");
    
    // WiFi Quality
    ESP_LOGI(TAG, "📶 WiFi Quality: %d%%", current_assessment.wifi.quality_score);
    ESP_LOGI(TAG, "   ├── RSSI: %d dBm (avg: %d dBm)", 
            current_assessment.wifi.rssi, current_assessment.wifi.rssi_avg);
    ESP_LOGI(TAG, "   ├── Stability: %d%%", current_assessment.wifi.connection_stability);
    ESP_LOGI(TAG, "   └── Uptime: %lu hours", current_assessment.wifi.uptime_ms / 3600000);
    ESP_LOGI(TAG, "");
    
    // Mesh Quality
    ESP_LOGI(TAG, "🌐 Mesh Quality: %d%%", current_assessment.mesh.quality_score);
    ESP_LOGI(TAG, "   ├── Nodes: %d/%d online (%d%%)", 
            current_assessment.mesh.nodes_online,
            current_assessment.mesh.nodes_total,
            current_assessment.mesh.nodes_total > 0 ? 
                (current_assessment.mesh.nodes_online * 100) / current_assessment.mesh.nodes_total : 0);
    ESP_LOGI(TAG, "   ├── Response Time: %d ms", current_assessment.mesh.avg_response_time_ms);
    ESP_LOGI(TAG, "   ├── Success Rate: %d%%", current_assessment.mesh.message_success_rate);
    ESP_LOGI(TAG, "   └── Avg RSSI: %d dBm", current_assessment.mesh.avg_mesh_rssi);
    ESP_LOGI(TAG, "");
    
    // System Quality
    ESP_LOGI(TAG, "⚙️ System Quality: %d%%", current_assessment.system.quality_score);
    ESP_LOGI(TAG, "   ├── Free Heap: %lu KB", current_assessment.system.free_heap_kb);
    ESP_LOGI(TAG, "   ├── CPU Usage: %d%%", current_assessment.system.cpu_usage);
    ESP_LOGI(TAG, "   └── Uptime: %lu hours", current_assessment.system.uptime_hours);
    ESP_LOGI(TAG, "");
    
    // Trend
    int8_t trend = oxii_network_quality_get_trend();
    const char* trend_str = (trend > 0) ? "Improving ↗️" : 
                           (trend < 0) ? "Degrading ↘️" : "Stable ➡️";
    ESP_LOGI(TAG, "📊 Trend: %s", trend_str);
    ESP_LOGI(TAG, "===============================================");
}

int8_t oxii_network_quality_get_trend(void)
{
    if (quality_history.current_hour < 2) {
        return 0; // Not enough data
    }
    
    // Compare last 2 hours
    uint8_t current_hour = quality_history.current_hour;
    uint8_t prev_hour = (current_hour == 0) ? 23 : current_hour - 1;
    uint8_t prev_prev_hour = (prev_hour == 0) ? 23 : prev_hour - 1;
    
    uint8_t recent_avg = (quality_history.scores[current_hour] + quality_history.scores[prev_hour]) / 2;
    uint8_t previous_avg = (quality_history.scores[prev_hour] + quality_history.scores[prev_prev_hour]) / 2;
    
    if (recent_avg > previous_avg + 5) return 1;  // Improving
    if (recent_avg < previous_avg - 5) return -1; // Degrading
    return 0; // Stable
}

void oxii_network_quality_set_wifi_metrics(int8_t rssi, bool is_connected)
{
    wifi_tracker.is_connected = is_connected;
    
    if (is_connected) {
        // Track RSSI
        wifi_tracker.rssi_samples[wifi_tracker.sample_index] = rssi;
        wifi_tracker.sample_index = (wifi_tracker.sample_index + 1) % 60;
        
        // Update connection start time if just connected
        if (wifi_tracker.connection_start_time == 0) {
            wifi_tracker.connection_start_time = pdTICKS_TO_MS(xTaskGetTickCount());
        }
        
        // Update current RSSI
        current_assessment.wifi.rssi = rssi;
        
        // Calculate uptime
        current_assessment.wifi.uptime_ms = 
            pdTICKS_TO_MS(xTaskGetTickCount()) - wifi_tracker.connection_start_time;
            
    } else {
        // Record disconnection
        wifi_tracker.last_disconnection_time = pdTICKS_TO_MS(xTaskGetTickCount());
        wifi_tracker.disconnection_count_24h++;
        wifi_tracker.connection_start_time = 0;
        current_assessment.wifi.uptime_ms = 0;
    }
}

void oxii_network_quality_set_mesh_metrics(uint8_t nodes_online, uint8_t nodes_total, 
                                          uint16_t avg_response_ms, uint8_t success_rate)
{
    current_assessment.mesh.nodes_online = nodes_online;
    current_assessment.mesh.nodes_total = nodes_total;
    current_assessment.mesh.avg_response_time_ms = avg_response_ms;
    current_assessment.mesh.message_success_rate = success_rate;
}

void oxii_network_quality_add_mesh_rssi_sample(int8_t rssi)
{
    if (mesh_tracker.rssi_sample_count < 100) {
        mesh_tracker.rssi_samples[mesh_tracker.rssi_sample_count] = rssi;
        mesh_tracker.rssi_sample_count++;
    } else {
        // Shift array and add new sample
        for (int i = 0; i < 99; i++) {
            mesh_tracker.rssi_samples[i] = mesh_tracker.rssi_samples[i + 1];
        }
        mesh_tracker.rssi_samples[99] = rssi;
    }
}

void oxii_network_quality_record_mesh_command(bool success, uint16_t response_time_ms)
{
    mesh_tracker.commands_sent++;
    if (success) {
        mesh_tracker.commands_successful++;
        mesh_tracker.total_response_time += response_time_ms;
        mesh_tracker.response_count++;
    }
    
    // Reset stats every hour
    uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
    if (current_time - mesh_tracker.last_stats_reset > 3600000) { // 1 hour
        mesh_tracker.commands_sent = 0;
        mesh_tracker.commands_successful = 0;
        mesh_tracker.total_response_time = 0;
        mesh_tracker.response_count = 0;
        mesh_tracker.last_stats_reset = current_time;
    }
}

void oxii_network_quality_get_recommendations(char* buffer, size_t buffer_size)
{
    if (!current_assessment.is_valid || !buffer) {
        return;
    }
    
    buffer[0] = '\0'; // Initialize empty string
    
    if (current_assessment.wifi.rssi < -80) {
        strncat(buffer, "• Move closer to WiFi router\n", buffer_size - strlen(buffer) - 1);
    }
    
    if (current_assessment.mesh.nodes_online < current_assessment.mesh.nodes_total * 0.8) {
        strncat(buffer, "• Check mesh node connectivity\n", buffer_size - strlen(buffer) - 1);
    }
    
    if (current_assessment.mesh.avg_response_time_ms > 2000) {
        strncat(buffer, "• Reduce mesh network congestion\n", buffer_size - strlen(buffer) - 1);
    }
    
    if (current_assessment.system.free_heap_kb < 50) {
        strncat(buffer, "• System low on memory\n", buffer_size - strlen(buffer) - 1);
    }
    
    if (current_assessment.overall_score >= 80) {
        strncat(buffer, "• Network quality is good!\n", buffer_size - strlen(buffer) - 1);
    }
}

// ============== PRIVATE FUNCTION IMPLEMENTATIONS ==============

static uint8_t calculate_wifi_quality_score(void)
{
    uint8_t score = 100;
    
    // RSSI score (0-40 points)
    int8_t rssi = current_assessment.wifi.rssi;
    if (rssi >= -50) score += 0;        // Excellent
    else if (rssi >= -60) score -= 5;   // Very Good  
    else if (rssi >= -70) score -= 15;  // Good
    else if (rssi >= -80) score -= 30;  // Fair
    else score -= 40;                   // Poor
    
    // Connection stability (0-30 points)
    if (wifi_tracker.disconnection_count_24h == 0) score += 0;
    else if (wifi_tracker.disconnection_count_24h <= 2) score -= 10;
    else if (wifi_tracker.disconnection_count_24h <= 5) score -= 20;
    else score -= 30;
    
    // Uptime bonus (0-10 points)
    if (current_assessment.wifi.uptime_ms > 86400000) score += 0; // > 24h
    else if (current_assessment.wifi.uptime_ms > 3600000) score -= 5; // > 1h
    else score -= 10; // < 1h
    
    // Calculate average RSSI
    int16_t rssi_sum = 0;
    uint8_t valid_samples = 0;
    for (int i = 0; i < 60; i++) {
        if (wifi_tracker.rssi_samples[i] != 0) {
            rssi_sum += wifi_tracker.rssi_samples[i];
            valid_samples++;
        }
    }
    current_assessment.wifi.rssi_avg = valid_samples > 0 ? rssi_sum / valid_samples : rssi;
    
    return (score > 100) ? 100 : score;  // uint8_t không thể âm
}

static uint8_t calculate_mesh_quality_score(void)
{
    uint8_t score = 100;
    
    // Node availability (0-40 points)
    if (current_assessment.mesh.nodes_total > 0) {
        uint8_t availability = (current_assessment.mesh.nodes_online * 100) / current_assessment.mesh.nodes_total;
        if (availability >= 95) score += 0;
        else if (availability >= 85) score -= 10;
        else if (availability >= 70) score -= 25;
        else score -= 40;
    }
    
    // Response time (0-30 points)
    uint16_t response_time = current_assessment.mesh.avg_response_time_ms;
    if (response_time <= 500) score += 0;
    else if (response_time <= 1000) score -= 10;
    else if (response_time <= 2000) score -= 20;
    else score -= 30;
    
    // Success rate (0-30 points)
    uint8_t success_rate = current_assessment.mesh.message_success_rate;
    if (success_rate >= 95) score += 0;
    else if (success_rate >= 85) score -= 10;
    else if (success_rate >= 70) score -= 20;
    else score -= 30;
    
    // Calculate average mesh RSSI
    if (mesh_tracker.rssi_sample_count > 0) {
        int16_t rssi_sum = 0;
        for (int i = 0; i < mesh_tracker.rssi_sample_count; i++) {
            rssi_sum += mesh_tracker.rssi_samples[i];
        }
        current_assessment.mesh.avg_mesh_rssi = rssi_sum / mesh_tracker.rssi_sample_count;
    }
    
    return (score > 100) ? 100 : score;  // uint8_t không thể âm
}

static uint8_t calculate_system_quality_score(void)
{
    uint8_t score = 100;
    
    // Memory health (0-40 points)
    uint32_t free_heap = esp_get_free_heap_size();
    uint32_t min_free_heap = esp_get_minimum_free_heap_size();
    
    current_assessment.system.free_heap_kb = free_heap / 1024;
    current_assessment.system.min_free_heap_kb = min_free_heap / 1024;
    current_assessment.system.heap_fragmentation = calculate_heap_fragmentation();
    
    if (free_heap >= 100*1024) score += 0;        // > 100KB
    else if (free_heap >= 50*1024) score -= 10;   // > 50KB
    else if (free_heap >= 25*1024) score -= 25;   // > 25KB
    else score -= 40;                             // < 25KB
    
    // CPU usage (0-30 points)
    uint8_t cpu_usage = calculate_cpu_usage();
    current_assessment.system.cpu_usage = cpu_usage;
    if (cpu_usage <= 50) score += 0;
    else if (cpu_usage <= 70) score -= 10;
    else if (cpu_usage <= 85) score -= 20;
    else score -= 30;
    
    // System uptime (0-10 points)
    uint32_t uptime_ms = pdTICKS_TO_MS(xTaskGetTickCount()) - system_tracker.system_start_time;
    current_assessment.system.uptime_hours = uptime_ms / 3600000;
    
    if (uptime_ms > 86400000) score += 0;  // > 24h uptime is good
    else score -= 5;
    
    return (score > 100) ? 100 : score;  // uint8_t không thể âm
}

static network_quality_level_t score_to_level(uint8_t score)
{
    if (score >= 90) return NETWORK_QUALITY_EXCELLENT;
    if (score >= 70) return NETWORK_QUALITY_GOOD;
    if (score >= 50) return NETWORK_QUALITY_FAIR;
    if (score >= 20) return NETWORK_QUALITY_POOR;
    return NETWORK_QUALITY_CRITICAL;
}

static void update_quality_history(uint8_t score)
{
    // Update current hour score
    quality_history.scores[quality_history.current_hour] = score;
    
    // Calculate daily average
    uint16_t sum = 0;
    uint8_t count = 0;
    for (int i = 0; i < 24; i++) {
        if (quality_history.scores[i] > 0) {
            sum += quality_history.scores[i];
            count++;
        }
    }
    quality_history.daily_avg = count > 0 ? sum / count : score;
}

static uint8_t calculate_cpu_usage(void)
{
    // Simplified CPU usage estimation based on free RTOS stats
    // This is a placeholder - real implementation would use actual CPU monitoring
    // uint32_t idle_time = 0;
    // uint32_t total_time = 1000; // Assume 1 second measurement window
    
    // Estimate based on system responsiveness
    return 30; // Placeholder: assume 30% CPU usage
}

static uint8_t calculate_heap_fragmentation(void)
{
    uint32_t free_heap = esp_get_free_heap_size();
    uint32_t largest_block = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
    
    if (free_heap == 0) return 100;
    
    uint8_t fragmentation = 100 - ((largest_block * 100) / free_heap);
    return fragmentation;
} 