#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"

#include "oxii_wifi_manager.h"
#include "oxii_radio_event.h"

static const char *TAG = "OXII_WIFI_STATION";

// Static buffer to store SSID list
static char ssid_list[OXII_RADIO_BUFFER_MAX_SIZE];
static uint16_t ssid_list_len;
static char device_ip[20];

static void oxii_wifi_station_process_scan_results(void);
static const char* oxii_wifi_station_get_auth_mode_name(wifi_auth_mode_t auth_mode);

// WiFi event handler
void oxii_wifi_manager_event_handler(void* arg, esp_event_base_t event_base,
                             int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_STA_START:
                ESP_LOGI(TAG, "WiFi started");
                xEventGroupSetBits(oxii_radio_event_get_handle(),
                            OXII_RADIO_EVT_WIFI_STARTED_BIT);
                break;
            case WIFI_EVENT_STA_CONNECTED:
                ESP_LOGI(TAG, "Kết nối WiFi thành công");
                xEventGroupSetBits(oxii_radio_event_get_handle(),
                            OXII_RADIO_EVT_WIFI_CONNECTED_BIT);
                xEventGroupClearBits(oxii_radio_event_get_handle(),
                            OXII_RADIO_EVT_WIFI_DISCONNECTED_BIT);
                break;
            case WIFI_EVENT_STA_DISCONNECTED:
                ESP_LOGI(TAG, "Mất kết nối WiFi");
                xEventGroupSetBits(oxii_radio_event_get_handle(),
                            OXII_RADIO_EVT_WIFI_DISCONNECTED_BIT);
                wifi_event_sta_disconnected_t* disconn = (wifi_event_sta_disconnected_t*) event_data;
                ESP_LOGW(TAG, "Disconnected: reason=%d", disconn->reason);
                esp_wifi_connect();  // thử kết nối lại
                break;
            case WIFI_EVENT_SCAN_DONE:
                ESP_LOGI(TAG, "Quét WiFi hoàn tất");
                oxii_wifi_station_process_scan_results();
                xEventGroupSetBits(oxii_radio_event_get_handle(),
                            OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT);
                break;
            default:
                break;
        }
    } else if (event_base == IP_EVENT) {
        switch (event_id) {
            case IP_EVENT_STA_GOT_IP:
                xEventGroupSetBits(oxii_radio_event_get_handle(),
                            OXII_RADIO_EVT_WIFI_GOT_IP_BIT);
                ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
                memset(device_ip, 0, sizeof(device_ip));
                sprintf(device_ip, IPSTR, IP2STR(&event->ip_info.ip));
                break;

            case IP_EVENT_STA_LOST_IP:
                xEventGroupSetBits(oxii_radio_event_get_handle(),
                            OXII_RADIO_EVT_WIFI_LOST_IP_BIT);
                break;

            default:
                break;
        }
    }
}

void oxii_wifi_manager_init(void)
{
    // Initialize TCP/IP network interface
    ESP_ERROR_CHECK(esp_netif_init());
    
    // Create default WiFi station netif
    esp_netif_t* sta_netif = esp_netif_create_default_wifi_sta();
    if (sta_netif == NULL) {
        ESP_LOGE(TAG, "Failed to create default WiFi station netif");
        return;
    }

    // Initialize WiFi with default config
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    // Set WiFi storage to flash
    esp_wifi_set_storage(WIFI_STORAGE_FLASH);

    // Set WiFi mode to station
    esp_wifi_set_mode(WIFI_MODE_STA);

    // Register event handler
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                &oxii_wifi_manager_event_handler,
                                NULL);
    esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID,
                                &oxii_wifi_manager_event_handler,
                                NULL);
    // Start WiFi
    esp_wifi_start();
    
    ESP_LOGW(TAG, "Khởi tạo WiFi thành công");
}

void oxii_wifi_manager_scan(void)
{
    wifi_scan_config_t scan_config;  // Zero-init tất cả fields
    memset(&scan_config, 0, sizeof(scan_config));

    scan_config.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    scan_config.show_hidden = true;  // Ví dụ: muốn quét cả mạng ẩn
    
    xEventGroupClearBits(oxii_radio_event_get_handle(),
                        OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT);
    ESP_LOGI(TAG, "Starting WiFi scan...");
    ESP_ERROR_CHECK(esp_wifi_scan_start(&scan_config, false)); // false = asynchronous
}

// Lấy thông tin kết nối với Access Point: tên, ip, mac, rssi
oxii_wifi_ap_info_t oxii_wifi_manager_get_info_ap(void)
{
    oxii_wifi_ap_info_t ap_info = {0};
    wifi_ap_record_t ap_record;

    if (esp_wifi_sta_get_ap_info(&ap_record) == ESP_OK) {
        ap_info.rssi = ap_record.rssi;
        memcpy(ap_info.ssid, ap_record.ssid, sizeof(ap_info.ssid));
    }
    // Get and log MAC address
    uint8_t mac[6];
    esp_wifi_get_mac(WIFI_IF_STA, mac);
    sprintf(ap_info.mac, "%02x:%02x:%02x:%02x:%02x:%02x", 
            mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    memcpy(ap_info.ip, device_ip, sizeof(ap_info.ip));

    return ap_info;
}

void oxii_wifi_manager_get_ssid_list(char *ssid_list_out, uint16_t *actual_size)
{
    if (ssid_list_out == NULL || actual_size == NULL) {
        return;
    }

    // Copy the SSID list to the provided buffer
    memcpy(ssid_list_out, ssid_list, ssid_list_len);
    *actual_size = ssid_list_len;
}

// Function to process scan results
static void oxii_wifi_station_process_scan_results(void) {
    uint16_t ap_count = 0;
    wifi_ap_record_t *ap_list = NULL;
    
    // Reset SSID list
    memset(ssid_list, 0, sizeof(ssid_list));
    ssid_list_len = 0;
    
    // Get number of detected APs
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_num(&ap_count));
    
    if (ap_count == 0) {
        return;
    } else if (ap_count > 15) {
        ap_count = 15;  // Giới hạn số lượng AP nếu vượt quá
    }
    // Allocate memory for AP list
    ap_list = (wifi_ap_record_t *)malloc(sizeof(wifi_ap_record_t) * ap_count);
    if (ap_list == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory for AP list");
        return;
    }
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&ap_count, ap_list));
    
    // Print discovered networks and build SSID list
    printf("%-32s | %-17s | %-4s | %-12s | %s\n", "SSID", "MAC", "CHAN", "RSSI", "AUTH");
    printf("---------------------------------------------------------------------------------\r\n");
    
    for (int i = 0; i < ap_count; i++) {
        if (strlen((const char *)ap_list[i].ssid) > 0) {
            printf("%-32s | %02x:%02x:%02x:%02x:%02x:%02x | %-4d | %-12d | %s\n",
                ap_list[i].ssid,
                ap_list[i].bssid[0], ap_list[i].bssid[1], ap_list[i].bssid[2],
                ap_list[i].bssid[3], ap_list[i].bssid[4], ap_list[i].bssid[5],
                ap_list[i].primary,
                ap_list[i].rssi,
                oxii_wifi_station_get_auth_mode_name(ap_list[i].authmode));

            // Add SSID to list if there's enough space
            uint16_t ssid_len = strlen((char *)ap_list[i].ssid);
            if (ssid_list_len + ssid_len + 1 < OXII_RADIO_BUFFER_MAX_SIZE) {
                if (ssid_list_len > 0) {
                    ssid_list[ssid_list_len++] = OXII_RADIO_BUFFER_SEPARATOR_CHAR;
                }
                strcpy(&ssid_list[ssid_list_len], (const char *)ap_list[i].ssid);
                ssid_list_len += ssid_len;
            }
        }
    }
    free(ap_list);
}

// Helper function to get authentication mode name
static const char* oxii_wifi_station_get_auth_mode_name(wifi_auth_mode_t auth_mode) {
    switch(auth_mode) {
        case WIFI_AUTH_OPEN: return "OPEN";
        case WIFI_AUTH_WEP: return "WEP";
        case WIFI_AUTH_WPA_PSK: return "WPA_PSK";
        case WIFI_AUTH_WPA2_PSK: return "WPA2_PSK";
        case WIFI_AUTH_WPA_WPA2_PSK: return "WPA_WPA2_PSK";
        case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2_ENTERPRISE";
        default: return "UNKNOWN";
    }
}
