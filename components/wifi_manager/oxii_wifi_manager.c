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
static char ssid_list[OXII_WIFI_SSID_LIST_MAX_SIZE] = {0};
static uint16_t ssid_list_len = 0;

static void oxii_wifi_station_process_scan_results(void);
static const char* oxii_wifi_station_get_auth_mode_name(wifi_auth_mode_t auth_mode);

// WiFi event handler
void oxii_wifi_manager_event_handler(void* arg, esp_event_base_t event_base,
                             int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_STA_START:
                //esp_wifi_connect();
                break;
            case WIFI_EVENT_STA_CONNECTED:
                xEventGroupSetBits(oxii_radio_event_get_handle(),
                            OXII_RADIO_EVT_WIFI_CONNECTED_BIT);
                break;
            case WIFI_EVENT_STA_DISCONNECTED:
                xEventGroupSetBits(oxii_radio_event_get_handle(),
                            OXII_RADIO_EVT_WIFI_DISCONNECTED_BIT);
                //esp_wifi_connect();
                break;
            case WIFI_EVENT_SCAN_DONE:
                ESP_LOGW(TAG, "WiFi scan completed");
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
    
    // Create default event loop
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    // Create default WiFi station netif
    esp_netif_t* sta_netif = esp_netif_create_default_wifi_sta();
    if (sta_netif == NULL) {
        ESP_LOGE(TAG, "Failed to create default WiFi station netif");
        return;
    }

    // Initialize WiFi with default config
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // Set WiFi storage to flash
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_FLASH));

    // Get and log MAC address
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_wifi_get_mac(WIFI_IF_STA, mac));
    ESP_LOGW(TAG, "WiFi MAC address: %02x:%02x:%02x:%02x:%02x:%02x", 
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    // Set WiFi mode to station
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    // Register event handler
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                            &oxii_wifi_manager_event_handler,
                                            NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID,
                                            &oxii_wifi_manager_event_handler,
                                            NULL));
    // Start WiFi
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGW(TAG, "WiFi station initialized successfully");
}

void oxii_wifi_manager_scan(void)
{
    wifi_scan_config_t scan_config;  // Zero-init tất cả fields
    memset(&scan_config, 0, sizeof(scan_config));

    scan_config.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    scan_config.show_hidden = true;  // Ví dụ: muốn quét cả mạng ẩn
    
    xEventGroupClearBits(oxii_radio_event_get_handle(),
                        OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT);
    ESP_LOGW(TAG, "Starting WiFi scan...");
    ESP_ERROR_CHECK(esp_wifi_scan_start(&scan_config, false)); // false = asynchronous
}

void oxii_wifi_manager_get_ssid_list(char *ssid_list_out, uint16_t *actual_size)
{
    if (ssid_list_out == NULL || actual_size == NULL) {
        return;
    }

    // Copy the SSID list to the provided buffer
    memcpy(ssid_list_out, ssid_list, ssid_list_len);
    *actual_size = ssid_list_len;

    return;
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
    ESP_LOGW(TAG, "Found %d WiFi networks", ap_count);
    
    if (ap_count == 0) {
        return;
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
    printf("----------------------------------------------------------------------\r\n");
    
    for (int i = 0; i < ap_count; i++) {
        printf("%-32s | %02x:%02x:%02x:%02x:%02x:%02x | %-4d | %-12d | %s\n",
               ap_list[i].ssid,
               ap_list[i].bssid[0], ap_list[i].bssid[1], ap_list[i].bssid[2],
               ap_list[i].bssid[3], ap_list[i].bssid[4], ap_list[i].bssid[5],
               ap_list[i].primary,
               ap_list[i].rssi,
               oxii_wifi_station_get_auth_mode_name(ap_list[i].authmode));
        
        // Chỉ thêm SSID vào danh sách nếu authmode không phải UNKNOWN
        if (ap_list[i].authmode != WIFI_AUTH_MAX) {
            // Add SSID to list if there's enough space
            uint16_t ssid_len = strlen((char *)ap_list[i].ssid);
            if (ssid_list_len + ssid_len + 1 < OXII_WIFI_SSID_LIST_MAX_SIZE) {
                if (ssid_list_len > 0) {
                    ssid_list[ssid_list_len++] = OXII_WIFI_SSID_LIST_SEPARATOR;
                }
                strcpy(&ssid_list[ssid_list_len], (const char *)ap_list[i].ssid);
                ssid_list_len += ssid_len;
            }
        }
    }
    
    ESP_LOGW(TAG, "SSID list: %s", ssid_list);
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

// Example function to wait for WiFi connection and IP
// bool oxii_wifi_station_wait_for_connection(TickType_t xTicksToWait) {
//     EventBits_t uxBits = xEventGroupWaitBits(
//         oxii_radio_event_get_handle(),                    // Event group handle
//         WIFI_EVENT_CONNECTED_BIT | WIFI_EVENT_GOT_IP_BIT,  // Bits to wait for
//         pdTRUE,                                     // Clear bits before returning
//         pdFALSE,                                    // Wait for any bit
//         xTicksToWait                                // Timeout
//     );
    
//     return (uxBits & (WIFI_EVENT_CONNECTED_BIT | WIFI_EVENT_GOT_IP_BIT)) != 0;
// }
