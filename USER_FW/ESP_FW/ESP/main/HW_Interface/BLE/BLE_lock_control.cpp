/**
 ******************************************************************************
 * @file    BLE_lock_control.cpp
 * @author  Sharitek Co.,LTD.
 * @date    December 2024
 * @brief   BLE Lock Control Callbacks and State Management
 ******************************************************************************
 */

#include "BLE_lock_control.h"
#include "BLE_lock_client.h"
#include "MqttHandler.h"
#include "SMT_Protocol.h"
#include "esp_log.h"
#include <string.h>
#include <time.h>
#include <inttypes.h>

static const char *TAG = "BLE_LockControl";

// BLE Lock Client state
static bool lock_connecting = false;
static bool lock_connected = false;
static bool unlock_command_sent = false;  // Flag để đảm bảo chỉ gửi unlock command một lần
static uint8_t last_connected_lock_mac[6] = {0};  // Lưu MAC của lock đã kết nối để publish khi disconnect

/*******************************************************************************
 * BLE Lock Client Callbacks
 ******************************************************************************/
static void lock_connect_callback(bool success, ble_lock_connect_response_t *response)
{
    lock_connecting = false;
    
    if (success && response != NULL) {
        lock_connected = true;
        ESP_LOGI(TAG, "*** LOCK CONNECTED SUCCESSFULLY! ***");
        ESP_LOGI(TAG, "    Device version: 0x%08" PRIx32, response->device_version);
        ESP_LOGI(TAG, "    Battery level: %d%%", response->battery_level);
        ESP_LOGI(TAG, "    Session key received - ready to send commands");
        
        // Save MAC address for disconnection publishing
        uint8_t lock_mac[6] = {0};
        if (BLE_LockClient_getConnectedMac(lock_mac)) {
            memcpy(last_connected_lock_mac, lock_mac, 6);
        }
    } else {
        lock_connected = false;
        ESP_LOGE(TAG, "*** LOCK CONNECTION FAILED ***");
        
        // Publish connection failure status
        uint8_t lock_mac[6] = {0};
        bool has_mac = false;
        
        // Try to get MAC from pending_lock_command
        if (PROTO_getPendingLockMac(lock_mac)) {
            has_mac = true;
        } else {
            // Try to get from BLE client (might still have MAC stored)
            if (BLE_LockClient_getConnectedMac(lock_mac)) {
                has_mac = true;
            }
        }
        
        if (has_mac) {
            char mac_str[13] = {0};
            sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                    lock_mac[0], lock_mac[1], lock_mac[2],
                    lock_mac[3], lock_mac[4], lock_mac[5]);
            MQTT_PublishLockConnection(mac_str, false);
            ESP_LOGI(TAG, "LOCK: Published connection failure status: connected=0, MAC=%s", mac_str);
        } else {
            ESP_LOGW(TAG, "LOCK: Could not get MAC address for publishing connection failure");
        }
    }
}

static void lock_response_callback(uint8_t command, uint8_t result, uint8_t *data, uint16_t data_len)
{
    // Phân biệt Response vs Event/Notification
    // Event/Notification: command 0x84 (Open Log), 0x85 (Alarm Report) với result = 0
    // Response: các command khác hoặc có result code khác 0
    bool is_event = false;
    const char* packet_type_str = "RESPONSE";
    
    if ((command == 0x84 || command == 0x85) && result == 0) {
        is_event = true;
        packet_type_str = "EVENT/NOTIFICATION";
    }
    
    // Log tất cả commands nhận được từ khóa để debug
    if (is_event) {
        ESP_LOGI(TAG, "LOCK: ========== Received EVENT/NOTIFICATION 0x%02X from lock (khóa tự động gửi) ==========", command);
        if (command == 0x84) {
            ESP_LOGI(TAG, "LOCK: Event Type: OPEN LOG REPORT (0x84) - Khóa tự động báo cáo nhật ký mở khóa");
        } else if (command == 0x85) {
            ESP_LOGI(TAG, "LOCK: Event Type: ALARM REPORT (0x85) - Khóa tự động báo cáo cảnh báo");
        }
    } else {
        ESP_LOGI(TAG, "LOCK: ========== Received RESPONSE 0x%02X from lock (phản hồi command) ==========", command);
    }
    
    ESP_LOGI(TAG, "LOCK: Packet Type: %s, Command: 0x%02X, Result: %d, Data length: %d bytes", 
             packet_type_str, command, result, data_len);
    
    if (data_len > 0) {
        ESP_LOGI(TAG, "LOCK: Command 0x%02X raw data (first 32 bytes):", command);
        esp_log_buffer_hex("LOCK", data, data_len > 32 ? 32 : data_len);
    }
    
    switch (command) {
        case CMD_CONNECT:
            if (result == ERR_SUCCESS || (result == 1 && data_len >= 21)) {
                ESP_LOGI(TAG, "LOCK: CMD_CONNECT SUCCESS - Session key received");
                
                // Publish connection status
                uint8_t lock_mac[6] = {0};
                if (BLE_LockClient_getConnectedMac(lock_mac)) {
                    char mac_str[13] = {0};
                    sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                            lock_mac[0], lock_mac[1], lock_mac[2],
                            lock_mac[3], lock_mac[4], lock_mac[5]);
                    MQTT_PublishLockConnection(mac_str, true);
                    ESP_LOGI(TAG, "LOCK: Published connection status: connected=1, MAC=%s", mac_str);
                    
                    // Save MAC address for disconnection publishing
                    memcpy(last_connected_lock_mac, lock_mac, 6);
                } else {
                    ESP_LOGW(TAG, "LOCK: Could not get MAC address for publishing connection status");
                }
                
                if (!unlock_command_sent) {
                    unlock_command_sent = true;
                    
                    // Check for pending lock command from MQTT control/config topics
                    // This will execute unlock/add_password/add_card commands immediately after CMD_CONNECT succeeds
                    // For activated locks: uses MAC + SECRET_KEY from MQTT, then sends unlock (0x06) right away
                    PROTO_executePendingLockCommand();
                } else {
                    ESP_LOGW(TAG, "    Commands already sent, skipping duplicate request");
                }
            } else {
                ESP_LOGE(TAG, "LOCK: CMD_CONNECT FAILED (error %d)", result);
                
                // Publish connection failure status
                // Try to get MAC from pending_lock_command or from lock device
                uint8_t lock_mac[6] = {0};
                bool has_mac = false;
                
                // First try to get from connected lock (might still be in connecting state)
                if (BLE_LockClient_getConnectedMac(lock_mac)) {
                    has_mac = true;
                } else {
                    // Try to get from pending_lock_command
                    if (PROTO_getPendingLockMac(lock_mac)) {
                        has_mac = true;
                    }
                }
                
                if (has_mac) {
                    char mac_str[13] = {0};
                    sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                            lock_mac[0], lock_mac[1], lock_mac[2],
                            lock_mac[3], lock_mac[4], lock_mac[5]);
                    MQTT_PublishLockConnection(mac_str, false);
                    ESP_LOGI(TAG, "LOCK: Published connection status: connected=0, MAC=%s", mac_str);
                } else {
                    ESP_LOGW(TAG, "LOCK: Could not get MAC address for publishing connection failure");
                }
            }
            break;
            
        case CMD_ACTIVATE:
            if (result == ERR_SUCCESS) {
                ESP_LOGI(TAG, "LOCK: CMD_ACTIVATE SUCCESS - Device activated");
            } else {
                ESP_LOGE(TAG, "LOCK: CMD_ACTIVATE FAILED (error %d)", result);
            }
            break;
            
        case CMD_UNLOCK:
            if (result == ERR_SUCCESS) {
                uint8_t lock_mac[6] = {0};
                if (BLE_LockClient_getConnectedMac(lock_mac)) {
                    char mac_str[13] = {0};
                    sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                            lock_mac[0], lock_mac[1], lock_mac[2],
                            lock_mac[3], lock_mac[4], lock_mac[5]);
                    time_t now;
                    time(&now);
                    uint64_t timestamp_ms = (uint64_t)now * 1000; 
                    
                    // Publish unlock status
                    MQTT_PublishLockStatus("unlock", mac_str, timestamp_ms);
                    ESP_LOGI(TAG, "LOCK: CMD_UNLOCK SUCCESS - Door unlocked, MAC=%s", mac_str);
                }
            } else {
                uint8_t lock_mac[6] = {0};
                if (BLE_LockClient_getConnectedMac(lock_mac)) {
                    char mac_str[13] = {0};
                    sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                            lock_mac[0], lock_mac[1], lock_mac[2],
                            lock_mac[3], lock_mac[4], lock_mac[5]);
                    
                    time_t now;
                    time(&now);
                    uint64_t timestamp_ms = (uint64_t)now * 1000;
                    
                    MQTT_PublishLockStatus("lock", mac_str, timestamp_ms);
                    ESP_LOGE(TAG, "LOCK: CMD_UNLOCK FAILED (error %d), MAC=%s", result, mac_str);
                } else {
                    ESP_LOGE(TAG, "LOCK: CMD_UNLOCK FAILED (error %d)", result);
                }
            }
            break;
            
        case CMD_ADD_PASSWORD:
            {
                uint8_t lock_mac[6] = {0};
                bool has_mac = BLE_LockClient_getConnectedMac(lock_mac);
                char mac_str[13] = {0};
                
                if (has_mac) {
                    sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                            lock_mac[0], lock_mac[1], lock_mac[2],
                            lock_mac[3], lock_mac[4], lock_mac[5]);
                }
                
                // Get password info from pending command
                char password[7] = {0};
                uint32_t valid_from = 0;
                uint32_t valid_to = 0;
                char lock_name[33] = {0};
                uint32_t pending_key_id = 0;
                
                bool has_pending_info = PROTO_getPendingPasswordInfo(password, &valid_from, &valid_to, lock_name, &pending_key_id);
                
                if (result == ERR_SUCCESS && data_len >= 4) {
                    // SUCCESS: Publish with success=1
                    uint32_t key_id = (data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3];
                    ESP_LOGI(TAG, "LOCK: CMD_ADD_PASSWORD SUCCESS - KeyID=0x%08" PRIx32, key_id);
                    
                    if (has_mac && has_pending_info) {
                        // Publish success response
                        MQTT_PublishLockControlAddPass(mac_str, lock_name, key_id, password, 
                                                       KEY_PERM_ADMIN, true, valid_from, valid_to, true);
                        ESP_LOGI(TAG, "LOCK: Published ADD_PASS success (success=1) to lock_control topic");
                    } else {
                        if (!has_mac) {
                            ESP_LOGE(TAG, "LOCK: Could not get MAC address for publishing");
                        }
                        if (!has_pending_info) {
                            ESP_LOGE(TAG, "LOCK: Could not get password info for publishing");
                        }
                    }
                } else {
                    ESP_LOGE(TAG, "LOCK: CMD_ADD_PASSWORD FAILED (error %d)", result);                    
                    uint32_t key_id = pending_key_id;
                    if (key_id == 0x7FFFFFFF || key_id == 0xFFFFFFFF || key_id == 0) {
                        ESP_LOGW(TAG, "LOCK: Invalid key_id detected: 0x%08" PRIx32 " (%" PRIu32 "), this may indicate a parsing error", key_id, key_id);
                        ESP_LOGW(TAG, "LOCK: pending_key_id from PROTO_getPendingPasswordInfo: 0x%08" PRIx32, pending_key_id);
                    }                    
                    ESP_LOGI(TAG, "LOCK: Using key_id from pending command: 0x%08" PRIx32 " (%" PRIu32 ") for failure response", key_id, key_id);                    
                    if (has_mac && has_pending_info) {
                        // Publish failure response
                        MQTT_PublishLockControlAddPass(mac_str, lock_name, key_id, password, 
                                                       KEY_PERM_ADMIN, false, valid_from, valid_to, false);
                        ESP_LOGI(TAG, "LOCK: Published ADD_PASS failure (success=0) to lock_control topic");
                    } else {
                        if (!has_mac) {
                            ESP_LOGE(TAG, "LOCK: Could not get MAC address for publishing failure");
                        }
                        if (!has_pending_info) {
                            ESP_LOGE(TAG, "LOCK: Could not get password info for publishing failure");
                        }
                    }
                }
                
                if (has_pending_info) {
                    PROTO_clearPendingLockCommand();
                }
            }
            break;
            
        case CMD_ADD_KEY:
            if (result == ERR_SUCCESS && data_len >= 5) {
                uint32_t key_id;
                if (data_len >= 6) {
                    key_id = (data[2] << 24) | (data[3] << 16) | (data[4] << 8) | data[5];
                } else {
                    key_id = (data[1] << 24) | (data[2] << 16) | (data[3] << 8) | data[4];
                }
                ESP_LOGI(TAG, "LOCK: CMD_ADD_KEY SUCCESS - KeyID=0x%08" PRIx32, key_id);
            } else {
                ESP_LOGE(TAG, "LOCK: CMD_ADD_KEY FAILED (error %d)", result);
            }
            break;
            
        case CMD_ADD_LOCAL_KEY:
            if (result == ERR_SUCCESS) {
                ESP_LOGI(TAG, "LOCK: CMD_ADD_LOCAL_KEY SUCCESS - Enroll started");
            } else {
                ESP_LOGE(TAG, "LOCK: CMD_ADD_LOCAL_KEY FAILED (error %d)", result);
            }
            break;
            
        case CMD_DELETE_KEY:
            {
                uint8_t lock_mac[6] = {0};
                bool has_mac = BLE_LockClient_getConnectedMac(lock_mac);
                char mac_str[13] = {0};
                
                if (has_mac) {
                    sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                            lock_mac[0], lock_mac[1], lock_mac[2],
                            lock_mac[3], lock_mac[4], lock_mac[5]);
                }
                
                // Get delete password info from pending command
                uint32_t key_id = 0;
                uint8_t key_type = KEY_TYPE_PASSWORD;
                char lock_name[33] = {0};
                
                bool has_pending_info = PROTO_getPendingDeletePasswordInfo(&key_id, &key_type, lock_name);
            
                if (result == ERR_SUCCESS) {
                    // SUCCESS: Publish with success=1
                    ESP_LOGI(TAG, "LOCK: CMD_DELETE_KEY SUCCESS - KeyID=0x%08" PRIx32, key_id);
                    
                    if (has_mac && has_pending_info) {
                        MQTT_PublishLockControlDelPass(mac_str, lock_name, key_id, key_type, true);
                        ESP_LOGI(TAG, "LOCK: Published DEL_PASS success (success=1) to lock_control topic");
                    } else {
                        if (!has_mac) {
                            ESP_LOGE(TAG, "LOCK: Could not get MAC address for publishing");
                        }
                        if (!has_pending_info) {
                            ESP_LOGE(TAG, "LOCK: Could not get delete password info for publishing");
                        }
                    }
                } else {
                    // FAILURE: Publish with success=0
                    ESP_LOGE(TAG, "LOCK: CMD_DELETE_KEY FAILED (error %d)", result);
                    
                    if (has_mac && has_pending_info) {
                        // Publish failure response
                        MQTT_PublishLockControlDelPass(mac_str, lock_name, key_id, key_type, false);
                        ESP_LOGI(TAG, "LOCK: Published DEL_PASS failure (success=0) to lock_control topic");
                    } else {
                        if (!has_mac) {
                            ESP_LOGE(TAG, "LOCK: Could not get MAC address for publishing failure");
                        }
                        if (!has_pending_info) {
                            ESP_LOGE(TAG, "LOCK: Could not get delete password info for publishing failure");
                        }
                    }
                }
                
                // Clear pending command after publishing (both success and failure)
                if (has_pending_info) {
                    PROTO_clearPendingLockCommand();
                }
            }
            break;
            
        case 0x84:
            // Open Log Report - Báo cáo nhật ký mở khóa
            {
                ESP_LOGI(TAG, "LOCK: ========== OPEN LOG REPORT (0x84) RECEIVED ==========");
                ESP_LOGI(TAG, "LOCK: Raw data length: %d bytes", data_len);
                
                if (data_len > 0) {
                    ESP_LOGI(TAG, "LOCK: Raw open log data from lock (first 64 bytes):");
                    esp_log_buffer_hex("LOCK", data, data_len > 64 ? 64 : data_len);
                }
                
                if (data_len < 1) {
                    ESP_LOGE(TAG, "LOCK: Open Log Report data too short: %d", data_len);
                    break;
                }
                
                uint8_t log_count = data[0];
                ESP_LOGI(TAG, "LOCK: ========== Open Log Report - Log count: %d ==========", log_count);
                
                if (log_count == 0) {
                    ESP_LOGI(TAG, "LOCK: No logs to report");
                    break;
                }
                
                // Mỗi log entry: Log ID (4) + Key ID (2) + Key Type (1) + Timestamp (4) = 11 bytes
                uint16_t min_expected_size = 1 + (11 * log_count);
                if (data_len < min_expected_size) {
                    ESP_LOGE(TAG, "LOCK: Open Log Report data too short: expected at least %d, got %d", min_expected_size, data_len);
                    break;
                }
                
                // Get MAC address
                uint8_t lock_mac[6] = {0};
                if (!BLE_LockClient_getConnectedMac(lock_mac)) {
                    ESP_LOGE(TAG, "LOCK: Could not get MAC address for open log report");
                    break;
                }
                
                char mac_str[13] = {0};
                sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                        lock_mac[0], lock_mac[1], lock_mac[2],
                        lock_mac[3], lock_mac[4], lock_mac[5]);
                
                // Get battery level (default 100 if not available)
                uint8_t battery = 100;
                
                // Get current timestamp
                time_t now;
                time(&now);
                uint64_t timestamp_ms = (uint64_t)now * 1000;
                
                char *logs_json = (char *)malloc(2048);
                if (logs_json == NULL) {
                    ESP_LOGE(TAG, "LOCK: Failed to allocate memory for logs JSON");
                    break;
                }
                
                strcpy(logs_json, "[");
                
                uint16_t pos = 1; // Skip log_count byte
                bool first_log = true;
                bool has_unlock_event = false; // Flag để biết có event unlock không
                
                for (uint8_t i = 0; i < log_count && pos < data_len; i++) {
                    ESP_LOGI(TAG, "LOCK: --- Parsing Log Entry %d/%d (pos=%d) ---", i+1, log_count, pos);
                    
                    // Parse log entry: Log ID (4) + Key ID (2) + Key Type (1) + Timestamp (4) = 11 bytes
                    if (pos + 11 > data_len) {
                        ESP_LOGE(TAG, "LOCK: Not enough data for log %d (need 11 bytes, have %d)", i+1, data_len - pos);
                        break;
                    }
                    
                    uint32_t log_id = (data[pos] << 24) | (data[pos+1] << 16) | (data[pos+2] << 8) | data[pos+3];
                    ESP_LOGI(TAG, "LOCK:   Log ID bytes [%02X %02X %02X %02X] = %" PRIu32 " (0x%08" PRIx32 ")",
                            data[pos], data[pos+1], data[pos+2], data[pos+3], log_id, log_id);
                    pos += 4;
                    
                    uint16_t key_id = (data[pos] << 8) | data[pos+1];
                    ESP_LOGI(TAG, "LOCK:   Key ID bytes [%02X %02X] = %" PRIu16 " (0x%04X)",
                            data[pos], data[pos+1], key_id, key_id);
                    pos += 2;
                    
                    uint8_t key_type = data[pos++];
                    ESP_LOGI(TAG, "LOCK:   Key Type byte [%02X] = %d", data[pos-1], key_type);
                    
                    uint32_t device_timestamp = (data[pos] << 24) | (data[pos+1] << 16) | (data[pos+2] << 8) | data[pos+3];
                    ESP_LOGI(TAG, "LOCK:   Device Timestamp bytes [%02X %02X %02X %02X] = %" PRIu32 " (0x%08" PRIx32 ")",
                            data[pos], data[pos+1], data[pos+2], data[pos+3], device_timestamp, device_timestamp);
                    pos += 4;
                    
                    // Convert device timestamp to Unix timestamp
                    uint32_t unix_timestamp = BLE_LockClient_restoreTimestamp(device_timestamp);
                    uint64_t log_timestamp_ms = (uint64_t)unix_timestamp * 1000;
                    ESP_LOGI(TAG, "LOCK:   Converted: Device=%" PRIu32 " → Unix=%" PRIu32 " → Timestamp_ms=%" PRIu64,
                            device_timestamp, unix_timestamp, log_timestamp_ms);
                    
                    // Build log entry JSON
                    char temp_log[256];
                    if (!first_log) {
                        strcat(logs_json, ",");
                    }
                    first_log = false;
                    
                    // Format JSON: {"logId":X,"keyId":X,"keyType":X,"timestamp":X}
                    snprintf(temp_log, sizeof(temp_log),
                            "{\"logId\":%" PRIu32 ",\"keyId\":%" PRIu16 ",\"keyType\":%d,\"timestamp\":%" PRIu64 "}",
                            log_id, key_id, key_type, log_timestamp_ms);
                    
                    // Check if we have enough space
                    if (strlen(logs_json) + strlen(temp_log) + 1 < 2048) {
                        strcat(logs_json, temp_log);
                    } else {
                        ESP_LOGE(TAG, "LOCK: Logs JSON buffer too small");
                        break;
                    }
                    
                    ESP_LOGI(TAG, "LOCK: Log %d - ID=%" PRIu32 ", KeyID=%" PRIu16 ", KeyType=%d, Timestamp=%" PRIu64,
                            i+1, log_id, key_id, key_type, log_timestamp_ms);
                    
                    // Đánh dấu có unlock event (log này cho biết khóa đã mở)
                    has_unlock_event = true;
                }
                
                strcat(logs_json, "]");
                
                ESP_LOGI(TAG, "LOCK: ========== Generated JSON for open logs ==========");
                ESP_LOGI(TAG, "LOCK: JSON length: %d bytes", strlen(logs_json));
                ESP_LOGI(TAG, "LOCK: JSON content: %s", logs_json);
                ESP_LOGI(TAG, "LOCK: MAC: %s, Battery: %d%%, Timestamp: %" PRIu64, mac_str, battery, timestamp_ms);
                
                // Publish open logs
                ESP_LOGI(TAG, "LOCK: ========== Publishing open logs to MQTT... ==========");
                MQTT_PublishLockOpenLogs(mac_str, battery, timestamp_ms, logs_json);
                ESP_LOGI(TAG, "LOCK: ========== Published open log report with %d logs ==========", log_count);
                
                // Nếu có unlock event, publish "unlock" status
                // Đây là event tự động từ khóa khi có sự kiện mở khóa
                if (has_unlock_event) {
                    // Sử dụng timestamp từ log đầu tiên (hoặc current time)
                    // Lấy timestamp từ log đầu tiên nếu có
                    uint64_t unlock_timestamp_ms = timestamp_ms;
                    if (log_count > 0 && data_len >= 12) {
                        // Parse timestamp từ log đầu tiên (pos = 1 + 4 + 2 + 1 = 8, timestamp ở pos 8-11)
                        uint32_t first_log_timestamp = (data[8] << 24) | (data[9] << 16) | (data[10] << 8) | data[11];
                        uint32_t first_log_unix = BLE_LockClient_restoreTimestamp(first_log_timestamp);
                        unlock_timestamp_ms = (uint64_t)first_log_unix * 1000;
                    }
                    
                    MQTT_PublishLockStatus("unlock", mac_str, unlock_timestamp_ms);
                    ESP_LOGI(TAG, "LOCK: Published unlock status from open log report, MAC=%s, timestamp=%" PRIu64, 
                            mac_str, unlock_timestamp_ms);
                }
                
                // Free allocated memory
                free(logs_json);
            }
            break;
            
        case 0x85:
            // Alarm Report - Báo cáo cảnh báo
            {
                ESP_LOGI(TAG, "LOCK: ========== ALARM REPORT (0x85) RECEIVED ==========");
                ESP_LOGI(TAG, "LOCK: Raw data length: %d bytes", data_len);
                
                if (data_len > 0) {
                    ESP_LOGI(TAG, "LOCK: Raw alarm data from lock (first 64 bytes):");
                    esp_log_buffer_hex("LOCK", data, data_len > 64 ? 64 : data_len);
                }
                
                if (data_len < 1) {
                    ESP_LOGE(TAG, "LOCK: Alarm Report data too short: %d", data_len);
                    break;
                }
                
                uint8_t alarm_count = data[0];
                ESP_LOGI(TAG, "LOCK: ========== Alarm Report - Alarm count: %d ==========", alarm_count);
                
                if (alarm_count == 0) {
                    ESP_LOGI(TAG, "LOCK: No alarms to report");
                    break;
                }
                uint16_t min_expected_size = 1 + (9 * alarm_count);
                if (data_len < min_expected_size) {
                    ESP_LOGE(TAG, "LOCK: Alarm Report data too short: expected at least %d, got %d", min_expected_size, data_len);
                    break;
                }
                
                // Get MAC address
                uint8_t lock_mac[6] = {0};
                if (!BLE_LockClient_getConnectedMac(lock_mac)) {
                    ESP_LOGE(TAG, "LOCK: Could not get MAC address for alarm report");
                    break;
                }
                
                char mac_str[13] = {0};
                sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                        lock_mac[0], lock_mac[1], lock_mac[2],
                        lock_mac[3], lock_mac[4], lock_mac[5]);
                
                // Get battery level (default 100 if not available)
                uint8_t battery = 100;
                
                // Get current timestamp
                time_t now;
                time(&now);
                uint64_t timestamp_ms = (uint64_t)now * 1000;
                
                char *alarms_json = (char *)malloc(2048);
                if (alarms_json == NULL) {
                    ESP_LOGE(TAG, "LOCK: Failed to allocate memory for alarms JSON");
                    break;
                }
                
                strcpy(alarms_json, "[");
                
                uint16_t pos = 1; // Skip alarm_count byte
                bool first_alarm = true;
                
                for (uint8_t i = 0; i < alarm_count && pos < data_len; i++) {
                    ESP_LOGI(TAG, "LOCK: --- Parsing Alarm Entry %d/%d (pos=%d) ---", i+1, alarm_count, pos);
                    
                    // Parse alarm entry: Alarm ID (4) + Alarm Type (1) + [Key ID (2) + Key Type (1)] + Timestamp (4)
                    if (pos + 9 > data_len) {
                        ESP_LOGE(TAG, "LOCK: Not enough data for alarm %d (need 9 bytes, have %d)", i+1, data_len - pos);
                        break;
                    }
                    
                    uint32_t alarm_id = (data[pos] << 24) | (data[pos+1] << 16) | (data[pos+2] << 8) | data[pos+3];
                    ESP_LOGI(TAG, "LOCK:   Alarm ID bytes [%02X %02X %02X %02X] = %" PRIu32 " (0x%08" PRIx32 ")",
                            data[pos], data[pos+1], data[pos+2], data[pos+3], alarm_id, alarm_id);
                    pos += 4;
                    
                    uint8_t alarm_type = data[pos++];
                    ESP_LOGI(TAG, "LOCK:   Alarm Type byte [%02X] = %d", data[pos-1], alarm_type);
                    
                    // Key ID and Key Type are optional - check if we have enough data
                    uint32_t key_id = 0;
                    uint8_t key_type = 0;
                    bool has_key_info = false;
                    
                    if (pos + 3 <= data_len) {
                        if (pos + 7 <= data_len) {
                            uint16_t key_id_short = (data[pos] << 8) | data[pos+1];
                            pos += 2;
                            key_id = key_id_short;
                            key_type = data[pos++];
                            has_key_info = true;
                            ESP_LOGI(TAG, "LOCK:   Key ID bytes [%02X %02X] = %" PRIu32 " (0x%04X)",
                                    data[pos-3], data[pos-2], key_id, key_id_short);
                            ESP_LOGI(TAG, "LOCK:   Key Type byte [%02X] = %d", data[pos-1], key_type);
                        }
                    }
                    if (pos + 4 > data_len) {
                        ESP_LOGE(TAG, "LOCK: Not enough data for alarm %d timestamp", i+1);
                        break;
                    }
                    
                    uint32_t device_timestamp = (data[pos] << 24) | (data[pos+1] << 16) | (data[pos+2] << 8) | data[pos+3];
                    ESP_LOGI(TAG, "LOCK:   Device Timestamp bytes [%02X %02X %02X %02X] = %" PRIu32 " (0x%08" PRIx32 ")",
                            data[pos], data[pos+1], data[pos+2], data[pos+3], device_timestamp, device_timestamp);
                    pos += 4;
                    
                    // Convert device timestamp to Unix timestamp
                    uint32_t unix_timestamp = BLE_LockClient_restoreTimestamp(device_timestamp);
                    uint64_t alarm_timestamp_ms = (uint64_t)unix_timestamp * 1000;
                    ESP_LOGI(TAG, "LOCK:   Converted: Device=%" PRIu32 " → Unix=%" PRIu32 " → Timestamp_ms=%" PRIu64,
                            device_timestamp, unix_timestamp, alarm_timestamp_ms);
                    
                    // Build alarm entry JSON
                    char temp_alarm[256];
                    if (!first_alarm) {
                        strcat(alarms_json, ",");
                    }
                    first_alarm = false;
                    
                    if (has_key_info) {
                        snprintf(temp_alarm, sizeof(temp_alarm),
                                "{\"alarmId\":%" PRIu32 ",\"alarmType\":%d,\"keyId\":%" PRIu32 ",\"keyType\":%d,\"timestamp\":%" PRIu64 "}",
                                alarm_id, alarm_type, key_id, key_type, alarm_timestamp_ms);
                    } else {
                        snprintf(temp_alarm, sizeof(temp_alarm),
                                "{\"alarmId\":%" PRIu32 ",\"alarmType\":%d,\"timestamp\":%" PRIu64 "}",
                                alarm_id, alarm_type, alarm_timestamp_ms);
                    }
                    
                    // Check if we have enough space
                    if (strlen(alarms_json) + strlen(temp_alarm) + 1 < 2048) {
                        strcat(alarms_json, temp_alarm);
                    } else {
                        ESP_LOGE(TAG, "LOCK: Alarms JSON buffer too small");
                        break;
                    }
                    
                    ESP_LOGI(TAG, "LOCK: Alarm %d - ID=%" PRIu32 ", Type=%d, KeyID=%" PRIu32 ", KeyType=%d, Timestamp=%" PRIu64,
                            i+1, alarm_id, alarm_type, key_id, key_type, alarm_timestamp_ms);
                }
                
                strcat(alarms_json, "]");
                
                ESP_LOGI(TAG, "LOCK: ========== Generated JSON for alarms ==========");
                ESP_LOGI(TAG, "LOCK: JSON length: %d bytes", strlen(alarms_json));
                ESP_LOGI(TAG, "LOCK: JSON content: %s", alarms_json);
                ESP_LOGI(TAG, "LOCK: MAC: %s, Battery: %d%%, Timestamp: %" PRIu64, mac_str, battery, timestamp_ms);
                
                // Publish alarms (similar to open logs, but for alarms)
                ESP_LOGI(TAG, "LOCK: ========== Publishing alarms to MQTT... ==========");
                MQTT_PublishLockAlarms(mac_str, battery, timestamp_ms, alarms_json);
                ESP_LOGI(TAG, "LOCK: ========== Published alarm report with %d alarms ==========", alarm_count);
                
                // Free allocated memory
                free(alarms_json);
            }
            break;
            
        case 0x93:
            if (data_len >= 5) {
                uint8_t result_code = data[4];
                if (result_code == 0) {
                    ESP_LOGI(TAG, "LOCK: ENROLL SUCCESS");
                } else {
                    ESP_LOGE(TAG, "LOCK: ENROLL FAILED (error %d)", result_code);
                }
            }
            break;
            
        default:
            // Chỉ log các command không phổ biến nếu có lỗi
            if (result != ERR_SUCCESS) {
                ESP_LOGW(TAG, "LOCK: CMD_0x%02X FAILED (error %d)", command, result);
            }
            break;
    }
}

static void lock_state_callback(ble_lock_state_t state)
{
    switch (state) {
        case BLE_LOCK_STATE_IDLE:
            ESP_LOGI(TAG, "Lock state: IDLE");
            lock_connected = false;
            lock_connecting = false;
            break;
        case BLE_LOCK_STATE_CONNECTING:
            ESP_LOGI(TAG, "Lock state: CONNECTING");
            lock_connecting = true;
            break;
        case BLE_LOCK_STATE_CONNECTED:
            ESP_LOGI(TAG, "Lock state: CONNECTED");
            lock_connected = true;
            lock_connecting = false;
            break;
        case BLE_LOCK_STATE_DISCONNECTED: {
            ESP_LOGI(TAG, "Lock state: DISCONNECTED");
            lock_connected = false;
            lock_connecting = false;
            unlock_command_sent = false;  // Reset flag để có thể gửi lại khi connect mới
            uint8_t lock_mac[6] = {0};
            bool has_mac = false;
            
            // First try: Get from last_connected_lock_mac (saved when connected)
            if (last_connected_lock_mac[0] != 0 || last_connected_lock_mac[1] != 0 || 
                last_connected_lock_mac[2] != 0 || last_connected_lock_mac[3] != 0 ||
                last_connected_lock_mac[4] != 0 || last_connected_lock_mac[5] != 0) {
                memcpy(lock_mac, last_connected_lock_mac, 6);
                has_mac = true;
                ESP_LOGI(TAG, "LOCK: Using saved MAC from last connection for disconnect publish");
            } else if (PROTO_getPendingLockMac(lock_mac)) {
                // Second try: Get from pending_lock_command
                has_mac = true;
                ESP_LOGI(TAG, "LOCK: Using MAC from pending_lock_command for disconnect publish");
            } else {
                // Third try: Try to get from BLE client (might still have MAC stored)
                if (BLE_LockClient_getConnectedMac(lock_mac)) {
                    has_mac = true;
                    ESP_LOGI(TAG, "LOCK: Using MAC from BLE client for disconnect publish");
                }
            }
            
            if (has_mac) {
                char mac_str[13] = {0};
                sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                        lock_mac[0], lock_mac[1], lock_mac[2],
                        lock_mac[3], lock_mac[4], lock_mac[5]);
                MQTT_PublishLockConnection(mac_str, false);
                ESP_LOGI(TAG, "LOCK: Published disconnection status: connected=0, MAC=%s", mac_str);
                memset(last_connected_lock_mac, 0, 6);
            } else {
                ESP_LOGW(TAG, "LOCK: Could not get MAC address for publishing disconnection status");
            }
            break;
        }
        case BLE_LOCK_STATE_ERROR: {
            ESP_LOGE(TAG, "Lock state: ERROR");
            lock_connected = false;
            lock_connecting = false;
            
            // Publish connection error status
            uint8_t lock_mac[6] = {0};
            bool has_mac = false;
            
            // First try: Get from last_connected_lock_mac (saved when connected)
            if (last_connected_lock_mac[0] != 0 || last_connected_lock_mac[1] != 0 || 
                last_connected_lock_mac[2] != 0 || last_connected_lock_mac[3] != 0 ||
                last_connected_lock_mac[4] != 0 || last_connected_lock_mac[5] != 0) {
                memcpy(lock_mac, last_connected_lock_mac, 6);
                has_mac = true;
                ESP_LOGI(TAG, "LOCK: Using saved MAC from last connection for error publish");
            } 
            // Second try: Get from pending_lock_command
            if (!has_mac && PROTO_getPendingLockMac(lock_mac)) {
                has_mac = true;
                ESP_LOGI(TAG, "LOCK: Using MAC from pending_lock_command for error publish");
            }
            
            if (has_mac) {
                char mac_str[13] = {0};
                sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                        lock_mac[0], lock_mac[1], lock_mac[2],
                        lock_mac[3], lock_mac[4], lock_mac[5]);
                MQTT_PublishLockConnection(mac_str, false);
                ESP_LOGI(TAG, "LOCK: Published connection error status: connected=0, MAC=%s", mac_str);
                
                // Clear saved MAC after publishing
                memset(last_connected_lock_mac, 0, 6);
            } else {
                ESP_LOGW(TAG, "LOCK: Could not get MAC address for publishing connection error status");
            }
            break;
        }
    }
}

/*******************************************************************************
 * Public Functions
 ******************************************************************************/
void BLE_LockControl_init(void)
{
    BLE_LockClient_setConnectCallback(lock_connect_callback);
    BLE_LockClient_setResponseCallback(lock_response_callback);
    BLE_LockClient_setStateCallback(lock_state_callback);
    ESP_LOGI(TAG, "BLE Lock Control callbacks initialized");
}

bool BLE_LockControl_isConnected(void)
{
    return lock_connected;
}

bool BLE_LockControl_isConnecting(void)
{
    return lock_connecting;
}

