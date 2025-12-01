/**
 ******************************************************************************
 * @file    SRT_SW_main.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Global.h"
#include "esp_timer.h"
#include "Gateway_config.h"
#include "Wifi_handler.h"
#include "HttpHandler.h"
#include "MqttHandler.h"
#include "HTG_Utility.h"
#include "OutputControl.h"
#include "BLE_handler.h"
#include "DateTime.h"
#include "BLE_lock_client.h"
#include "WatchDog.h"
#include "OTA_http.h"
#include "FlashHandler.h"
#include "BLD_mcuTouch.h"
#include "UartTouch.h"
#include "myCronJob.h"
#include "timeCheck.h"
#include "wifi_repeater.h"
#include "SMT_Protocol.h"
#include "BLE_Mesh_handler.h"
#include "BLE_Mesh_flash.h"
#include <esp_system.h>
#include <inttypes.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "cJSON.h"
#include "et6034a.h"
#include "tsm12.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Main App"

#ifndef DISABLE_LOG_ALL
#define MAIN_LOG_INFO_ON
#endif

#ifdef MAIN_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_debug(format, ...) ESP_LOGD(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#define log_debug(format, ...)
#endif

#define INFO_RAM_DEFAULT (MALLOC_CAP_DEFAULT)
#define INFO_RAM_INTERNAL (MALLOC_CAP_8BIT | MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)
#define INFO_RAM_EXTERNAL (MALLOC_CAP_SPIRAM)

#define TIME_TASK_DELAY 200
// IR feature removed
// #define TIME_OUT_IR_SEND 2000
#define TIME_UPDATE_INFO_NORMAL_NODE 2000
#define TIME_WIFI_WAKE_UP 120000
#define TIME_OUT_PROGRESS_PROVISIONING 25000
#define TIME_UNLOCK_CONNECT_MULTI 200
#define TIME_OUT_MOBILE_JOIN_MESH 180000
#define TIME_REPORT_LIST_NODE 600000 /* 10 phút */
#define TIME_REMOVE_STALE_NODE (30*60*1000) /* 30 phút */

// #define AUTO_HARD_RESET_ON_BOOT
// #define AUTO_HARD_RESET_DELAY_SEC 60  // Delay in seconds before auto hard reset (time to onboard)

// BLE Scanning configuration
#define ENABLE_BLE_SCANNING 0 
#define BLE_SCAN_INTERVAL_SEC 300  // Scan every 300 seconds (5 minutes)
#define BLE_SCAN_DURATION_SEC 5  // Each scan lasts 5 seconds

#define FILTER_BY_MAC 1  // Set to 1 to only show target MAC, 0 to show all locks
#define DEBUG_SCAN_ALL_DEVICES 0  // Set to 1 to log all BLE devices (for debugging), 0 to only show locks
#define FILTER_BY_NAME_PATTERN 1  // Set to 1 to filter by name pattern "TWJZ" + MAC, 0 to disable

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool isWifiCofg;
extern bool isHardReset;
extern bool needSendFirmVerMqtt; 
extern bool g_isMqttConnected;
extern bool g_newInfoWifiPass;
extern bool checkStateOtaEsp;
extern bool endProcessBuffer;
extern bool state_bleWifi;
extern bool check_userId;
extern bool checkApConnect;
extern bool stateSmartRepeater;
extern bool bleMesh_wifiWakeUp;
extern bool progress_provisioning;
extern bool lock_connect_multi;
extern bool s_mobile_join_mesh;
extern uint8_t connect_count;
extern uint8_t otaPhase;
static uint16_t ra_mcu_firm = 0; // Stub variable - Voice feature removed
extern uint16_t msp_mcu_firm;
extern struct tm timeLocal;
extern info_repeater_t info_repeater;
extern confirmEndOta confirmEndOta_t;
extern ble_mesh_info_provision info_provision;
extern info_gateway_node gateway_node;
extern info_normal_node normal_node;
extern ble_mesh_info_active info_active;

bool begin_active_device = false, end_active_device = false;
bool needCheckVersionEspOta = true;
bool getInfoWifiMobileToEsp = false;
bool time_waitConnect = false;
bool needUpdateAllSettingLocal = true;
bool checkUpdateInfoNormalNode = false;
bool needSendStatusWifiWakeUp = true;
char g_product_Id[PRODUCT_ID_LEN] = "MCTC3001";
char g_password[PASSWORD_LEN] = PASSWORD_PRODUCT;
uint8_t g_macDevice[LEN_MAC];
uint8_t timeoutCnt = 0;
uint8_t stateReportNodeAlive = 0;
uint8_t count_proxy = 0;
uint16_t count_timeResetNodeGateway = 0;
uint32_t g_user_ID = 0;
uint32_t timeCheckNodeAlive = 0; 
uint32_t timeUpdateInfoNormalNode = 0;
uint32_t timeCheckGatewayAlive = 0; 
uint32_t timeCheckWifiWakeUp = 0; 
uint32_t timeProgressProvisioning = 0;
uint32_t timeUnlockConnectMulti = 0;
uint32_t timeOutMobileJoinMesh = 0;
uint32_t timeReportListNode = 0;
time_t time_now;
// Alive Mesh periodic sender (Node side)
uint32_t timeSendAliveMesh = 0;
uint32_t intervalSendAliveMesh = 0;

// BLE Lock Client state
static bool lock_connecting = false;
static bool lock_connected = false;
static bool unlock_command_sent = false;  // Flag để đảm bảo chỉ gửi unlock command một lần
static uint8_t last_connected_lock_mac[6] = {0};  // Lưu MAC của lock đã kết nối để publish khi disconnect

/*******************************************************************************
 * BLE Lock Client Task Functions
 ******************************************************************************/
// Task để gửi unlock command sau khi có session_key
static void send_unlock_command_task(void *pvParameters)
{
    vTaskDelay(2000 / portTICK_PERIOD_MS);
    if (BLE_LockClient_getState() != BLE_LOCK_STATE_CONNECTED) {
        log_error("Lock not connected, cannot send unlock command");
        vTaskDelete(NULL);
        return;
    }
    
    log_info("Sending unlock command (0x06) - will use session_key for encryption...");
    esp_err_t ret = BLE_LockClient_cmdUnlock();
    if (ret != ESP_OK) {
        log_error("Failed to send unlock command: %s", esp_err_to_name(ret));
    } else {
        log_info("Unlock command (0x06) sent successfully, waiting for response...");
        
        // Đợi response (theo tài liệu, lệnh 0x06 có phản hồi)
        // Timeout 10 giây để đảm bảo không miss response
        vTaskDelay(10000 / portTICK_PERIOD_MS);
        log_info("Unlock command: Process completed");
    }
    
    // Task tự xóa sau khi hoàn thành
    vTaskDelete(NULL);
}

// Task để gửi lệnh add key (tạo mật khẩu) sau khi có session_key
static void send_add_key_command_task(void *pvParameters)
{
    vTaskDelay(3000 / portTICK_PERIOD_MS);
    
    // Kiểm tra xem đã kết nối chưa
    if (BLE_LockClient_getState() != BLE_LOCK_STATE_CONNECTED) {
        log_error("Lock not connected, cannot send add key command");
        vTaskDelete(NULL);
        return;
    }
    
    uint32_t key_id = 0x80000000 | (esp_random() & 0x7FFFFFFF);  // Key ID random lớn (bit 31 = 1)
    uint8_t key_permission = KEY_PERM_ADMIN;  // 0=Admin
    uint8_t enable_status = 1;  // 1=Enabled
    uint8_t duress_flag = 0;  // 0=normal
    uint32_t valid_from = 0;  // 0 = không giới hạn (mật khẩu thường)
    uint32_t valid_to = 0;  // 0 = không giới hạn (mật khẩu thường)
    const char *password = "111212";  // Mật khẩu 6 chữ số
    uint8_t password_len = 6;
    
    log_info("Sending add password command (0x0D) - same as app - will use session_key for encryption...");
    log_info("Password: %s, KeyID: 0x%08" PRIx32, password, key_id);
    
    // Dùng CMD 0x0D (CMD_ADD_PASSWORD) giống app thay vì CMD 0x1E
    esp_err_t ret = BLE_LockClient_cmdAddPassword(
        key_id, key_permission, enable_status, duress_flag,
        valid_from, valid_to, password, password_len
    );
    
    if (ret != ESP_OK) {
        log_error("Failed to send add key command: %s", esp_err_to_name(ret));
    } else {
        log_info("Add password command (0x0D) sent successfully, waiting for response...");
        vTaskDelay(10000 / portTICK_PERIOD_MS);
        log_info("Add key command: Process completed");
    }
    vTaskDelete(NULL);
}


// Task để gửi lệnh thêm khóa cục bộ (thẻ/vân tay) - CMD 0x0E
static void send_add_local_key_task(void *pvParameters)
{
    vTaskDelay(2000 / portTICK_PERIOD_MS); 
    
    // Kiểm tra connection
    if (BLE_LockClient_getState() != BLE_LOCK_STATE_CONNECTED) {
        log_error("Cannot send add local key: not connected");
        vTaskDelete(NULL);
        return;
    }
    
    uint32_t key_id = 0x80000000 | (esp_random() & 0x7FFFFFFF);  // Key ID random lớn (bit 31 = 1)
    uint8_t key_permission = KEY_PERM_ADMIN;  // 0=Admin
    uint8_t enable_status = 1;  // 1=Enabled
    uint8_t duress_flag = 0;  // 0=normal
    uint32_t valid_from = 0;
    uint32_t valid_to = 0;
    uint8_t key_type = KEY_TYPE_CARD;  // 2 = Card (thử với Card nếu Fingerprint không được hỗ trợ)
    
    log_info("Sending add local key command (0x0E) - Add Local Key:");
    log_info("  KeyID: 0x%08" PRIx32, key_id);
    log_info("  KeyType: %d (2=Card, 3=Fingerprint)", key_type);
    log_info("  Permission: %d (0=Admin, 1=User)", key_permission);
    log_info("  EnableStatus: %d (0=Disabled, 1=Enabled)", enable_status);
    log_info("  ValidFrom: 0 (unlimited), ValidTo: 0 (unlimited)");
    log_info("  Note: After this command, lock will send notify CMD 0x8F (progress) and 0x93 (result)");
    
    esp_err_t ret = BLE_LockClient_cmdAddLocalKey(
        key_id, key_permission, enable_status, duress_flag,
        valid_from, valid_to, key_type
    );
    
    if (ret != ESP_OK) {
        log_error("Failed to send add local key command: %s", esp_err_to_name(ret));
    } else {
        log_info("Add local key command (0x0E) sent successfully");
        log_info("Waiting for enroll progress (CMD 0x8F) and result (CMD 0x93)...");
        vTaskDelay(30000 / portTICK_PERIOD_MS);  // 30 giây để enroll vân tay
    }
    vTaskDelete(NULL);
}

// Task để gửi lệnh thiết lập âm lượng và ngôn ngữ
static void send_set_volume_lang_task(void *pvParameters)
{
    // Đợi một chút để đảm bảo connection ổn định
    vTaskDelay(500 / portTICK_PERIOD_MS);
    
    // Thiết lập âm lượng và ngôn ngữ
    // Volume: 0 = Tắt, 1 = Nhẹ, 2 = To
    // Language: 0 = Tiếng Trung, 1 = Tiếng Anh
    uint8_t volume = 2;    
    uint8_t language = 1;  
    
    log_info("Setting volume=%d (2=To), language=%d (1=English)", volume, language);
    esp_err_t ret = BLE_LockClient_cmdSetVolumeLang(volume, language);
    if (ret != ESP_OK) {
        log_error("Failed to set volume/lang: %s", esp_err_to_name(ret));
    } else {
        log_info("Volume/lang command (0x09) sent successfully");
        
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        
        log_info("Reading volume/lang settings to verify...");
        ret = BLE_LockClient_cmdReadVolume();
        if (ret != ESP_OK) {
            log_error("Failed to read volume/lang: %s", esp_err_to_name(ret));
        } else {
            log_info("Read volume/lang command sent, waiting for response...");
            vTaskDelay(3000 / portTICK_PERIOD_MS);
        }
    }
    vTaskDelete(NULL);
}

/*******************************************************************************
 * BLE Lock Client Callbacks
 ******************************************************************************/
static void lock_connect_callback(bool success, ble_lock_connect_response_t *response)
{
    lock_connecting = false;
    
    if (success && response != NULL) {
        lock_connected = true;
        log_info("*** LOCK CONNECTED SUCCESSFULLY! ***");
        log_info("    Device version: 0x%08" PRIx32, response->device_version);
        log_info("    Battery level: %d%%", response->battery_level);
        log_info("    Session key received - ready to send commands");
    } else {
        lock_connected = false;
        log_error("*** LOCK CONNECTION FAILED ***");
        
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
            log_info("LOCK: Published connection failure status: connected=0, MAC=%s", mac_str);
        } else {
            log_warning("LOCK: Could not get MAC address for publishing connection failure");
        }
    }
}

static void lock_response_callback(uint8_t command, uint8_t result, uint8_t *data, uint16_t data_len)
{
    // Log tất cả commands nhận được từ khóa để debug
    log_info("LOCK: ========== Received command 0x%02X from lock ==========", command);
    log_info("LOCK: Command: 0x%02X, Result: %d, Data length: %d bytes", command, result, data_len);
    
    if (data_len > 0) {
        log_info("LOCK: Command 0x%02X raw data (first 32 bytes):", command);
        esp_log_buffer_hex("LOCK", data, data_len > 32 ? 32 : data_len);
    }
    
    switch (command) {
        case CMD_CONNECT:
            if (result == ERR_SUCCESS || (result == 1 && data_len >= 21)) {
                log_info("LOCK: CMD_CONNECT SUCCESS - Session key received");
                
                // Publish connection status
                uint8_t lock_mac[6] = {0};
                if (BLE_LockClient_getConnectedMac(lock_mac)) {
                    char mac_str[13] = {0};
                    sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                            lock_mac[0], lock_mac[1], lock_mac[2],
                            lock_mac[3], lock_mac[4], lock_mac[5]);
                    MQTT_PublishLockConnection(mac_str, true);
                    log_info("LOCK: Published connection status: connected=1, MAC=%s", mac_str);
                } else {
                    log_warning("LOCK: Could not get MAC address for publishing connection status");
                }
                
                if (!unlock_command_sent) {
                    unlock_command_sent = true;
                    
                    // Check for pending lock command from MQTT control/config topics
                    // This will execute unlock/add_password/add_card commands immediately after CMD_CONNECT succeeds
                    // For activated locks: uses MAC + SECRET_KEY from MQTT, then sends unlock (0x06) right away
                    PROTO_executePendingLockCommand();
                        // Gửi lệnh thiết lập âm lượng và ngôn ngữ
                        // Tăng stack size lên 4096 để tránh stack overflow
                        // xTaskCreate(send_set_volume_lang_task, "send_volume_lang", 4096, NULL, 5, NULL);                   
                        // Gửi lệnh add key (tạo mật khẩu) sau khi nhận session_key từ CMD_CONNECT
                        // xTaskCreate(send_add_key_command_task, "send_add_key", 4096, NULL, 5, NULL);
                        // xTaskCreate(send_unlock_command_task, "send_unlock_key", 4096, NULL, 5, NULL);
                        // xTaskCreate(send_add_local_key_task, "send_add_local_key", 4096, NULL, 5, NULL);
            
                } else {
                    log_warning("    Commands already sent, skipping duplicate request");
                }
            } else {
                log_error("LOCK: CMD_CONNECT FAILED (error %d)", result);
                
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
                    log_info("LOCK: Published connection status: connected=0, MAC=%s", mac_str);
                } else {
                    log_warning("LOCK: Could not get MAC address for publishing connection failure");
                }
            }
            break;
            
        case CMD_ACTIVATE:
            if (result == ERR_SUCCESS) {
                log_info("LOCK: CMD_ACTIVATE SUCCESS - Device activated");
            } else {
                log_error("LOCK: CMD_ACTIVATE FAILED (error %d)", result);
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
                    log_info("LOCK: CMD_UNLOCK SUCCESS - Door unlocked, MAC=%s", mac_str);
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
                    log_error("LOCK: CMD_UNLOCK FAILED (error %d), MAC=%s", result, mac_str);
                } else {
                    log_error("LOCK: CMD_UNLOCK FAILED (error %d)", result);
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
                    log_info("LOCK: CMD_ADD_PASSWORD SUCCESS - KeyID=0x%08" PRIx32, key_id);
                    
                    if (has_mac && has_pending_info) {
                        // Publish success response
                        MQTT_PublishLockControlAddPass(mac_str, lock_name, key_id, password, 
                                                       KEY_PERM_ADMIN, true, valid_from, valid_to, true);
                        log_info("LOCK: Published ADD_PASS success (success=1) to lock_control topic");
                } else {
                        if (!has_mac) {
                            log_error("LOCK: Could not get MAC address for publishing");
                        }
                        if (!has_pending_info) {
                            log_error("LOCK: Could not get password info for publishing");
                    }
                }
            } else {
                    // FAILURE: Publish with success=0
                    log_error("LOCK: CMD_ADD_PASSWORD FAILED (error %d)", result);
                    
                    uint32_t key_id = pending_key_id;
                    
                    // Validate key_id - if it's invalid (0x7FFFFFFF or 0xFFFFFFFF), log warning
                    if (key_id == 0x7FFFFFFF || key_id == 0xFFFFFFFF || key_id == 0) {
                        log_warning("LOCK: Invalid key_id detected: 0x%08" PRIx32 " (%" PRIu32 "), this may indicate a parsing error", key_id, key_id);
                        log_warning("LOCK: pending_key_id from PROTO_getPendingPasswordInfo: 0x%08" PRIx32, pending_key_id);
                    }
                    
                    log_info("LOCK: Using key_id from pending command: 0x%08" PRIx32 " (%" PRIu32 ") for failure response", key_id, key_id);
                    
                    if (has_mac && has_pending_info) {
                        // Publish failure response
                        MQTT_PublishLockControlAddPass(mac_str, lock_name, key_id, password, 
                                                       KEY_PERM_ADMIN, false, valid_from, valid_to, false);
                        log_info("LOCK: Published ADD_PASS failure (success=0) to lock_control topic");
                } else {
                        if (!has_mac) {
                            log_error("LOCK: Could not get MAC address for publishing failure");
                        }
                        if (!has_pending_info) {
                            log_error("LOCK: Could not get password info for publishing failure");
                        }
                    }
                }
                
                // Clear pending command after publishing (both success and failure)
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
                log_info("LOCK: CMD_ADD_KEY SUCCESS - KeyID=0x%08" PRIx32, key_id);
                } else {
                log_error("LOCK: CMD_ADD_KEY FAILED (error %d)", result);
            }
            break;
            
        case CMD_ADD_LOCAL_KEY:
            if (result == ERR_SUCCESS) {
                log_info("LOCK: CMD_ADD_LOCAL_KEY SUCCESS - Enroll started");
            } else {
                log_error("LOCK: CMD_ADD_LOCAL_KEY FAILED (error %d)", result);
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
                    log_info("LOCK: CMD_DELETE_KEY SUCCESS - KeyID=0x%08" PRIx32, key_id);
                    
                    if (has_mac && has_pending_info) {
                        // Publish success response
                        MQTT_PublishLockControlDelPass(mac_str, lock_name, key_id, key_type, true);
                        log_info("LOCK: Published DEL_PASS success (success=1) to lock_control topic");
            } else {
                        if (!has_mac) {
                            log_error("LOCK: Could not get MAC address for publishing");
                        }
                        if (!has_pending_info) {
                            log_error("LOCK: Could not get delete password info for publishing");
                        }
                    }
                } else {
                    // FAILURE: Publish with success=0
                    log_error("LOCK: CMD_DELETE_KEY FAILED (error %d)", result);
                    
                    if (has_mac && has_pending_info) {
                        // Publish failure response
                        MQTT_PublishLockControlDelPass(mac_str, lock_name, key_id, key_type, false);
                        log_info("LOCK: Published DEL_PASS failure (success=0) to lock_control topic");
            } else {
                        if (!has_mac) {
                            log_error("LOCK: Could not get MAC address for publishing failure");
                        }
                        if (!has_pending_info) {
                            log_error("LOCK: Could not get delete password info for publishing failure");
                        }
                    }
                }
                
                // Clear pending command after publishing (both success and failure)
                if (has_pending_info) {
                    PROTO_clearPendingLockCommand();
                }
            }
            break;
            
        case 0x85:
            // Alarm Report - Báo cáo cảnh báo
            {
                log_info("LOCK: ========== ALARM REPORT (0x85) RECEIVED ==========");
                log_info("LOCK: Raw data length: %d bytes", data_len);
                
            if (data_len > 0) {
                    log_info("LOCK: Raw alarm data from lock (first 64 bytes):");
                    esp_log_buffer_hex("LOCK", data, data_len > 64 ? 64 : data_len);
                }
                
                if (data_len < 1) {
                    log_error("LOCK: Alarm Report data too short: %d", data_len);
            break;
                }
                
                uint8_t alarm_count = data[0];
                log_info("LOCK: ========== Alarm Report - Alarm count: %d ==========", alarm_count);
                
                if (alarm_count == 0) {
                    log_info("LOCK: No alarms to report");
                    break;
                }
                
                // Minimum size: 1 (alarm_count) + (Alarm ID 4 + Alarm Type 1 + Key ID 2 + Key Type 1 + Timestamp 4) * N
                // But Key ID and Key Type are optional, so minimum is: 1 + (4 + 1 + 4) * N = 1 + 9 * N
                uint16_t min_expected_size = 1 + (9 * alarm_count);
                if (data_len < min_expected_size) {
                    log_error("LOCK: Alarm Report data too short: expected at least %d, got %d", min_expected_size, data_len);
            break;
                }
                
                // Get MAC address
                uint8_t lock_mac[6] = {0};
                if (!BLE_LockClient_getConnectedMac(lock_mac)) {
                    log_error("LOCK: Could not get MAC address for alarm report");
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
                
                // Build JSON array for alarms (use heap allocation to avoid stack overflow)
                // Format: [{"alarmId":X,"alarmType":X,"keyId":X,"keyType":X,"timestamp":X},...]
                char *alarms_json = (char *)malloc(2048);
                if (alarms_json == NULL) {
                    log_error("LOCK: Failed to allocate memory for alarms JSON");
                    break;
                }
                
                strcpy(alarms_json, "[");
                
                uint16_t pos = 1; // Skip alarm_count byte
                bool first_alarm = true;
                
                for (uint8_t i = 0; i < alarm_count && pos < data_len; i++) {
                    log_info("LOCK: --- Parsing Alarm Entry %d/%d (pos=%d) ---", i+1, alarm_count, pos);
                    
                    // Parse alarm entry: Alarm ID (4) + Alarm Type (1) + [Key ID (2) + Key Type (1)] + Timestamp (4)
                    if (pos + 9 > data_len) {
                        log_error("LOCK: Not enough data for alarm %d (need 9 bytes, have %d)", i+1, data_len - pos);
            break;
                    }
                    
                    uint32_t alarm_id = (data[pos] << 24) | (data[pos+1] << 16) | (data[pos+2] << 8) | data[pos+3];
                    log_info("LOCK:   Alarm ID bytes [%02X %02X %02X %02X] = %" PRIu32 " (0x%08" PRIx32 ")",
                            data[pos], data[pos+1], data[pos+2], data[pos+3], alarm_id, alarm_id);
                    pos += 4;
                    
                    uint8_t alarm_type = data[pos++];
                    log_info("LOCK:   Alarm Type byte [%02X] = %d", data[pos-1], alarm_type);
                    
                    // Key ID and Key Type are optional - check if we have enough data
                    uint32_t key_id = 0;
                    uint8_t key_type = 0;
                    bool has_key_info = false;
                    
                    if (pos + 3 <= data_len) {
                        // We have at least Key ID (2) + Key Type (1), check if timestamp follows
                        // If we have 7 more bytes (2+1+4), assume key info is present
                        if (pos + 7 <= data_len) {
                            uint16_t key_id_short = (data[pos] << 8) | data[pos+1];
                            pos += 2;
                            key_id = key_id_short;
                            key_type = data[pos++];
                            has_key_info = true;
                            log_info("LOCK:   Key ID bytes [%02X %02X] = %" PRIu32 " (0x%04X)",
                                    data[pos-3], data[pos-2], key_id, key_id_short);
                            log_info("LOCK:   Key Type byte [%02X] = %d", data[pos-1], key_type);
                        }
                    }
                    
                    // Timestamp from device (4 bytes BE) - convert from device time to Unix timestamp
                    if (pos + 4 > data_len) {
                        log_error("LOCK: Not enough data for alarm %d timestamp", i+1);
            break;
                    }
                    
                    uint32_t device_timestamp = (data[pos] << 24) | (data[pos+1] << 16) | (data[pos+2] << 8) | data[pos+3];
                    log_info("LOCK:   Device Timestamp bytes [%02X %02X %02X %02X] = %" PRIu32 " (0x%08" PRIx32 ")",
                            data[pos], data[pos+1], data[pos+2], data[pos+3], device_timestamp, device_timestamp);
                    pos += 4;
                    
                    // Convert device timestamp to Unix timestamp
                    uint32_t unix_timestamp = BLE_LockClient_restoreTimestamp(device_timestamp);
                    uint64_t alarm_timestamp_ms = (uint64_t)unix_timestamp * 1000;
                    log_info("LOCK:   Converted: Device=%" PRIu32 " → Unix=%" PRIu32 " → Timestamp_ms=%" PRIu64,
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
                        log_error("LOCK: Alarms JSON buffer too small");
                        break;
                    }
                    
                    log_info("LOCK: Alarm %d - ID=%" PRIu32 ", Type=%d, KeyID=%" PRIu32 ", KeyType=%d, Timestamp=%" PRIu64,
                            i+1, alarm_id, alarm_type, key_id, key_type, alarm_timestamp_ms);
                }
                
                strcat(alarms_json, "]");
                
                log_info("LOCK: ========== Generated JSON for alarms ==========");
                log_info("LOCK: JSON length: %d bytes", strlen(alarms_json));
                log_info("LOCK: JSON content: %s", alarms_json);
                log_info("LOCK: MAC: %s, Battery: %d%%, Timestamp: %" PRIu64, mac_str, battery, timestamp_ms);
                
                // Publish alarms (similar to open logs, but for alarms)
                log_info("LOCK: ========== Publishing alarms to MQTT... ==========");
                MQTT_PublishLockAlarms(mac_str, battery, timestamp_ms, alarms_json);
                log_info("LOCK: ========== Published alarm report with %d alarms ==========", alarm_count);
                
                // Free allocated memory
                free(alarms_json);
            }
            break;
            
        case 0x93:
            if (data_len >= 5) {
                uint8_t result_code = data[4];
                if (result_code == 0) {
                    log_info("LOCK: ENROLL SUCCESS");
            } else {
                    log_error("LOCK: ENROLL FAILED (error %d)", result_code);
                }
            }
            break;
            
        default:
            // Chỉ log các command không phổ biến nếu có lỗi
            if (result != ERR_SUCCESS) {
                log_warning("LOCK: CMD_0x%02X FAILED (error %d)", command, result);
            }
            break;
    }
}

static void lock_state_callback(ble_lock_state_t state)
{
    switch (state) {
        case BLE_LOCK_STATE_IDLE:
            log_info("Lock state: IDLE");
            lock_connected = false;
            lock_connecting = false;
            break;
        case BLE_LOCK_STATE_CONNECTING:
            log_info("Lock state: CONNECTING");
            lock_connecting = true;
            break;
        case BLE_LOCK_STATE_CONNECTED:
            log_info("Lock state: CONNECTED");
            lock_connected = true;
            lock_connecting = false;
            break;
        case BLE_LOCK_STATE_DISCONNECTED: {
            log_info("Lock state: DISCONNECTED");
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
                log_info("LOCK: Using saved MAC from last connection for disconnect publish");
            } else if (PROTO_getPendingLockMac(lock_mac)) {
                // Second try: Get from pending_lock_command
                has_mac = true;
                log_info("LOCK: Using MAC from pending_lock_command for disconnect publish");
            } else {
                // Third try: Try to get from BLE client (might still have MAC stored)
                if (BLE_LockClient_getConnectedMac(lock_mac)) {
                    has_mac = true;
                    log_info("LOCK: Using MAC from BLE client for disconnect publish");
                }
            }
            
            if (has_mac) {
                char mac_str[13] = {0};
                sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                        lock_mac[0], lock_mac[1], lock_mac[2],
                        lock_mac[3], lock_mac[4], lock_mac[5]);
                MQTT_PublishLockConnection(mac_str, false);
                log_info("LOCK: Published disconnection status: connected=0, MAC=%s", mac_str);
                
                // Clear saved MAC after publishing
                memset(last_connected_lock_mac, 0, 6);
            } else {
                log_warning("LOCK: Could not get MAC address for publishing disconnection status");
            }
            break;
        }
        case BLE_LOCK_STATE_ERROR: {
            log_error("Lock state: ERROR");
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
                log_info("LOCK: Using saved MAC from last connection for error publish");
            } 
            // Second try: Get from pending_lock_command
            if (!has_mac && PROTO_getPendingLockMac(lock_mac)) {
                has_mac = true;
                log_info("LOCK: Using MAC from pending_lock_command for error publish");
            }
            
            if (has_mac) {
                char mac_str[13] = {0};
                sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
                        lock_mac[0], lock_mac[1], lock_mac[2],
                        lock_mac[3], lock_mac[4], lock_mac[5]);
                MQTT_PublishLockConnection(mac_str, false);
                log_info("LOCK: Published connection error status: connected=0, MAC=%s", mac_str);
                
                // Clear saved MAC after publishing
                memset(last_connected_lock_mac, 0, 6);
            } else {
                log_warning("LOCK: Could not get MAC address for publishing connection error status");
            }
            break;
        }
    }
}

/*******************************************************************************
 * BLE Lock Heartbeat Task
 ******************************************************************************/
static void lock_heartbeat_task(void *pvParameters)
{
    log_info("Lock heartbeat task started");
    
    while (1) {
        vTaskDelay(30000 / portTICK_PERIOD_MS); // 30 giây
        
        if (lock_connected && BLE_LockClient_getState() == BLE_LOCK_STATE_CONNECTED) {
            esp_err_t ret = BLE_LockClient_cmdHeartbeat();
            if (ret == ESP_OK) {
                log_debug("Heartbeat sent");
            } else {
                log_warning("Failed to send heartbeat: %s", esp_err_to_name(ret));
            }
        }
    }
}

/*******************************************************************************
 * BLE Scan Result Callback
 ******************************************************************************/
#if ENABLE_BLE_SCANNING
// Helper function to parse device name from advertising data
static void parse_device_name(esp_ble_gap_cb_param_t *scan_result, char *device_name, size_t name_size)
{
    device_name[0] = '\0';
    
    if (scan_result->scan_rst.adv_data_len > 0) {
        uint8_t *adv_data = scan_result->scan_rst.ble_adv;
        uint16_t adv_data_len = scan_result->scan_rst.adv_data_len;
        uint8_t *p = adv_data;
        uint8_t *end = adv_data + adv_data_len;
        
        while (p < end) {
            uint8_t len = *p++;
            if (len == 0 || p + len > end) break;
            
            uint8_t type = *p++;
            len--;
            
            // Type 0x08 = Shortened Local Name, 0x09 = Complete Local Name
            if ((type == 0x08 || type == 0x09) && len > 0) {
                uint8_t name_len = len < (name_size - 1) ? len : (name_size - 1);
                memcpy(device_name, p, name_len);
                device_name[name_len] = '\0';
                break;
            }
            
            p += len;
        }
    }
}

// Helper function to check if device name matches pattern "TWJZ" + MAC
static bool check_name_pattern_twjz_mac(const char *device_name, const uint8_t *mac)
{
    if (device_name == NULL || strlen(device_name) < 16) {
        return false;
    }
    
    // Check if name starts with "TWJZ"
    if (strncmp(device_name, "TWJZ", 4) != 0) {
        return false;
    }
    
    // Extract MAC from name (12 hex characters after "TWJZ")
    char mac_from_name[13] = {0};
    strncpy(mac_from_name, device_name + 4, 12);
    mac_from_name[12] = '\0';
    
    // Convert MAC from name to bytes
    uint8_t mac_bytes[6];
    for (int i = 0; i < 6; i++) {
        char hex_str[3] = {mac_from_name[i*2], mac_from_name[i*2+1], '\0'};
        mac_bytes[i] = (uint8_t)strtoul(hex_str, NULL, 16);
    }
    
    // Compare with actual MAC
    return (memcmp(mac_bytes, mac, 6) == 0);
}

static void app_bleScanResultHandler(esp_ble_gap_cb_param_t *scan_result)
{
    uint8_t *bda = scan_result->scan_rst.bda;
    int8_t rssi = scan_result->scan_rst.rssi;
    char device_name[33] = {0};
    
    // MAC filtering removed - MAC now comes from MQTT control/config topics
    // No need to filter by hard-coded MAC anymore
    // All BLE locks with service UUID 0xFFF0 will be processed
    
    // Parse device name
    parse_device_name(scan_result, device_name, sizeof(device_name));
    
#if DEBUG_SCAN_ALL_DEVICES
    // Log tất cả thiết bị BLE xung quanh với tên (chỉ khi debug mode)
    if (rssi > -100) {
        if (strlen(device_name) > 0) {
            log_info("BLE Device: MAC=%02X:%02X:%02X:%02X:%02X:%02X, RSSI=%d dBm, Name=\"%s\"",
                     bda[0], bda[1], bda[2], bda[3], bda[4], bda[5], rssi, device_name);
        } else {
            log_info("BLE Device: MAC=%02X:%02X:%02X:%02X:%02X:%02X, RSSI=%d dBm, Name=(none)",
                     bda[0], bda[1], bda[2], bda[3], bda[4], bda[5], rssi);
        }
    }
#endif

    // Đã filter ở trên, chỉ xử lý target MAC
    log_info("*** TARGET LOCK FOUND! ***");
    log_info(">>> BLE LOCK: MAC=%02X:%02X:%02X:%02X:%02X:%02X, RSSI=%d dBm",
             bda[0], bda[1], bda[2], bda[3], bda[4], bda[5], rssi);
    
    if (strlen(device_name) > 0) {
        log_info("    Name: %s", device_name);
        
#if FILTER_BY_NAME_PATTERN
        // Kiểm tra tên thiết bị có format "TWJZ" + MAC không
        if (strlen(device_name) >= 16 && check_name_pattern_twjz_mac(device_name, bda)) {
            log_info("    Name Pattern: Valid (TWJZ + MAC)");
            // Tính toán Default Key (chính là tên thiết bị)
            log_info("    Default Key: %s", device_name);
        } else {
            // Tính toán Default Key từ MAC
            char default_key[17] = "TWJZ";
            char mac_str[13];
            snprintf(mac_str, sizeof(mac_str), "%02X%02X%02X%02X%02X%02X",
                     bda[0], bda[1], bda[2], bda[3], bda[4], bda[5]);
            strcat(default_key, mac_str);
            log_info("    Default Key (calculated): %s", default_key);
        }
#endif
    } else {
        // Tính toán Default Key từ MAC nếu không có tên
        char default_key[17] = "TWJZ";
        char mac_str[13];
        snprintf(mac_str, sizeof(mac_str), "%02X%02X%02X%02X%02X%02X",
                 bda[0], bda[1], bda[2], bda[3], bda[4], bda[5]);
        strcat(default_key, mac_str);
        log_info("    Default Key: %s", default_key);
    }
    
    // Kiểm tra xem có service UUID 0xFFF0 không
    bool has_service_fff0 = false;
    if (scan_result->scan_rst.adv_data_len > 0) {
        has_service_fff0 = BLE_parseServiceUUID_FFF0(
            scan_result->scan_rst.ble_adv, 
            scan_result->scan_rst.adv_data_len
        );
    }
    
    if (has_service_fff0) {
        log_info("    Service UUID: 0xFFF0 (confirmed)");
    } else {
        log_info("    Service UUID: 0xFFF0 (not found in adv data, may need to connect)");
    }
    
    // Auto-connect removed - connection now only happens when receiving MQTT control/config topics
    // This handler is only for logging/discovery, not for automatic connection
    // Connection will be handled by lock_scan_result_handler() in SMT_Protocol.cpp when MQTT command received
}
#endif


/*******************************************************************************
 * BLE Scanning Task
 ******************************************************************************/
#if ENABLE_BLE_SCANNING
static void app_bleScanTask(void *arg)
{
    uint32_t lastScanTime = 0;
    bool firstScan = true;
    
    log_info("BLE Scanning Task started");
    
    // Đợi BLE khởi tạo xong - kiểm tra thực sự thay vì chỉ delay
    uint32_t waitStartTime = xTaskGetTickCount();
    const uint32_t maxWaitTime = 10000 / portTICK_PERIOD_MS;  // Tối đa 10 giây
    while (!BLE_isInitialized() && (xTaskGetTickCount() - waitStartTime < maxWaitTime)) {
        vTaskDelay(500 / portTICK_PERIOD_MS);  // Đợi 500ms mỗi lần
    }
    
    if (!BLE_isInitialized()) {
        log_error("BLE initialization timeout - scanning will not work");
        vTaskDelete(NULL);  // Xóa task nếu BLE không khởi tạo được
        return;
    }
    
    log_info("BLE is initialized, ready to start scanning");
    
    // Thiết lập callback xử lý kết quả quét
    BLE_setScanResultCallback(app_bleScanResultHandler);
    
    while (1)
    {
        // Chỉ quét khi không ở chế độ hard reset
        // Có thể điều chỉnh điều kiện này theo nhu cầu
        // Để test, tạm thời chỉ kiểm tra !isHardReset
        if (!isHardReset)
        {
            uint32_t currentTime = xTaskGetTickCount();
            uint32_t timeSinceLastScan = (currentTime - lastScanTime) / (1000 / portTICK_PERIOD_MS);
            
            // Quét định kỳ hoặc quét lần đầu
            if (firstScan || (lastScanTime > 0 && timeSinceLastScan >= BLE_SCAN_INTERVAL_SEC))
            {
                if (!BLE_isScanning())
                {
                    log_info("=== Starting BLE scan (duration: %u sec, next scan in: %u sec) ===", 
                             BLE_SCAN_DURATION_SEC, BLE_SCAN_INTERVAL_SEC);
                    log_info("BLE scanning for locks (MAC will be specified via MQTT control/config topics)");
                    BLE_startScanning(BLE_SCAN_DURATION_SEC);
                    lastScanTime = currentTime;
                    firstScan = false;
                }
                else
                {
                    // Log mỗi 10 giây để biết đang quét
                    static uint32_t last_log_time = 0;
                    if (currentTime - last_log_time > (10 * 1000 / portTICK_PERIOD_MS)) {
                        log_info("BLE scanning in progress...");
                        last_log_time = currentTime;
                    }
                }
            }
        }
        else
        {
            // Nếu đang hard reset, dừng scan nếu đang chạy
            if (BLE_isScanning())
            {
                log_info("Stopping BLE scan due to hard reset mode");
                BLE_stopScanning();
            }
        }
        
        // Đợi 1 giây trước khi kiểm tra lại
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}
#endif

/*******************************************************************************
 * Print Data Switch
 ******************************************************************************/
static void printResetReason()
{
    esp_reset_reason_t reset_reason = esp_reset_reason();
    log_error("Reset reason is: [%d->\"%s\"]\n", reset_reason, Reason_Reset_String(reset_reason));
    /**************************************************************************/
    // NO_MEAN                =  0,
    // POWERON_RESET          =  1,    /**<1, Vbat power on reset*/
    // SW_RESET               =  3,    /**<3, Software reset digital core*/
    // OWDT_RESET             =  4,    /**<4, Legacy watch dog reset digital core*/
    // DEEPSLEEP_RESET        =  5,    /**<3, Deep Sleep reset digital core*/
    // SDIO_RESET             =  6,    /**<6, Reset by SLC module, reset digital core*/
    // TG0WDT_SYS_RESET       =  7,    /**<7, Timer Group0 Watch dog reset digital core*/
    // TG1WDT_SYS_RESET       =  8,    /**<8, Timer Group1 Watch dog reset digital core*/
    // RTCWDT_SYS_RESET       =  9,    /**<9, RTC Watch dog Reset digital core*/
    // INTRUSION_RESET        = 10,    /**<10, Instrusion tested to reset CPU*/
    // TGWDT_CPU_RESET        = 11,    /**<11, Time Group reset CPU*/
    // SW_CPU_RESET           = 12,    /**<12, Software reset CPU*/
    // RTCWDT_CPU_RESET       = 13,    /**<13, RTC Watch dog Reset CPU*/
    // EXT_CPU_RESET          = 14,    /**<14, for APP CPU, reseted by PRO CPU*/
    // RTCWDT_BROWN_OUT_RESET = 15,    /**<15, Reset when the vdd voltage is not stable*/
    // RTCWDT_RTC_RESET       = 16     /**<16, RTC Watch dog reset digital core and rtc module*/
    /**************************************************************************/
}

static void printCommonMode()
{
    // tạm thời chưa xử lý
}

static void printCommonInfo()
{
    log_warning("Device_Name: \"%s\", Model_Number: [%d], Model_Name: \"%s\"\n", DEVICE_NAME, MODEL_VER_NUMBER, MODEL_NAME);
    log_warning("Serial_Number: \"%s\", Password: \"%s\", User_ID: [%lu]\n", g_product_Id, g_password, g_user_ID);
    log_warning("Version_String: \"%s\", Common_Ver: [%d], Firmware_Ver: [%d], Hardware_Ver: [%d]\n", VER_STRING, COMMON_VER, FIRM_VER, HARD_VER);

    wifi_config_t getDataCfgWifi;
    esp_wifi_get_config(WIFI_IF_STA, &getDataCfgWifi);
    log_warning("Info Wifi:\n\r Wifi_Name: \"%s\", Wifi_Password: \"%s\"\n", getDataCfgWifi.sta.ssid, getDataCfgWifi.sta.password);

    nvs_stats_t getNvsStatus;
    nvs_get_stats(NULL, &getNvsStatus);
    log_warning("Info Partition \"nvs\":\n\r Used_Entries = (%d), Free_Entries = (%d), All_Entries = (%d), Amount_Name_Space = (%d)\n", getNvsStatus.used_entries, getNvsStatus.free_entries, getNvsStatus.total_entries, getNvsStatus.namespace_count);
}

static void printDataSwitch()
{
    printResetReason();
    printCommonMode();
    printCommonInfo();
}

/*******************************************************************************
 * Application Sub Functions 
 ******************************************************************************/
static void app_processLedIndication()
{
    // Led Indication
    // IR and Voice features removed
    // if (isLearningIr || irSending) // led IR được set mức ưu tiên cao nhất
    // {
    //     // led được xử lý trong app_irFuntion
    // }
    // else if (startLedVoice) // led voice được set mức ưu tiên thứ 2
    if (false) // IR/Voice removed - placeholder
    {
        Out_ledVoiceFade();
    }
    else if (isHardReset) // led hard-reset được set mức ưu tiên thứ 3
    {
        Out_ledHardReset();
    }
    else if (info_repeater.checkFactoryDefault) // led factory được set mức ưu tiên thứ 4
    {
        Out_ledAddUser();
    }
    else if (isWifiCofg) // led cấu hình wifi được set mức ưu tiên thứ 5
    {
        Out_ledWaitConnect();
    }
    else if (info_active.checkBleMesh) // led status ble mesh được set mức ưu tiên thứ 6
    {
        if (BLE_Mesh_checkNodeProvisioned() == true)
        {
            if (s_proxy_conect_direct)
            {
                Out_setLedColor(COLOR_CYAN);
            }
            else
            {
                if (info_provision.state_gateway == NODE_GATEWAY) 
                {
                    if (g_isMqttConnected) Out_setLedColor(COLOR_GREEN);
                    else Out_ledBleMeshGatewayDisconnect();
                }
                else if (info_provision.state_gateway == NODE_SUB_GATEWAY) 
                {
                    if (g_isMqttConnected) Out_setLedColor(COLOR_YELLOW);
                    else Out_ledBleMeshSubGateDisconnect();
                }
                else if (info_provision.state_gateway == NODE_NORMAL) 
                {
                    Out_setLedColor(COLOR_NONE);
                }
                else 
                {
                    Out_ledBleMeshProvisionFail();
                }
            }
        }
        else
        {
            Out_ledBleMeshProvisionFail();
        }
    }
    else
    {
        Out_setLedColor((g_isMqttConnected == true) ? COLOR_NONE : COLOR_RED);
    }
}

/*******************************************************************************
 * App Task Sub Common
 ******************************************************************************/
static void app_taskSubCommon(void *arg_sub)
{
    bool cronjobIsStarted = false;
    uint8_t countTime_1 = 0;

    // IR feature disabled to save memory and resources
    // irRemoteLib_registerFuncHardwareIrSend(IRSender_sendRaw);
    // irRemoteLib_initFuncReceive();

    while (1)
    {
        if (countTime_1++ >= 5)
        {
            countTime_1 = 0;
            time(&time_now);
            localtime_r(&time_now, &timeLocal);
            if (checkRealTimeLocal())
            {
                if (cronjobIsStarted == false)
                {
                    myScheduleStart();
                    cronjobIsStarted = true;
                }
            }
        }
        vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);

        app_processLedIndication(); // Hàm xử lý Led chỉ thị
    }
}

/*******************************************************************************
 * Application Main Functions 
 ******************************************************************************/
static void app_processBleMesh()
{
    // khi bắt đầu quá trình hòa mạng mesh,quá thời gian time out sẽ reset lại toàn bộ quá trình
    if (progress_provisioning == true)
    {
        if (timeProgressProvisioning == 0) timeProgressProvisioning = xTaskGetTickCount();
        if ((xTaskGetTickCount() - timeProgressProvisioning) > TIME_OUT_PROGRESS_PROVISIONING)
        {
            progress_provisioning = false;
            log_error("Time out progress provisioning ble mesh");
            BLE_Mesh_resetProgressProvisioning();
        }
    }

    // khi connect multi sau thời gian time out sẽ unlock connect multi
    if (info_active.checkBleMesh && lock_connect_multi)
    {
        if (timeUnlockConnectMulti == 0) timeUnlockConnectMulti = xTaskGetTickCount();
        if ((xTaskGetTickCount() - timeUnlockConnectMulti) > TIME_UNLOCK_CONNECT_MULTI)
        {
            lock_connect_multi = false;
            timeUnlockConnectMulti = 0;
        }
    }

    // khi chạy các mode đặc biệt sẽ không chạy ble mesh
    // Voice feature removed - removed active_voice check
    if (info_active.checkBleMesh && !info_repeater.check_wifiRepeater) // && !active_voice.is_active)
    {
        // gửi trạng thái mobile connect
        if ((s_proxy_conect_direct == true) && (count_proxy == 0)) 
        {
            BLE_Mesh_notificationStatusProxy(1);
            count_proxy = 1;
        }
        else if ((s_proxy_conect_direct == false) && (count_proxy == 1))
        {
            BLE_Mesh_notificationStatusProxy(0);
            count_proxy = 0;
        }

        // khi mobile join mesh,quá time out sẽ ngắt trạng thái
        if (s_mobile_join_mesh == true) 
        {
            if (timeOutMobileJoinMesh == 0) timeOutMobileJoinMesh = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeOutMobileJoinMesh) > TIME_OUT_MOBILE_JOIN_MESH)
            {
                s_mobile_join_mesh = false;
                timeOutMobileJoinMesh = 0;
            }
        }

        // chương trình xử lý các tác vụ của node
        switch (info_provision.state_gateway)
        {
            case NODE_GATEWAY:
                // Tắt chu kỳ Gateway gửi check alive tới Node. Vẫn giữ report list node qua MQTT.
                if (gateway_node.state_connect == true)
                {
                    if (timeReportListNode == 0) timeReportListNode = xTaskGetTickCount();
                    if ((xTaskGetTickCount() - timeReportListNode) > TIME_REPORT_LIST_NODE)
                    {
                        BLE_Mesh_reportListNode();
                        timeReportListNode = xTaskGetTickCount();
                    }

                    // loại node im lặng quá 30 phút và report ngay
                    BLE_Mesh_removeStaleNodes(TIME_REMOVE_STALE_NODE);
                }
                else
                {
                    timeReportListNode = 0;
                }
                break;
            case NODE_SUB_GATEWAY:
                // Bỏ cơ chế Sub-Gateway đánh dấu offline dựa vào TIME_CHECK_GATEWAY_ALIVE vì Gateway không còn ping.
                timeCheckGatewayAlive = 0;

                // Sub-Gateway: gửi alive chủ động qua Mesh
                if (BLE_Mesh_checkNodeProvisioned() && info_active.checkBleMesh)
                {
                    if (intervalSendAliveMesh == 0)
                    {
                        uint32_t base = 7 * 60 * 1000; // 7 phút
                        uint32_t minv = base / 2;      // 50%
                        uint32_t span = base;          // ±50%
                        intervalSendAliveMesh = minv + (esp_random() % span); // [50%..150%]
                    }

                    if (timeSendAliveMesh == 0 || (xTaskGetTickCount() - timeSendAliveMesh) > intervalSendAliveMesh)
                    {
                        uint8_t data_temp[3] = {TID_UP_CHECK_ALIVE, info_provision.state_gateway, g_isMqttConnected};
                        uint16_t dst = (info_provision.adr_gateway != 0) ? info_provision.adr_gateway : ALL_TO_NODE;
                        
                        log_info("=============>ALIVE Mesh (SubGW) -> dst:0x%04X, role:%d, mqtt:%d, interval:%lums", dst, info_provision.state_gateway, g_isMqttConnected, intervalSendAliveMesh);
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), dst, 0);
                        timeSendAliveMesh = xTaskGetTickCount();

                        // tạo jitter mới cho chu kỳ kế tiếp
                        uint32_t base = 7 * 60 * 1000;
                        uint32_t minv = base / 2;
                        uint32_t span = base;
                        intervalSendAliveMesh = minv + (esp_random() % span);
                    }
                }
                break;
            case NODE_NORMAL:
                if (bleMesh_wifiWakeUp == true)
                {
                    // gửi trạng thái wifi wake up
                    // log_warning("=============>gửi trạng thái wifi wake up");
                    if (needSendStatusWifiWakeUp && g_isMqttConnected)
                    {
                        needSendStatusWifiWakeUp = false;
                        BLE_Mesh_reportStateWakeUp(1, info_provision.element[0]);
                    }
                    // khi wifi wake up để OTA và trạng thái xác nhận từ server chưa kết thúc thì không check điều kiện offline
                    if ((otaPhase == PHASE_OTA_NONE) && (confirmEndOta_t.state == false))
                    {
                        if (normal_node.state_connect == true)
                        {
                            if (timeCheckWifiWakeUp == 0) timeCheckWifiWakeUp = xTaskGetTickCount();
                            if ((xTaskGetTickCount() - timeCheckWifiWakeUp) > TIME_WIFI_WAKE_UP) 
                            {
                                bleMesh_wifiWakeUp = false;
                                timeCheckWifiWakeUp = 0;
                                BLE_Mesh_checkConditionStopWifi();
                                needSendStatusWifiWakeUp = true;
                            }
                        }
                    }
                }
                else if (checkUpdateInfoNormalNode && checkRealTimeLocal())
                {
                    if ((otaPhase == PHASE_OTA_NONE) && (confirmEndOta_t.state == false))
                    {
                        if (normal_node.state_connect == true)
                        {
                            if (timeUpdateInfoNormalNode == 0) timeUpdateInfoNormalNode = xTaskGetTickCount();
                            
                            if ((xTaskGetTickCount() - timeUpdateInfoNormalNode) > TIME_UPDATE_INFO_NORMAL_NODE) 
                            {
                                checkUpdateInfoNormalNode = false;
                                BLE_Mesh_checkConditionStopWifi();
                            }
                        }
                    }
                }

                // Bỏ cơ chế Node đánh dấu offline dựa vào TIME_CHECK_GATEWAY_ALIVE vì Gateway không còn ping.
                timeCheckGatewayAlive = 0;

                // Node: gửi alive chủ động qua Mesh
                if (BLE_Mesh_checkNodeProvisioned() && info_active.checkBleMesh)
                {
                    if (intervalSendAliveMesh == 0)
                    {
                        uint32_t base = 7 * 60 * 1000; // 7 phút
                        uint32_t minv = base / 2;      // 50%
                        uint32_t span = base;          // ±50%
                        intervalSendAliveMesh = minv + (esp_random() % span); // [50%..150%]
                    }

                    if (timeSendAliveMesh == 0 || (xTaskGetTickCount() - timeSendAliveMesh) > intervalSendAliveMesh)
                    {
                        uint8_t data_temp[3] = {TID_UP_CHECK_ALIVE, info_provision.state_gateway, g_isMqttConnected};
                        uint16_t dst = (info_provision.adr_gateway != 0) ? info_provision.adr_gateway : ALL_TO_NODE;
                        
                        log_info("=============>ALIVE Mesh (Node) -> dst:0x%04X, role:%d, mqtt:%d, interval:%lums", dst, info_provision.state_gateway, g_isMqttConnected, intervalSendAliveMesh);
                        
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), dst, 0);
                        timeSendAliveMesh = xTaskGetTickCount();

                        // khi wifi wake up để OTA và trạng thái xác nhận từ server chưa kết thúc thì không check điều kiện offline
                        if ((otaPhase == PHASE_OTA_NONE) && (confirmEndOta_t.state == false))
                        {
                            BLE_Mesh_checkConditionStopWifi();
                        }

                        // tạo jitter mới cho chu kỳ kế tiếp
                        uint32_t base = 7 * 60 * 1000;
                        uint32_t minv = base / 2;
                        uint32_t span = base;
                        intervalSendAliveMesh = minv + (esp_random() % span);
                    }
                }
                break;
            default:
                break;
        }
    }
}

/*******************************************************************************
 * App Task Main Common
 ******************************************************************************/
static void app_taskMainCommon(void *arg_main)
{
    bool retryConnectWhenHaveNewWifi = false;
    bool needUpdateDataActived = true;
    bool needCheckChangeWifiBuffer = true;
    bool needCheckStateEndOta = true;
    bool needCheckHardResetBuffer = true;
    uint32_t timeOutConfigWifi_2min = 0;
    uint32_t timeOutConfigWifi_20s = 0;
    uint32_t timeWifiDisconnected = 0;
    uint32_t timeCountRetryConnect = 0;
    uint32_t timeCountWaitConnect = 0;
    uint32_t timeCountHardReset = 0;
    uint32_t timeApConnectWifiRepeater = 0;

    while (1)
    {
        { /* Khối lệnh xử lý hard reset */
            // khi hard reset,nếu time out sẽ reset lại mạch
            if (isHardReset)
            {
                if (timeCountHardReset == 0) timeCountHardReset = xTaskGetTickCount();
                if ((xTaskGetTickCount() - timeCountHardReset) > TIME_OUT_HARD_RESET)
                {
                    log_error("Timeout Hard Reset, Restart Switch...\n");
                    if (info_active.bleMesh_bufHardReset) 
                    {
                        BLE_Mesh_reportStatusHardReset(1);
                        BLE_Mesh_disableBufferHardReset();
                    }
                    // Voice feature removed
                    // else if (active_voice.bufHardReset) 
                    // {
                    //     voiceAuto_disableBufferHardReset();
                    // }
                    ESP_resetChip();
                }
            }
            // bộ đệm khi chuyển từ ble mesh về ble để cấu hình hard reset
            // Voice feature removed - removed active_voice checks
            if (needCheckHardResetBuffer && (!info_active.checkBleMesh && info_active.bleMesh_bufHardReset)) // || (!active_voice.is_active && active_voice.bufHardReset))
            {
                if (GatewayConfig_takeSemaphoreHardReset(TAG)) 
                {
                    needCheckHardResetBuffer = false;
                    GatewayConfig_hardResetInit();
                }
            }
        }

        { /* Khối lệnh xử lý config wifi */
            // khi hard reset = true & wifi repeater = true & ble mesh = true & active voice = true -> không chạy config wifi
            // Voice feature removed - removed active_voice check
            // Cho phép xử lý WiFi config trong chế độ hard reset để mobile có thể onboard
            if ((isWifiCofg || info_repeater.checkFactoryDefault || isHardReset) &&            \
                (!info_repeater.check_wifiRepeater && !info_active.checkBleMesh)) // && !active_voice.is_active))
            {
                // sau khi nhận được new wifi cho phép retry connect liên tục để kết nối tới server cho tới khi time out
                if (retryConnectWhenHaveNewWifi && check_userId) // check User ID,nếu false thì không cần retry connect
                {
                    if (timeCountRetryConnect == 0) timeCountRetryConnect = xTaskGetTickCount();
                    if ((xTaskGetTickCount() - timeCountRetryConnect) > WIFI_RECONNECT_NEW_WIFI)
                    {
                        if (!state_bleWifi) Wifi_retryToConnect(); // khi có kết nối thì không cần retry connect
                        timeCountRetryConnect = xTaskGetTickCount();
                    }
                }
                // khi time out = 0,cho phép chạy scan wifi (cho phép trong chế độ hard reset)
                if (timeOutConfigWifi_2min == 0)
                {
                    Wifi_startConfigMode();
                    g_newInfoWifiPass = false;
                    timeOutConfigWifi_2min = xTaskGetTickCount();
                }
                // khi có list wifi,phát BLE truy cập cả 2 profiles A,B (cho phép trong chế độ hard reset)
                if (g_haveWifiList)
                {
                    BLE_startConfigMode();
                    g_haveWifiList = false;
                }
                // khi có new wifi call back wifi start connect (cho phép trong chế độ hard reset)
                if (g_haveNewSsid)
                {
                    g_haveNewSsid = false;
                    GatewayConfig_haveWifiFromBLE(g_new_ssid, g_new_pwd);
                    Wifi_saveConfigWifiRepeater();
                    retryConnectWhenHaveNewWifi = true;
                }
                // kiểm tra xem mobile có gửi thông tin ssid,password hay không (cho phép trong chế độ hard reset)
                if (getInfoWifiMobileToEsp) 
                {
                    if (timeOutConfigWifi_20s == 0) timeOutConfigWifi_20s = xTaskGetTickCount();
                    if ((xTaskGetTickCount() - timeOutConfigWifi_20s) > TIME_OUT_GET_DATA_WIFI) 
                    {
                        log_error("Timeout Config Wifi 25s, Restart...\n");
                        Wifi_setStateDefault();
                        if (info_repeater.checkFactoryDefault) 
                        {
                            Flash_deleteAllConfigRepeater();
                        }
                        else
                        {
                            isWifiCofg = true;
                            Flash_saveConfigWifi();
                        }
                        Out_ledFailConnect();
                        ESP_resetChip();
                    }
                }
                else if (!info_repeater.checkFactoryDefault)
                {
                    if((xTaskGetTickCount() - timeOutConfigWifi_2min) > TIME_OUT_CONFIG_WIFI)
                    {
                        log_error("Timeout Config Wifi 2min, Restart...\n");
                        isWifiCofg = false;
                        Flash_saveConfigWifi();
                        // kết thúc bộ đệm khi cấu hình wifi thất bại
                        if (info_repeater.changeWifi_Buffer)
                        {
                            log_warning("Return Wifi Repeater\n");
                            Wifi_disableWifiBuffer();
                        }
                        else if (info_active.bleMesh_bufConfigWifi)
                        {
                            log_warning("Return Ble Mesh\n");
                            BLE_Mesh_disableBufferConfigWifi();
                        }
                        // Voice feature removed
                        // else if (active_voice.bufConfigWifi)
                        // {
                        //     log_warning("Return Active Voice\n");
                        //     voiceAuto_disableBufferConfigWifi();
                        // }
                        ESP_resetChip();
                    }
                }
            }
            // biến bộ đệm khi chuyển mode để cấu hình wifi
            // Voice feature removed - removed active_voice checks
            if ((needCheckChangeWifiBuffer && !endProcessBuffer) &&                             \
                ((!info_repeater.check_wifiRepeater && info_repeater.changeWifi_Buffer) ||      \
                (!info_active.checkBleMesh && info_active.bleMesh_bufConfigWifi))) // || (!active_voice.is_active && active_voice.bufConfigWifi)))
            {
                if (GatewayConfig_takeSemaphoreConfigWifi(TAG)) 
                {
                    needCheckChangeWifiBuffer = false;
                    GatewayConfig_configWifiInit();
                }
            }
            // kết thúc bộ đệm khi cấu hình wifi thành công
            if (endProcessBuffer) 
            {
                endProcessBuffer = false;
                if (info_repeater.changeWifi_Buffer)
                {
                    log_warning("Return Wifi Repeater\n");
                    Wifi_disableWifiBuffer();
                }
                else if (info_active.bleMesh_bufConfigWifi)
                {
                    log_warning("Return Ble Mesh\n");
                    BLE_Mesh_disableBufferConfigWifi();
                }
                // Voice feature removed
                // else if (active_voice.bufConfigWifi)
                // {
                //     log_warning("Return Active Voice\n");
                //     voiceAuto_disableBufferConfigWifi();
                // }
                ESP_resetChip();
            }
        }

        { /* Khối lệnh xử lý các tính năng phụ */
            // thiết bị reconnect vào router khi router bị treo or full IP
            if (time_waitConnect) 
            {
                if (timeCountWaitConnect == 0) timeCountWaitConnect = xTaskGetTickCount();
                if ((xTaskGetTickCount() - timeCountWaitConnect) > WIFI_RECONNECT_INTERVAL)
                {
                    log_error("Timeout Wifi Wait Connect...");
                    Wifi_reConnect();
                    log_warning("Reconnect...");
                    timeCountWaitConnect = 0;
                }
            }
            // kiểm tra trạng thái wifi
            if (getWifiState() != Wifi_State_Got_IP)
            {
                // thời điểm mất kết nối
                if (timeWifiDisconnected == 0)
                {
                    timeWifiDisconnected = xTaskGetTickCount();
                }
                else if (!isWifiCofg && !info_repeater.checkFactoryDefault)
                {
                    // sau 1 khoảng thời gian, reconnect wifi
                    if (((xTaskGetTickCount() - timeWifiDisconnected) > WIFI_RECONNECT_INTERVAL) && (gateway_node.state_connect == true))
                    {
                        esp_wifi_connect();
                        timeWifiDisconnected = xTaskGetTickCount();
                    }
                }
            }       
            else
            {
                timeWifiDisconnected = 0;
            }

            // khi ở mode factory, sau khi thêm thiết bị thành công, công tắc set trạng thái công tắc mặc định
            if (info_repeater.checkFactoryDefault && !info_repeater.checkStateWifiDefault)
            {
                log_warning("Set Mode Switch Default");
                Wifi_setModeSwitchDefault();
            }

            // khi ở mode wifi repeater nếu sau 1h không có thiết bị kết nối vào,mạch sẽ tự động tắt wifi repeater
            if (info_repeater.check_wifiRepeater)
            {
                if (connect_count == 0 && stateSmartRepeater)
                {
                    if (timeApConnectWifiRepeater == 0) timeApConnectWifiRepeater = xTaskGetTickCount();
                    if ((xTaskGetTickCount() - timeApConnectWifiRepeater) > TIME_OUT_WIFI_REPEATER_CONNECT)
                    {
                        Wifi_activeSmartRepeater();
                    }
                }
                else 
                {
                    timeApConnectWifiRepeater = 0;
                }
            }
        }

        { /* Khối lệnh update thông tin cho server */
            if (g_isMqttConnected == true)
            {
                // gửi thông tin firmware lên server bằng mqtt
                if (needSendFirmVerMqtt)
                {
                    MQTT_PublishVersion(HARD_VER, COMMON_VER, FIRM_VER, ra_mcu_firm, msp_mcu_firm);
                    MQTT_PublishInfoModel(1, MODEL_VER_NUMBER);
                    needSendFirmVerMqtt = false;
                }
                // sau khi kích hoạt,khi công tắc online sẽ gửi thông tin đã active lên server
                if (needUpdateDataActived && begin_active_device && !end_active_device)
                {
                    updateInfoActiveDevice();
                    needUpdateDataActived = false;
                }
                // sau khi OTA cho esp kết thúc,chạy hàm kiểm tra xem update thành công hay thất bại
                if (needCheckVersionEspOta && checkStateOtaEsp)
                {
                    checkUpdateVerFwEsp();
                    needCheckVersionEspOta = false;
                }
                // khi OTA xong,sẽ gửi trạng thái kết thúc cho server,nếu nhận đc phản hồi sẽ kết thúc bản tin
                if (needCheckStateEndOta && confirmEndOta_t.state)
                {
                    checkEndOtaFromServer();
                    needCheckStateEndOta = false;
                }
                // mỗi khi mạch online sẽ gửi update lại toàn bộ cài đặt local
                if (needUpdateAllSettingLocal)
                {
                    // update thông tin wifi
                    Wifi_updateInfoWifi();
                    Wifi_updateStateWifiRepeater();
                    // update lại schedule
                    myCronJob_reportAllJob();
                    needUpdateAllSettingLocal = false;
                }
            }
        }

        app_processBleMesh(); // Hàm xử lý BLE Mesh
        vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);
    }
}

/*******************************************************************************
 * Application Initialize
 ******************************************************************************/
static void Application_Initialize()
{
    if (!begin_active_device || !end_active_device) timerActiveDeviceStart();
    // khi chạy mode wifi repeater thì không chạy BLE và BLE Mesh
    if (info_repeater.check_wifiRepeater) 
    {
        Wifi_repeaterStart();
    }
    else 
    {
        // Voice feature removed
        // if (active_voice.is_active) 
        // {
        //     if (info_active.checkBleMesh) BLE_Mesh_releaseBleMesh();
        //     else BLE_releaseBle();
        // }
        // else
        if (true) // Voice removed - always enter this branch 
        {
            if (info_active.checkBleMesh) BLE_Mesh_startControlMode();
            else BLE_startControlMode();
        }
        Wifi_start();
    }
    printDataSwitch();
    xTaskCreatePinnedToCore(app_taskMainCommon, "app_taskMainCommon", 6144, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
    xTaskCreatePinnedToCore(app_taskSubCommon, "app_taskSubCommon", 3072, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
    if (!BLE_isInitialized()) {
        log_info("BLE not initialized yet, initializing BLE for Lock Client...");
        BLE_init();
        if (!BLE_isInitialized()) {
            log_warning("BLE still not initialized, waiting for BLE Mesh initialization...");
            uint32_t waitStartTime = xTaskGetTickCount();
            const uint32_t maxWaitTime = 5000 / portTICK_PERIOD_MS;  // Tối đa 5 giây
            while (!BLE_isInitialized() && (xTaskGetTickCount() - waitStartTime < maxWaitTime)) {
                vTaskDelay(200 / portTICK_PERIOD_MS);
            }
        }
    }
    
    // Khởi tạo BLE Lock Client
    esp_err_t ret = BLE_LockClient_init();
    if (ret == ESP_OK) {
        log_info("BLE Lock Client initialized successfully");
        BLE_LockClient_setConnectCallback(lock_connect_callback);
        BLE_LockClient_setResponseCallback(lock_response_callback);
        BLE_LockClient_setStateCallback(lock_state_callback);
        xTaskCreatePinnedToCore(lock_heartbeat_task, "lock_heartbeat", 4096, NULL, 3, NULL, CPU_CORE_0);
    } else {
        log_error("Failed to initialize BLE Lock Client: %s", esp_err_to_name(ret));
    }
    
#if ENABLE_BLE_SCANNING
    // Tạo task quét BLE định kỳ
    xTaskCreatePinnedToCore(app_bleScanTask, "app_bleScanTask", 4*1024, NULL, 3, NULL, CPU_CORE_0);
    log_info("BLE Scanning feature enabled");
#endif
}

/*******************************************************************************
 * Extern "C" app_main()
 ******************************************************************************/
extern "C" {
    void app_main();
}

/*******************************************************************************
 * Main App
 ******************************************************************************/
void app_main()
{
    Flash_Initialize();
    GPIO_Initialize();
    et6034a_init();
    ESP_ERROR_CHECK(tsm12_init_with_led());
    Gateway_Initialize();
    if (info_repeater.check_wifiRepeater) Wifi_Repeater_Initialize();
    else Wifi_Initialize();
    MQTT_Initialize();
    Date_Time_Initialize();
    Schedule_Initialize(); 
    Application_Initialize();


#ifdef AUTO_HARD_RESET_ON_BOOT
    // Auto hard reset on boot for testing
    log_warning("===== AUTO HARD RESET ON BOOT ENABLED (TESTING MODE) =====");
    log_warning("Waiting %d seconds before auto hard reset (time to onboard)...", AUTO_HARD_RESET_DELAY_SEC);
    
    // Wait with periodic checks every 5 seconds
    for (uint8_t i = 0; i < AUTO_HARD_RESET_DELAY_SEC; i += 5)
    {
        vTaskDelay(5000/portTICK_PERIOD_MS);
        
        // // Check if device is now in onboarding/provisioning state
        if (isWifiCofg || info_repeater.checkFactoryDefault || progress_provisioning || 
            info_repeater.check_wifiRepeater || s_proxy_conect_direct || s_mobile_join_mesh)
        {
            log_warning("Device entered onboarding/busy state - ABORT auto hard reset");
            goto skip_auto_reset;
        }
        
        if ((AUTO_HARD_RESET_DELAY_SEC - i - 5) > 0)
        {
            log_info("Auto hard reset in %d seconds...", AUTO_HARD_RESET_DELAY_SEC - i - 5);
        }
    }
    
    // Final check before hard reset
    if (isWifiCofg || info_repeater.checkFactoryDefault || progress_provisioning || 
        info_repeater.check_wifiRepeater || s_proxy_conect_direct || s_mobile_join_mesh)
    {
        log_warning("Device is in onboarding/busy state - SKIP auto hard reset");
    }
    else
    {
        log_warning("Initiating auto hard reset NOW...");
        GatewayConfig_hardResetInit();
        log_warning("Hard reset initiated automatically");
    }
    
skip_auto_reset:

#endif

    while (1)
    {
        // Print data RAM
        log_info("Timestamp: %lld, Free heap default: %d bytes", time_now, heap_caps_get_free_size(INFO_RAM_DEFAULT));

        // Print time local
        log_info("Time local: \"day of week: %d\" \"%s%02d-%02d-%02d %02d:%02d:%02d\"", timeLocal.tm_wday+1, 
        timeLocal.tm_year >= 100 ? "20" : "19", 
        timeLocal.tm_year >= 100 ?  timeLocal.tm_year - 100 : timeLocal.tm_year, 
        timeLocal.tm_mon+1, timeLocal.tm_mday,
        timeLocal.tm_hour, timeLocal.tm_min, timeLocal.tm_sec);

        // In thông tin địa chỉ trong mạng mesh khi khởi động
        static bool s_printed_mesh_info = false;
        if (!s_printed_mesh_info && info_active.checkBleMesh)
        {
            log_warning("=============Thông tin địa chỉ trong mạng mesh=============");
            log_warning("Net Key: %s", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none");
            log_warning("App Key: %s", strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none");
            log_warning("Element Address: %u", info_provision.element[0]);
            log_warning("Gateway Address: %u", info_provision.adr_gateway);
            log_warning("Node Role: %s", 
                (info_provision.state_gateway == NODE_GATEWAY) ? "GATEWAY" :
                (info_provision.state_gateway == NODE_SUB_GATEWAY) ? "SUB_GATEWAY" :
                (info_provision.state_gateway == NODE_NORMAL) ? "NORMAL" : "UNKNOWN");
            s_printed_mesh_info = true;
        }

        // Gateway gửi danh sách node từ flash lên server khi khởi động (chỉ 1 lần)
        static bool s_sent_flash_listnode = false;
        if (!s_sent_flash_listnode && info_active.checkBleMesh && (info_provision.state_gateway == NODE_GATEWAY) && 
            gateway_node.state_connect && g_isMqttConnected && gateway_node_old.total_node > 0)
        {
            log_warning("Gateway gửi danh sách node từ flash lên server (total: %d)", gateway_node_old.total_node);
            BLE_Mesh_reportListNodeOld();  // Gửi danh sách từ flash (gateway_node_old)
            s_sent_flash_listnode = true;
        }

        // Gateway định kỳ print danh sách list node mỗi 5 phút
        if (info_active.checkBleMesh && (info_provision.state_gateway == NODE_GATEWAY))
        {
            static uint32_t last_print_listnode_time = 0;
            if (esp_timer_get_time() / 1000 - last_print_listnode_time > 300000) // 5 phút
            {
                BLE_Mesh_printListNode();
                last_print_listnode_time = esp_timer_get_time() / 1000;
            }
        }

        log_info("Free heap internal: [total - %d] [free - %d] [min free - %d]", heap_caps_get_total_size(INFO_RAM_INTERNAL), 
                                                                                heap_caps_get_free_size(INFO_RAM_INTERNAL), 
                                                                                heap_caps_get_minimum_free_size(INFO_RAM_INTERNAL));

        log_info("Free heap external: [total - %d] [free - %d] [min free - %d]", heap_caps_get_total_size(INFO_RAM_EXTERNAL), 
                                                                                heap_caps_get_free_size(INFO_RAM_EXTERNAL), 
                                                                                heap_caps_get_minimum_free_size(INFO_RAM_EXTERNAL));

        vTaskDelay(60000/portTICK_PERIOD_MS);
        printf("\r\n");
    }

    return;
}

/*******************************************************************************
 * End Code
 ******************************************************************************/