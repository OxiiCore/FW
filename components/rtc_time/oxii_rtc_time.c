/**
 ******************************************************************************
 * @file    date_time.c
 * @author  OXII TEK Co.,LTD.
 *          diep.hd@oxiitek.com
 * @date    April 30, 2025
 ******************************************************************************/
#include "esp_sntp.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"

#include "oxii_rtc_time.h"

static bool is_init_sntp, is_sync_sntp;

static void time_sync_notification_cb(struct timeval *tv)
{
    is_sync_sntp = true;
    
    // Log successful SNTP sync với Vietnam time
    struct tm timeinfo = oxii_rtc_time_get_current();
    char time_str[64];
    strftime(time_str, sizeof(time_str), "%d/%m/%Y %H:%M:%S %Z (UTC%z)", &timeinfo);
    
    ESP_LOGI("RTC_TIME", "🕐✅ SNTP synchronized! Vietnam time: %s", time_str);
    ESP_LOGI("RTC_TIME", "📡 Time source: vn.pool.ntp.org (primary), asia.pool.ntp.org (backup)");
}

void oxii_rtc_time_init(bool sntp_init)
{
    // Cấu hình timezone Việt Nam UTC+7 (ICT - Indochina Time)
    // Format: <std>-<offset> where offset is hours WEST of UTC
    // Vì VN là UTC+7, nên offset = -7 (7 giờ EAST của UTC)
    setenv("TZ", "ICT-7", 1);
    tzset();
    
    ESP_LOGI("RTC_TIME", "🌍 Timezone set to Vietnam (ICT UTC+7)");
    
    is_init_sntp = sntp_init;
    
    // Debug: In thời gian hiện tại sau khi set timezone
    struct tm timeinfo = oxii_rtc_time_get_current();
    char time_str[64];
    strftime(time_str, sizeof(time_str), "%d/%m/%Y %H:%M:%S %Z", &timeinfo);
    ESP_LOGI("RTC_TIME", "📅 Current time: %s", time_str);
}

void oxii_rtc_time_sntp_init(void)
{
    ESP_LOGI("RTC_TIME", "🌐 Starting SNTP sync with Vietnam NTP server + backup...");
    
    // Stop existing SNTP service nếu có
    esp_netif_sntp_deinit();
    ESP_LOGI("RTC_TIME", "🔄 Stopped existing SNTP service");
    
    // Cấu hình SNTP với Vietnam NTP server primary
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("vn.pool.ntp.org");
    
    config.sync_cb = time_sync_notification_cb;
    config.smooth_sync = true;          // Smooth time adjustment
    config.server_from_dhcp = false;    // Không dùng DHCP NTP
    config.wait_for_sync = false;       // Non-blocking
    config.start = true;                // Auto start
    
    esp_err_t ret = esp_netif_sntp_init(&config);
    
    // Add backup Asia NTP server manually after init
    if (ret == ESP_OK) {
        esp_sntp_setservername(1, "asia.pool.ntp.org");
        ESP_LOGI("RTC_TIME", "📡 Backup NTP server added: asia.pool.ntp.org");
    }
    if (ret == ESP_OK) {
        ESP_LOGI("RTC_TIME", "✅ SNTP service started successfully");
        ESP_LOGI("RTC_TIME", "🕐 Waiting for time synchronization...");
    } else {
        ESP_LOGE("RTC_TIME", "❌ Failed to start SNTP: %s", esp_err_to_name(ret));
    }
}

struct tm oxii_rtc_time_get_current(void)
{
    time_t now;
    time(&now); // Lấy timestamp Unix

    struct tm timeinfo;
    localtime_r(&now, &timeinfo); // Chuyển sang struct tm

    // Định dạng thành chuỗi
    char strftime_buf[64];
    strftime(strftime_buf, sizeof(strftime_buf), "%d/%m/%Y %H:%M:%S", &timeinfo);

    return timeinfo;
}

bool oxii_rtc_time_get_timestamp(time_t *now)
{
    time(now); // Lấy timestamp Unix hiện tại
    
    // Không khởi tạo SNTP (Node mode)
    if (!is_init_sntp) {
        ESP_LOGD("RTC_TIME", "⏰ Using system time (Node mode): %lld", (long long)*now);
        return true;
    }

    // Gateway mode - cần SNTP sync
    if (is_sync_sntp) {
        // Tính Vietnam time để log
        struct tm timeinfo;
        localtime_r(now, &timeinfo);
        char time_str[32];
        strftime(time_str, sizeof(time_str), "%H:%M:%S %d/%m/%Y", &timeinfo);
        
        ESP_LOGD("RTC_TIME", "🕐✅ SNTP synced time: %s (timestamp: %lld)", time_str, (long long)*now);
        return true;
    }

    // SNTP chưa sync - warning
    // ESP_LOGW("RTC_TIME", "⚠️ SNTP not synchronized yet, using system time: %lld", (long long)*now);
    
    // Check nếu đã quá lâu không sync (> 2 phút)
    static time_t last_warning = 0;
    if (*now - last_warning > 120) {
        last_warning = *now;
        ESP_LOGW("RTC_TIME", "🔄 Consider checking network connection for SNTP sync");
    }
    
    return false; // Trả về false để indicate SNTP chưa sync
}

void oxii_rtc_time_set_timestamp(time_t now)
{
    struct timeval tv = { .tv_sec = now, .tv_usec = 0};

    settimeofday(&tv, NULL);
    
    ESP_LOGI("RTC_TIME", "🕐 Manual timestamp set: %lld", (long long)now);
}

// ============== SNTP STATUS AND UTILITY FUNCTIONS ==============

bool oxii_rtc_time_is_sntp_synced(void)
{
    return is_sync_sntp;
}

void oxii_rtc_time_sntp_retry(void)
{
    if (!is_init_sntp) {
        ESP_LOGW("RTC_TIME", "⚠️ SNTP not initialized, skipping retry");
        return;
    }
    
    ESP_LOGI("RTC_TIME", "🔄 Retrying SNTP synchronization...");
    is_sync_sntp = false; // Reset sync status
    oxii_rtc_time_sntp_init(); // Reinitialize SNTP
}

void oxii_rtc_time_print_status(void)
{
    time_t now;
    time(&now);
    
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    
    char time_str[64];
    strftime(time_str, sizeof(time_str), "%d/%m/%Y %H:%M:%S %Z (UTC%z)", &timeinfo);
    
    ESP_LOGI("RTC_TIME", "🕐 === TIME STATUS REPORT ===");
    ESP_LOGI("RTC_TIME", "📅 Current time: %s", time_str);
    ESP_LOGI("RTC_TIME", "📡 SNTP enabled: %s", is_init_sntp ? "YES" : "NO");
    ESP_LOGI("RTC_TIME", "🔄 SNTP synced: %s", is_sync_sntp ? "YES" : "NO");
    ESP_LOGI("RTC_TIME", "⏰ Unix timestamp: %lld", (long long)now);
    ESP_LOGI("RTC_TIME", "🌍 Timezone: ICT (UTC+7) - Vietnam");
    
    if (is_init_sntp && !is_sync_sntp) {
        ESP_LOGW("RTC_TIME", "⚠️ SNTP sync pending - check network connection");
    }
}