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

// Memory monitoring interval (milliseconds)
// Recommend: 30000 (30s) for debugging, 60000 (60s) for production
// #define MEMORY_MONITOR_INTERVAL_MS  30000 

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
#define ENABLE_BLE_SCANNING 1  // Set to 1 to enable BLE scanning, 0 to disable
#define BLE_SCAN_INTERVAL_SEC 300  // Scan every 300 seconds (5 minutes)
#define BLE_SCAN_DURATION_SEC 5  // Each scan lasts 5 seconds

// BLE Lock target MAC (set to NULL to scan all locks, or specify MAC to filter)
#define TARGET_LOCK_MAC {0xA4, 0xC1, 0x38, 0xE1, 0xEC, 0x4D}  // A4:C1:38:E1:EC:4D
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
// IR and Voice features removed
// extern bool irRecording;
// extern bool irSending;
// extern bool isRmtInRx;
// extern bool isLearningIr;
// extern bool needStopSendToRecord;
// extern bool checkStateIrSendCmd;
// extern bool startLedVoice;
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
// Voice feature removed - ra_mcu_firm was in BLD_mcuVoice.cpp
// extern uint16_t ra_mcu_firm;
static uint16_t ra_mcu_firm = 0; // Stub variable - Voice feature removed
extern uint16_t msp_mcu_firm;
extern struct tm timeLocal;
extern info_repeater_t info_repeater;
extern confirmEndOta confirmEndOta_t;
extern ble_mesh_info_provision info_provision;
extern info_gateway_node gateway_node;
extern info_normal_node normal_node;
extern ble_mesh_info_active info_active;
// IR and Voice features removed
// extern activeVoice_t active_voice;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
// IR feature removed
// typedef enum 
// {
//     STATE_IR_NONE = 0,
//     STATE_IR_RX,
//     STATE_IR_TX,
//     STATE_IX_MAX
// } ir_state_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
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
// IR feature removed
// uint32_t timeOutIrSendCmd = 0;
uint32_t timeCheckNodeAlive = 0; 
uint32_t timeUpdateInfoNormalNode = 0;
uint32_t timeCheckGatewayAlive = 0; 
uint32_t timeCheckWifiWakeUp = 0; 
uint32_t timeProgressProvisioning = 0;
uint32_t timeUnlockConnectMulti = 0;
uint32_t timeOutMobileJoinMesh = 0;
uint32_t timeReportListNode = 0;
// IR feature removed
// ir_state_t irState = STATE_IR_NONE;
// RingbufHandle_t rb = NULL;
time_t time_now;
// Alive Mesh periodic sender (Node side)
uint32_t timeSendAliveMesh = 0;
uint32_t intervalSendAliveMesh = 0;

// BLE Lock Client state
static bool lock_connecting = false;
static bool lock_connected = false;
static bool unlock_command_sent = false;  // Flag để đảm bảo chỉ gửi unlock command một lần
static bool unlock_requested_from_wswitch = false;  // Flag để biết unlock được yêu cầu từ W_SWITCH
static bool add_key_requested_from_mqtt = false;  // Flag để biết add key được yêu cầu từ MQTT

// Password from MQTT f_cronjob_setting
static char password_from_mqtt[7] = {0};  // 6 digits + null terminator
static uint32_t valid_from_mqtt = 0;
static uint32_t valid_to_mqtt = 0;

/*******************************************************************************
 * BLE Lock Client Task Functions
 ******************************************************************************/
// Task để gửi unlock command sau khi có session_key
static void send_unlock_command_task(void *pvParameters)
{
    // Đợi đủ lâu để đảm bảo:
    // 1. Connection ổn định
    // 2. Session_key đã được lưu từ response CMD_CONNECT
    // 3. BLE stack đã sẵn sàng nhận notification
    vTaskDelay(2000 / portTICK_PERIOD_MS);
    
    // Kiểm tra xem đã kết nối chưa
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
    // Đợi đủ lâu để đảm bảo:
    // 1. Connection ổn định
    // 2. Session_key đã được lưu từ response CMD_CONNECT
    // 3. BLE stack đã sẵn sàng nhận notification
    vTaskDelay(3000 / portTICK_PERIOD_MS);
    
    // Kiểm tra xem đã kết nối chưa
    if (BLE_LockClient_getState() != BLE_LOCK_STATE_CONNECTED) {
        log_error("Lock not connected, cannot send add key command");
        vTaskDelete(NULL);
        return;
    }
    
    // Tạo mật khẩu thường (permanent) - ValidFrom = 0, ValidTo = 0
    // KeyID random với bit cao nhất được set (đảm bảo KeyID lớn, ít duplicate hơn)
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
        
        // Đợi response (theo tài liệu, lệnh 0x0D có phản hồi)
        // Timeout 10 giây để đảm bảo không miss response
        vTaskDelay(10000 / portTICK_PERIOD_MS);
        log_info("Add key command: Process completed");
    }
    
    // Task tự xóa sau khi hoàn thành
    vTaskDelete(NULL);
}

// Task để gửi lệnh add key với password từ MQTT
static void send_add_key_from_mqtt_task(void *pvParameters)
{
    // Đợi đủ lâu để đảm bảo:
    // 1. Connection ổn định
    // 2. Session_key đã được lưu từ response CMD_CONNECT
    // 3. BLE stack đã sẵn sàng nhận notification
    vTaskDelay(2000 / portTICK_PERIOD_MS);
    
    // Kiểm tra xem đã kết nối chưa
    if (BLE_LockClient_getState() != BLE_LOCK_STATE_CONNECTED) {
        log_error("Lock not connected, cannot send add key command from MQTT");
        vTaskDelete(NULL);
        return;
    }
    
    // Kiểm tra password đã được set chưa
    if (strlen(password_from_mqtt) != 6) {
        log_error("Invalid password from MQTT: length=%d (must be 6)", strlen(password_from_mqtt));
        vTaskDelete(NULL);
        return;
    }
    
    // KeyID random với bit cao nhất được set (đảm bảo KeyID lớn, ít duplicate hơn)
    uint32_t key_id = 0x80000000 | (esp_random() & 0x7FFFFFFF);  // Key ID random lớn (bit 31 = 1)
    uint8_t key_permission = KEY_PERM_ADMIN;  // 0=Admin
    uint8_t enable_status = 1;  // 1=Enabled
    uint8_t duress_flag = 0;  // 0=normal
    
    // Convert timestamp: TRỪ đi TIME_EPOCH_BASE khi gửi đến khóa
    // Sử dụng hàm convert có sẵn trong BLE_lock_client
    uint32_t valid_from_device = (valid_from_mqtt > 0) ? BLE_LockClient_convertTimestamp(valid_from_mqtt) : 0;
    uint32_t valid_to_device = (valid_to_mqtt > 0) ? BLE_LockClient_convertTimestamp(valid_to_mqtt) : 0;
    
    log_info("Sending add password command from MQTT (0x0D):");
    log_info("  Password: %s (len=6)", password_from_mqtt);
    log_info("  KeyID: 0x%08" PRIx32, key_id);
    log_info("  ValidFrom: %" PRIu32 " (Unix) -> %" PRIu32 " (deviceTime)", valid_from_mqtt, valid_from_device);
    log_info("  ValidTo: %" PRIu32 " (Unix) -> %" PRIu32 " (deviceTime)", valid_to_mqtt, valid_to_device);
    
    // Dùng CMD 0x0D (CMD_ADD_PASSWORD) giống app
    esp_err_t ret = BLE_LockClient_cmdAddPassword(
        key_id, key_permission, enable_status, duress_flag,
        valid_from_device, valid_to_device, password_from_mqtt, 6
    );
    
    if (ret != ESP_OK) {
        log_error("Failed to send add key command from MQTT: %s", esp_err_to_name(ret));
    } else {
        log_info("Add password command from MQTT (0x0D) sent successfully, waiting for response...");
        
        // Đợi response (theo tài liệu, lệnh 0x0D có phản hồi)
        // Timeout 10 giây để đảm bảo không miss response
        vTaskDelay(10000 / portTICK_PERIOD_MS);
        log_info("Add key command from MQTT: Process completed");
    }
    
    // Task tự xóa sau khi hoàn thành
    vTaskDelete(NULL);
}

// Task để gửi lệnh thêm khóa cục bộ (thẻ/vân tay) - CMD 0x0E
static void send_add_local_key_task(void *pvParameters)
{
    // Đợi đủ lâu để đảm bảo:
    // 1. Connection ổn định
    // 2. Session_key đã được lưu từ response CMD_CONNECT
    // 3. BLE stack đã sẵn sàng nhận notification
    vTaskDelay(2000 / portTICK_PERIOD_MS);  // 2 giây
    
    // Kiểm tra connection
    if (BLE_LockClient_getState() != BLE_LOCK_STATE_CONNECTED) {
        log_error("Cannot send add local key: not connected");
        vTaskDelete(NULL);
        return;
    }
    
    // Tham số cho lệnh Add Local Key (0x0E)
    // KeyID random với bit cao nhất được set (đảm bảo KeyID lớn, ít duplicate hơn)
    uint32_t key_id = 0x80000000 | (esp_random() & 0x7FFFFFFF);  // Key ID random lớn (bit 31 = 1)
    uint8_t key_permission = KEY_PERM_ADMIN;  // 0=Admin
    uint8_t enable_status = 1;  // 1=Enabled
    uint8_t duress_flag = 0;  // 0=normal
    
    // ValidFrom và ValidTo: 0 = không giới hạn (permanent key)
    uint32_t valid_from = 0;
    uint32_t valid_to = 0;
    
    // KeyType: 2 = Card, 3 = Fingerprint
    // Lưu ý: Nếu lock trả về ERR_NOT_SUPPORTED (-10) với Fingerprint, thử Card (2)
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
        // Đợi để nhận notify từ lock (0x8F và 0x93)
        vTaskDelay(30000 / portTICK_PERIOD_MS);  // 30 giây để enroll vân tay
    }
    
    // Task tự xóa sau khi hoàn thành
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
    uint8_t volume = 2;      // 2 = To
    uint8_t language = 1;    // 1 = Tiếng Anh
    
    log_info("Setting volume=%d (2=To), language=%d (1=English)", volume, language);
    esp_err_t ret = BLE_LockClient_cmdSetVolumeLang(volume, language);
    if (ret != ESP_OK) {
        log_error("Failed to set volume/lang: %s", esp_err_to_name(ret));
    } else {
        log_info("Volume/lang command (0x09) sent successfully");
        
        // Đợi một chút để lệnh được xử lý
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        
        // Gửi lệnh đọc lại để xác nhận thiết lập
        log_info("Reading volume/lang settings to verify...");
        ret = BLE_LockClient_cmdReadVolume();
        if (ret != ESP_OK) {
            log_error("Failed to read volume/lang: %s", esp_err_to_name(ret));
        } else {
            log_info("Read volume/lang command sent, waiting for response...");
            // Đợi response
            vTaskDelay(3000 / portTICK_PERIOD_MS);
        }
    }
    
    // Task tự xóa sau khi hoàn thành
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
        
        // KHÔNG gửi CMD_CONNECT lần 2 nữa
        // Session key đã được lưu, có thể gửi các lệnh khác ngay
        // Unlock command sẽ được gửi từ lock_response_callback sau khi nhận response CMD_CONNECT
    } else {
        lock_connected = false;
        log_error("*** LOCK CONNECTION FAILED ***");
    }
}

static void lock_response_callback(uint8_t command, uint8_t result, uint8_t *data, uint16_t data_len)
{
    // Log tất cả phản hồi từ khóa một cách chi tiết
    const char* cmd_name = "UNKNOWN";
    switch (command) {
        case CMD_CONNECT: cmd_name = "CMD_CONNECT (0x01)"; break;
        case CMD_HEARTBEAT: cmd_name = "CMD_HEARTBEAT (0x02)"; break;
        case CMD_UNLOCK: cmd_name = "CMD_UNLOCK (0x06)"; break;
        case CMD_SET_MOTOR_PARAMS: cmd_name = "CMD_SET_MOTOR_PARAMS (0x07)"; break;
        case CMD_SET_VOLUME_LANG: cmd_name = "CMD_SET_VOLUME_LANG (0x08)"; break;
        case CMD_READ_VOLUME: cmd_name = "CMD_READ_VOLUME (0x09)"; break;
        case CMD_ACTIVATE: cmd_name = "CMD_ACTIVATE (0x0B)"; break;
        case CMD_UNBIND: cmd_name = "CMD_UNBIND (0x0C)"; break;
        case CMD_ADD_PASSWORD: cmd_name = "CMD_ADD_PASSWORD (0x0D)"; break;
        case CMD_ADD_LOCAL_KEY: cmd_name = "CMD_ADD_LOCAL_KEY (0x0E)"; break;
        case CMD_SYNC_TIME: cmd_name = "CMD_SYNC_TIME (0x0F)"; break;
        case CMD_ADD_KEY: cmd_name = "CMD_ADD_KEY (0x1E)"; break;
        default: {
            char buf[32];
            snprintf(buf, sizeof(buf), "CMD_0x%02X", command);
            cmd_name = buf;
            break;
        }
    }
    
    log_info("*** LOCK RESPONSE RECEIVED ***");
    log_info("    Command: %s (0x%02X)", cmd_name, command);
    log_info("    Result: %d (0x%02X) - %s", result, result, result == ERR_SUCCESS ? "SUCCESS" : "FAILED");
    log_info("    Data length: %d bytes", data_len);
    
    // Log raw data nếu có
    if (data_len > 0 && data != NULL) {
        log_info("    Response data (hex):");
        esp_log_buffer_hex("Main App", data, data_len > 64 ? 64 : data_len);
        if (data_len > 64) {
            log_info("    ... (truncated, total %d bytes)", data_len);
        }
    }
    
    switch (command) {
        case CMD_CONNECT:
            // result == 0 là success, result == 1 cũng có thể là success (already connected hoặc warning)
            // Nếu có data_len >= 21, có nghĩa là đã parse được response data thành công
            if (result == ERR_SUCCESS || (result == 1 && data_len >= 21)) {
                log_info("    Connect command: SUCCESS (result=%d)", result);
                log_info("    Session key received - ready to send commands");
                if (!unlock_command_sent) {
                    unlock_command_sent = true;
                    
                    // Kiểm tra xem có yêu cầu add key từ MQTT không
                    if (add_key_requested_from_mqtt) {
                        log_info("    Add key requested from MQTT - sending add key command...");
                        add_key_requested_from_mqtt = false;  // Reset flag
                        xTaskCreate(send_add_key_from_mqtt_task, "send_add_key_mqtt", 4096, NULL, 5, NULL);
                    }
                    // Kiểm tra xem có được trigger từ W_SWITCH không
                    else if (unlock_requested_from_wswitch) {
                        log_info("    Unlock requested from W_SWITCH - sending unlock command...");
                        unlock_requested_from_wswitch = false;  // Reset flag
                        xTaskCreate(send_unlock_command_task, "send_unlock_key", 4096, NULL, 5, NULL);
                    } else {
                        // Gửi lệnh thiết lập âm lượng và ngôn ngữ
                        // Tăng stack size lên 4096 để tránh stack overflow
                        // xTaskCreate(send_set_volume_lang_task, "send_volume_lang", 4096, NULL, 5, NULL);                   
                        // Gửi lệnh add key (tạo mật khẩu) sau khi nhận session_key từ CMD_CONNECT
                        // xTaskCreate(send_add_key_command_task, "send_add_key", 4096, NULL, 5, NULL);
                        // xTaskCreate(send_unlock_command_task, "send_unlock_key", 4096, NULL, 5, NULL);
                        // xTaskCreate(send_add_local_key_task, "send_add_local_key", 4096, NULL, 5, NULL);
                    }
            
                } else {
                    log_warning("    Commands already sent, skipping duplicate request");
                }
            } else {
                log_error("    Connect command: FAILED (error %d)", result);
                unlock_requested_from_wswitch = false;  // Reset flag nếu connect failed
            }
            break;
            
        case CMD_ACTIVATE:
            if (result == ERR_SUCCESS) {
                log_info("    Activate command: SUCCESS - Device activated!");
                log_info("    All subsequent commands will now use comm_key for encryption");
            } else {
                log_error("    Activate command: FAILED (error %d)", result);
            }
            break;
            
        case CMD_UNLOCK:
            // Theo tài liệu: Response chỉ có Result (1 byte): 0 = thành công, khác 0 = lỗi
            // Các lỗi có thể: low battery, chưa active, không có quyền...
            log_info("    *** CMD_UNLOCK RESPONSE RECEIVED ***");
            log_info("    Result code: %d, Data length: %d", result, data_len);
            if (data_len > 0) {
                log_info("    Response data (unexpected, should be empty):");
                esp_log_buffer_hex("Main App", data, data_len > 16 ? 16 : data_len);
            }
            if (result == ERR_SUCCESS) {
                log_info("    Unlock command: SUCCESS - Door unlocked!");
            } else {
                log_error("    Unlock command: FAILED (error %d)", result);
                log_error("    Possible reasons: low battery, not activated, no permission, etc.");
            }
            break;
            
        case CMD_ADD_PASSWORD:
            // Response format: Result đã được extract ở layer trên, data chỉ chứa KeyID (4B BE)
            log_info("    *** CMD_ADD_PASSWORD RESPONSE RECEIVED ***");
            log_info("    Result code: %d, Data length: %d", result, data_len);
            
            if (result == ERR_SUCCESS) {
                if (data_len >= 4) {
                    // Parse response: KeyID (4B BE) - Result đã được extract ở layer trên
                    uint32_t key_id = (data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3];
                    
                    log_info("    Add password command: SUCCESS");
                    log_info("    KeyID: 0x%08" PRIx32, key_id);
                    
                    if (data_len > 4) {
                        log_warning("    Extra data in response (%d bytes):", data_len - 4);
                        esp_log_buffer_hex("Main App", data + 4, data_len - 4);
                    }
                } else {
                    log_warning("    Add password success but response data too short: %d bytes (expected at least 4)", data_len);
                    if (data_len > 0) {
                        log_info("    Response data:");
                        esp_log_buffer_hex("Main App", data, data_len);
                    }
                }
            } else {
                log_error("    Add password command: FAILED (error %d / 0x%02X)", result, result);
                // Error code meanings:
                // 240 (0xF0) có thể là: Memory full, Duplicate key, Invalid parameter, Permission denied, etc.
                // 252 (0xFC) = ERR_DUPLICATE (-4) as uint8_t
                if (result == 252 || result == 0xFC) {  // ERR_DUPLICATE (-4) as uint8_t
                    log_error("    Duplicate KeyID - KeyID already exists, try with different KeyID");
                    log_error("    Suggestion: Use a larger KeyID (e.g., 0x00002000, 0x00010000) or random KeyID");
                } else if (result == 240) {
                    log_error("    Error 240 (0xF0) - Possible reasons:");
                    log_error("      - Memory full (key storage limit reached)");
                    log_error("      - Duplicate KeyID (KeyID already exists)");
                    log_error("      - Invalid parameter (password format, length, etc.)");
                    log_error("      - Permission denied (need Admin permission)");
                    log_error("    Suggestion: Try with a different KeyID (e.g., 0x00000002)");
                } else if (result == 0xF4) {  // ERR_DUPLICATE_ID (-15) as uint8_t
                    log_error("    Duplicate KeyID - KeyID already exists, try with different KeyID");
                } else if (result == 0xF7) {  // ERR_MEMORY_FULL (-9) as uint8_t
                    log_error("    Memory full - Key storage limit reached");
                } else if (result == 0xF8) {  // ERR_INVALID_PARAM (-8) as uint8_t
                    log_error("    Invalid parameter - Check password format and length");
                } else if (result != 0) {
                    log_error("    Unknown error code 0x%02X (%d) - Check lock documentation or try different parameters", result, result);
                }
                if (data_len > 0) {
                    log_info("    Error response data:");
                    esp_log_buffer_hex("Main App", data, data_len > 16 ? 16 : data_len);
                }
            }
            break;
            
        case CMD_ADD_KEY:
            // Response format theo tài liệu: Result (1B), KeyType (1B), KeyID (4B, echo)
            // Nhưng từ log app (CMD 0x0D): Result (1B) + KeyID (4B BE) = 5 bytes
            // Có thể CMD 0x1E có format: Result (1B) + KeyType (1B) + KeyID (4B BE) = 6 bytes
            log_info("    *** CMD_ADD_KEY RESPONSE RECEIVED ***");
            log_info("    Result code: %d, Data length: %d", result, data_len);
            
            if (result == ERR_SUCCESS) {
                // Parse response: có thể là Result (1B) + KeyType (1B) + KeyID (4B BE) = 6 bytes
                // hoặc Result (1B) + KeyID (4B BE) = 5 bytes (như CMD 0x0D)
                if (data_len >= 5) {
                    uint8_t response_result = data[0];
                    uint32_t key_id;
                    uint8_t key_type = 0;
                    
                    if (data_len >= 6) {
                        // Format: Result (1B) + KeyType (1B) + KeyID (4B BE)
                        key_type = data[1];
                        key_id = (data[2] << 24) | (data[3] << 16) | (data[4] << 8) | data[5];
                        log_info("    Add key command: SUCCESS (response result=%d)", response_result);
                        log_info("    KeyType: %d (1=Password, 2=Card, 3=Fingerprint, 4=Offline Password, 5=Bluetooth)", key_type);
                    } else {
                        // Format: Result (1B) + KeyID (4B BE) - giống CMD 0x0D
                        key_id = (data[1] << 24) | (data[2] << 16) | (data[3] << 8) | data[4];
                        log_info("    Add key command: SUCCESS (response result=%d)", response_result);
                        log_info("    KeyType: Not provided in response (assuming Password=1)");
                        key_type = KEY_TYPE_PASSWORD;  // Assume password
                    }
                    
                    log_info("    KeyID: 0x%08" PRIx32, key_id);
                    
                    if (data_len > (data_len >= 6 ? 6 : 5)) {
                        log_warning("    Extra data in response (%d bytes):", data_len - (data_len >= 6 ? 6 : 5));
                        esp_log_buffer_hex("Main App", data + (data_len >= 6 ? 6 : 5), data_len - (data_len >= 6 ? 6 : 5));
                    }
                } else {
                    log_warning("    Add key success but response data too short: %d bytes (expected at least 5)", data_len);
                    if (data_len > 0) {
                        log_info("    Response data:");
                        esp_log_buffer_hex("Main App", data, data_len);
                    }
                }
            } else {
                log_error("    Add key command: FAILED (error %d / 0x%02X)", result, result);
                // Error code meanings:
                // 240 (0xF0) có thể là: Memory full, Duplicate key, Invalid parameter, Permission denied, etc.
                if (result == 240) {
                    log_error("    Error 240 (0xF0) - Possible reasons:");
                    log_error("      - Memory full (key storage limit reached)");
                    log_error("      - Duplicate KeyID (KeyID 0x00000001 already exists)");
                    log_error("      - Invalid parameter (password format, length, etc.)");
                    log_error("      - Permission denied (need Admin permission)");
                    log_error("    Suggestion: Try with a different KeyID (e.g., 0x00000002)");
                } else if (result == 0xF4) {  // ERR_DUPLICATE_ID (-15) as uint8_t
                    log_error("    Duplicate KeyID - KeyID already exists, try with different KeyID");
                } else if (result == 0xF7) {  // ERR_MEMORY_FULL (-9) as uint8_t
                    log_error("    Memory full - Key storage limit reached");
                } else if (result == 0xF8) {  // ERR_INVALID_PARAM (-8) as uint8_t
                    log_error("    Invalid parameter - Check password format and length");
                } else if (result != 0) {
                    log_error("    Unknown error code - Check lock documentation or try different parameters");
                }
                if (data_len > 0) {
                    log_info("    Error response data:");
                    esp_log_buffer_hex("Main App", data, data_len > 16 ? 16 : data_len);
                }
            }
            break;
            
        case CMD_SET_VOLUME_LANG:
            if (result == ERR_SUCCESS) {
                log_info("    Set volume/lang command: SUCCESS");
            } else {
                log_error("    Set volume/lang command: FAILED (error %d)", result);
            }
            break;
            
        case CMD_READ_VOLUME:
            if (result == ERR_SUCCESS && data_len >= 2) {
                uint8_t volume = data[0];
                uint8_t language = data[1];
                log_info("    Read volume command: SUCCESS - Volume=%d, Language=%d", volume, language);
            } else {
                log_error("    Read volume command: FAILED (error %d, data_len=%d)", result, data_len);
            }
            break;
            
        case CMD_ADD_LOCAL_KEY:
            // Response format: Result (1B): 0 = bắt đầu enroll thành công
            log_info("    *** CMD_ADD_LOCAL_KEY RESPONSE RECEIVED ***");
            log_info("    Result code: %d, Data length: %d", result, data_len);
            
            if (result == ERR_SUCCESS) {
                log_info("    Add local key command: SUCCESS - Enroll process started");
                log_info("    Waiting for enroll progress (CMD 0x8F) and result (CMD 0x93)...");
            } else {
                log_error("    Add local key command: FAILED (error %d / 0x%02X)", result, result);
                if (result == 0xF4) {  // ERR_DUPLICATE_ID (-15) as uint8_t
                    log_error("    Duplicate KeyID - KeyID already exists, try with different KeyID");
                } else if (result == 0xF7) {  // ERR_MEMORY_FULL (-9) as uint8_t
                    log_error("    Memory full - Key storage limit reached");
                } else if (result == 0xF8) {  // ERR_INVALID_PARAM (-8) as uint8_t
                    log_error("    Invalid parameter - Check key type (must be 2=Card or 3=Fingerprint)");
                } else if (result != 0) {
                    log_error("    Unknown error code 0x%02X (%d) - Check lock documentation", result, result);
                }
                if (data_len > 0) {
                    log_info("    Error response data:");
                    esp_log_buffer_hex("Main App", data, data_len > 16 ? 16 : data_len);
                }
            }
            break;
            
        case CMD_SYNC_TIME:
            log_info("    *** CMD_SYNC_TIME RESPONSE RECEIVED ***");
            log_info("    Result code: %d (0x%02X)", result, result);
            if (result == ERR_SUCCESS) {
                log_info("    Time sync: SUCCESS - Lock time synchronized");
            } else {
                log_error("    Time sync: FAILED (error %d / 0x%02X)", result, result);
            }
            if (data_len > 0) {
                log_info("    Sync time response data (%d bytes):", data_len);
                esp_log_buffer_hex("Main App", data, data_len > 16 ? 16 : data_len);
            }
            break;
            
        case CMD_SET_MOTOR_PARAMS:
            log_info("    *** CMD_SET_MOTOR_PARAMS RESPONSE RECEIVED ***");
            log_info("    Result code: %d (0x%02X)", result, result);
            if (result == ERR_SUCCESS) {
                log_info("    Set motor params: SUCCESS - Motor parameters updated");
            } else {
                log_error("    Set motor params: FAILED (error %d / 0x%02X)", result, result);
            }
            if (data_len > 0) {
                log_info("    Motor params response data (%d bytes):", data_len);
                esp_log_buffer_hex("Main App", data, data_len > 16 ? 16 : data_len);
            }
            break;
            
        case CMD_UNBIND:
            log_info("    *** CMD_UNBIND RESPONSE RECEIVED ***");
            log_info("    Result code: %d (0x%02X)", result, result);
            if (result == ERR_SUCCESS) {
                log_info("    Unbind command: SUCCESS - Device unbound");
            } else {
                log_error("    Unbind command: FAILED (error %d / 0x%02X)", result, result);
            }
            if (data_len > 0) {
                log_info("    Unbind response data (%d bytes):", data_len);
                esp_log_buffer_hex("Main App", data, data_len > 16 ? 16 : data_len);
            }
            break;
            
        case CMD_HEARTBEAT:
            // Heartbeat response - thường không có data hoặc có data ngắn
            log_info("    *** CMD_HEARTBEAT RESPONSE RECEIVED ***");
            log_info("    Result code: %d (0x%02X)", result, result);
            if (result == ERR_SUCCESS) {
                log_info("    Heartbeat: SUCCESS - Lock is alive and responding");
            } else {
                log_warning("    Heartbeat: FAILED or WARNING (result=%d)", result);
            }
            if (data_len > 0) {
                log_info("    Heartbeat data (%d bytes):", data_len);
                esp_log_buffer_hex("Main App", data, data_len > 32 ? 32 : data_len);
            } else {
                log_info("    Heartbeat: No additional data (normal)");
            }
            break;
            
        case CMD_NOTIFICATION_EVENT:
            // Đây là event notification từ lock (Type=0x01), không phải response
            log_info("    Event notification received: CMD=0x%02X, Data length: %d", command, data_len);
            if (data_len > 0) {
                log_info("    Event data:");
                esp_log_buffer_hex("Main App", data, data_len > 16 ? 16 : data_len);
            }
            // Có thể xử lý event cụ thể ở đây (ví dụ: lock status change, etc.)
            break;
            
        case 0x85:
            // Event notification về add key (có thể là async notification)
            log_info("    *** EVENT 0x85 - Add Key Notification ***");
            log_info("    Result code: %d, Data length: %d", result, data_len);
            if (data_len >= 5) {
                // Parse notification data: KeyType (1B) + KeyID (4B, BE) + other data
                uint8_t key_type = data[0];
                uint32_t key_id = (data[1] << 24) | (data[2] << 16) | (data[3] << 8) | data[4];
                
                log_info("    KeyType: %d (1=Password, 2=Card, 3=Fingerprint, 4=Offline Password, 5=Bluetooth)", key_type);
                log_info("    KeyID: 0x%08" PRIx32, key_id);
                
                if (data_len > 5) {
                    log_info("    Additional notification data (%d bytes):", data_len - 5);
                    esp_log_buffer_hex("Main App", data + 5, data_len - 5);
                }
                
                // Nếu có KeyID và KeyType, có thể là notification thành công
                if (key_type == KEY_TYPE_PASSWORD && key_id > 0) {
                    log_info("    Password key added successfully via notification (KeyID: 0x%08" PRIx32 ")", key_id);
                }
            } else {
                log_warning("    Event 0x85 data too short: %d bytes (expected at least 5)", data_len);
                if (data_len > 0) {
                    log_info("    Event data:");
                    esp_log_buffer_hex("Main App", data, data_len);
                }
            }
            break;
            
        case 0x8F:
            // CMD 0x8F – Fingerprint Enroll Progress (notify từ khóa)
            // Payload: RequestSeq (4B, BE) + TotalPressCount (1B) + SuccessPressCount (1B)
            log_info("    *** EVENT 0x8F - Fingerprint Enroll Progress ***");
            log_info("    Result code: %d, Data length: %d", result, data_len);
            if (data_len >= 6) {
                uint32_t request_seq = (data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3];
                uint8_t total_press_count = data[4];
                uint8_t success_press_count = data[5];
                
                log_info("    RequestSeq: 0x%08" PRIx32, request_seq);
                log_info("    TotalPressCount: %d", total_press_count);
                log_info("    SuccessPressCount: %d", success_press_count);
                log_info("    Progress: %d/%d (%.1f%%)", success_press_count, total_press_count, 
                         total_press_count > 0 ? (100.0f * success_press_count / total_press_count) : 0.0f);
                log_info("    Instruction: Place finger %d/%d", success_press_count + 1, total_press_count);
            } else {
                log_warning("    Event 0x8F data too short: %d bytes (expected at least 6)", data_len);
                if (data_len > 0) {
                    log_info("    Event data:");
                    esp_log_buffer_hex("Main App", data, data_len);
                }
            }
            break;
            
        case 0x93:
            // CMD 0x93 – Local Enroll Result (notify từ khóa)
            // Format thực tế từ lock: có thể khác với tài liệu
            // Từ log: data_len=5 bytes: 00 00 00 02 f6
            // Có thể là: RequestSeq (4B) + ResultCode/KeyID_part (1B)
            log_info("    *** EVENT 0x93 - Local Enroll Result ***");
            log_info("    Result code: %d, Data length: %d", result, data_len);
            
            if (data_len >= 5) {
                // Parse format đơn giản: RequestSeq (4B) + ResultCode (1B)
                uint32_t request_seq = (data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3];
                uint8_t result_code = data[4];  // 0 = thành công, các mã âm khác = lỗi
                
                log_info("    RequestSeq: 0x%08" PRIx32 " (%" PRIu32 ")", request_seq, request_seq);
                log_info("    ResultCode: %d (0x%02X)", result_code, result_code);
                
                if (result_code == 0) {
                    log_info("    *** ENROLL SUCCESS ***");
                    log_info("    Enroll process completed successfully");
                } else {
                    // Convert unsigned to signed if needed
                    int8_t signed_result = result_code > 127 ? result_code - 256 : result_code;
                    log_error("    *** ENROLL FAILED ***");
                    log_error("    Error code: %d (0x%02X)", signed_result, result_code);
                    if (signed_result == ERR_USER_CANCEL) {
                        log_error("    User canceled enroll");
                    } else if (signed_result == ERR_REMOTE_CANCEL) {
                        log_error("    Remote canceled enroll (via CMD 0x10)");
                    } else if (signed_result == ERR_NOT_SUPPORTED) {
                        log_error("    Feature not supported - Lock may not support fingerprint enroll");
                        log_error("    Suggestion: Try with KeyType=Card (2) instead of Fingerprint (3)");
                    } else if (signed_result == ERR_INVALID_PARAM) {
                        log_error("    Invalid parameter - Check KeyType, KeyID, or other parameters");
                    } else if (signed_result == ERR_MEMORY_FULL) {
                        log_error("    Memory full - Key storage limit reached");
                    } else {
                        log_error("    Unknown error - Check lock documentation");
                        log_error("    Common errors: -10=NotSupported, -8=InvalidParam, -9=MemoryFull");
                    }
                }
                
                // Nếu có thêm data (format đầy đủ hơn)
                if (data_len >= 12) {
                    // Format đầy đủ: RequestSeq (4B) + ResultCode (1B) + EnrolledKeyID (4B) + KeyType (1B) + TemplateLen (2B)
                    uint32_t enrolled_key_id = (data[5] << 24) | (data[6] << 16) | (data[7] << 8) | data[8];
                    uint8_t key_type = data[9];
                    uint16_t template_len = (data[10] << 8) | data[11];
                    
                    log_info("    EnrolledKeyID: 0x%08" PRIx32, enrolled_key_id);
                    log_info("    KeyType: %d (1=Password, 2=Card, 3=Fingerprint, 4=Offline Password, 5=Bluetooth)", key_type);
                    log_info("    TemplateLen: %d bytes", template_len);
                    
                    if (result_code == 0 && template_len > 0 && data_len >= 12 + template_len) {
                        log_info("    Template data (%d bytes):", template_len);
                        esp_log_buffer_hex("Main App", data + 12, template_len > 32 ? 32 : template_len);
                        if (template_len > 32) {
                            log_info("    ... (truncated, total %d bytes)", template_len);
                        }
                    }
                    
                    if (data_len > 12 + template_len) {
                        log_warning("    Extra data in notification (%d bytes):", data_len - 12 - template_len);
                        esp_log_buffer_hex("Main App", data + 12 + template_len, data_len - 12 - template_len);
                    }
                } else if (data_len > 5) {
                    log_info("    Additional data (%d bytes):", data_len - 5);
                    esp_log_buffer_hex("Main App", data + 5, data_len - 5);
                }
            } else {
                log_warning("    Event 0x93 data too short: %d bytes (expected at least 5)", data_len);
                if (data_len > 0) {
                    log_info("    Event data:");
                    esp_log_buffer_hex("Main App", data, data_len);
                }
            }
            break;
            
        default:
            log_info("    Unknown command response: 0x%02X", command);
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
        case BLE_LOCK_STATE_DISCONNECTED:
            log_info("Lock state: DISCONNECTED");
            lock_connected = false;
            lock_connecting = false;
            unlock_command_sent = false;  // Reset flag để có thể gửi lại khi connect mới
            break;
        case BLE_LOCK_STATE_ERROR:
            log_error("Lock state: ERROR");
            lock_connected = false;
            lock_connecting = false;
            break;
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
    
    // Filter: Chỉ xử lý thiết bị có MAC target
    static const uint8_t target_mac[6] = TARGET_LOCK_MAC;
    if (memcmp(bda, target_mac, 6) != 0) {
        return; // Bỏ qua các thiết bị khác
    }
    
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
    
    // Tự động kết nối với khóa nếu chưa kết nối
    // Chỉ kết nối nếu RSSI tốt (>= -80 dBm) và chưa đang kết nối/đã kết nối
    if (!lock_connecting && !lock_connected && rssi >= -80) {
        log_info("    Attempting to connect to lock (RSSI: %d dBm)...", rssi);
        lock_connecting = true;
        
        // Dừng scan để kết nối
        BLE_stopScanning();
        
        // Đợi một chút để đảm bảo scan đã dừng và GATTC interface sẵn sàng
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        
        // Kết nối với khóa
        unlock_command_sent = false;  // Reset flag khi bắt đầu connect mới
        esp_err_t ret = BLE_LockClient_connect(bda);
        if (ret != ESP_OK) {
            log_error("    Failed to initiate connection: %s", esp_err_to_name(ret));
            lock_connecting = false;
            // Có thể retry sau, nên không dừng scan task
        } else {
            log_info("    Connection initiated, waiting for result...");
        }
    } else if (lock_connecting || lock_connected) {
        log_debug("    Lock already connecting/connected, skipping...");
    } else if (rssi < -80) {
        log_debug("    RSSI too weak (%d dBm), skipping connection", rssi);
    }
}
#endif

/*******************************************************************************
 * BLE Lock Control from W_SWITCH
 * Hàm này được gọi từ SMT_Protocol khi nhận W_SWITCH để điều khiển khóa
 ******************************************************************************/

// Task để đợi kết nối và gửi lệnh unlock khi nhận W_SWITCH
static void wait_lock_connect_and_unlock_task(void *pvParameters)
{
    log_info("Waiting for lock connection (triggered by W_SWITCH)...");
    
    // Đợi tối đa 30 giây để kết nối
    uint32_t waitStartTime = xTaskGetTickCount();
    const uint32_t maxWaitTime = 30000 / portTICK_PERIOD_MS;
    
    while (xTaskGetTickCount() - waitStartTime < maxWaitTime) {
        if (BLE_LockClient_getState() == BLE_LOCK_STATE_CONNECTED) {
            log_info("Lock connected! Sending unlock command...");
            vTaskDelay(2000 / portTICK_PERIOD_MS);  // Đợi connection ổn định
            
            unlock_command_sent = false;  // Reset để có thể gửi
            xTaskCreate(send_unlock_command_task, "send_unlock_key", 4096, NULL, 5, NULL);
            vTaskDelete(NULL);
            return;
        }
        vTaskDelay(500 / portTICK_PERIOD_MS);
    }
    
    log_error("Timeout waiting for lock connection (W_SWITCH trigger)");
    vTaskDelete(NULL);
}

extern "C" {
    void trigger_lock_control_from_wswitch(uint8_t state);
    void handle_f_cronjob_setting(cJSON *json_data);
}

// Hàm parse PASS string: "234534,0,0" hoặc "234534,17888777,17888788"
// Format: "password,valid_from,valid_to"
static bool parse_pass_string(const char *pass_str, char *password, uint32_t *valid_from, uint32_t *valid_to)
{
    if (pass_str == NULL || password == NULL || valid_from == NULL || valid_to == NULL) {
        log_error("parse_pass_string: Invalid parameters");
        return false;
    }
    
    // Copy string để parse (strtok sẽ modify string)
    char *pass_copy = (char *)malloc(strlen(pass_str) + 1);
    if (pass_copy == NULL) {
        log_error("parse_pass_string: malloc failed");
        return false;
    }
    strcpy(pass_copy, pass_str);
    
    // Parse password (6 ký tự đầu)
    char *token = strtok(pass_copy, ",");
    if (token == NULL || strlen(token) != 6) {
        log_error("parse_pass_string: Invalid password format (must be 6 digits)");
        free(pass_copy);
        return false;
    }
    
    // Validate password chỉ chứa số
    for (int i = 0; i < 6; i++) {
        if (token[i] < '0' || token[i] > '9') {
            log_error("parse_pass_string: Password must contain only digits");
            free(pass_copy);
            return false;
        }
    }
    
    strncpy(password, token, 6);
    password[6] = '\0';
    
    // Parse valid_from
    token = strtok(NULL, ",");
    if (token == NULL) {
        log_error("parse_pass_string: Missing valid_from");
        free(pass_copy);
        return false;
    }
    uint64_t valid_from_raw = strtoull(token, NULL, 10);
    // Nếu timestamp > 2^31 (2147483648), có thể là milliseconds, convert sang seconds
    if (valid_from_raw > 2147483648ULL) {
        *valid_from = (uint32_t)(valid_from_raw / 1000);
        log_info("parse_pass_string: valid_from converted from milliseconds: %llu -> %" PRIu32, 
                 valid_from_raw, *valid_from);
    } else {
        *valid_from = (uint32_t)valid_from_raw;
    }
    
    // Parse valid_to
    token = strtok(NULL, ",");
    if (token == NULL) {
        log_error("parse_pass_string: Missing valid_to");
        free(pass_copy);
        return false;
    }
    uint64_t valid_to_raw = strtoull(token, NULL, 10);
    // Nếu timestamp > 2^31 (2147483648), có thể là milliseconds, convert sang seconds
    if (valid_to_raw > 2147483648ULL) {
        *valid_to = (uint32_t)(valid_to_raw / 1000);
        log_info("parse_pass_string: valid_to converted from milliseconds: %llu -> %" PRIu32, 
                 valid_to_raw, *valid_to);
    } else {
        *valid_to = (uint32_t)valid_to_raw;
    }
    
    free(pass_copy);
    
    log_info("parse_pass_string: Password=%s, ValidFrom=%" PRIu32 ", ValidTo=%" PRIu32, 
             password, *valid_from, *valid_to);
    return true;
}

// Hàm xử lý CARD command: thêm/xóa card
static void handle_card_command(cJSON *json_data)
{
    if (json_data == NULL) {
        log_error("handle_card_command: json_data is NULL");
        return;
    }
    
    log_info("*** CARD command received ***");
    
    // Parse CARD: "1" hoặc 1 để thêm, "0" hoặc 0 để xóa
    cJSON *card_item = cJSON_GetObjectItem(json_data, "CARD");
    int card_action = 0;  // 0 = xóa, 1 = thêm
    
    if (card_item != NULL) {
        if (cJSON_IsNumber(card_item)) {
            card_action = card_item->valueint;
        } else if (cJSON_IsString(card_item)) {
            card_action = (strcmp(card_item->valuestring, "1") == 0) ? 1 : 0;
        }
        log_info("CARD: %d (%s)", card_action, card_action == 1 ? "ADD" : "DELETE");
    } else {
        log_warning("CARD field not found, defaulting to 0 (DELETE)");
    }
    
    if (card_action == 1) {
        // Thêm card - sử dụng send_add_local_key_task với KEY_TYPE_CARD
        log_info("Adding card to lock...");
        
        ble_lock_state_t current_state = BLE_LockClient_getState();
        
        if (current_state == BLE_LOCK_STATE_CONNECTED) {
            log_info("Lock already connected, sending add local key (card) command...");
            xTaskCreate(send_add_local_key_task, "send_add_local_key", 4096, NULL, 5, NULL);
        } else if (current_state == BLE_LOCK_STATE_DISCONNECTED && !lock_connecting) {
            log_info("Lock not connected, starting scan to find and connect...");
            lock_connecting = false;
            lock_connected = false;
            unlock_command_sent = false;
            
            if (!BLE_isScanning()) {
                BLE_startScanning(10);
                log_info("BLE scan started, waiting for lock to be found...");
            }
            // Khi kết nối thành công, sẽ gửi add_local_key (default behavior)
        } else if (lock_connecting) {
            log_info("Lock connection in progress, will send add card command after connection");
        } else {
            log_warning("Lock in unknown state: %d, cannot add card", current_state);
        }
    } else {
        log_info("DELETE card action (CARD=0) - Not implemented yet");
        // TODO: Implement delete key command
    }
}

// Hàm xử lý PASS command: thêm password
static void handle_pass_command(cJSON *json_data)
{
    if (json_data == NULL) {
        log_error("handle_pass_command: json_data is NULL");
        return;
    }
    
    log_info("*** PASS command received ***");
    
    // Parse PASS: "252525,0,0" hoặc "363636,1763623320000,1763623800000"
    cJSON *pass_item = cJSON_GetObjectItem(json_data, "PASS");
    if (pass_item == NULL || !cJSON_IsString(pass_item)) {
        log_error("PASS field not found or invalid");
        return;
    }
    
    const char *pass_str = pass_item->valuestring;
    log_info("PASS string: %s", pass_str);
    
    // Parse PASS string
    if (!parse_pass_string(pass_str, password_from_mqtt, &valid_from_mqtt, &valid_to_mqtt)) {
        log_error("Failed to parse PASS string");
        return;
    }
    
    log_info("Adding password: %s (ValidFrom=%" PRIu32 ", ValidTo=%" PRIu32 ")", 
             password_from_mqtt, valid_from_mqtt, valid_to_mqtt);
    
    // Kiểm tra trạng thái kết nối
    ble_lock_state_t current_state = BLE_LockClient_getState();
    
    if (current_state == BLE_LOCK_STATE_CONNECTED) {
        // Đã kết nối, gửi lệnh add key ngay
        log_info("Lock already connected, sending add key command...");
        add_key_requested_from_mqtt = false;  // Reset flag (không cần vì đã kết nối)
        xTaskCreate(send_add_key_from_mqtt_task, "send_add_key_mqtt", 4096, NULL, 5, NULL);
    } else if (current_state == BLE_LOCK_STATE_DISCONNECTED && !lock_connecting) {
        // Chưa kết nối, cần scan và kết nối trước
        log_info("Lock not connected, starting scan to find and connect...");
        
        // Set flag để khi kết nối thành công, lock_response_callback sẽ gửi add key
        add_key_requested_from_mqtt = true;
        
        // Reset flags
        lock_connecting = false;
        lock_connected = false;
        unlock_command_sent = false;  // Reset để có thể gửi command sau khi kết nối
        
        // Start scanning để tìm lock
        if (!BLE_isScanning()) {
            BLE_startScanning(10);  // Scan 10 giây
            log_info("BLE scan started, waiting for lock to be found...");
        } else {
            log_info("BLE scan already in progress, waiting for lock...");
        }
        
        // Khi kết nối thành công, lock_response_callback sẽ kiểm tra add_key_requested_from_mqtt
        // và gửi add key command thay vì add_local_key
    } else if (lock_connecting) {
        log_info("Lock connection in progress, will send add key command after connection");
        // Set flag để khi kết nối thành công, lock_response_callback sẽ gửi add key
        add_key_requested_from_mqtt = true;
        unlock_command_sent = false;  // Reset để có thể gửi command sau khi kết nối
    } else {
        log_warning("Lock in unknown state: %d, cannot add key", current_state);
        add_key_requested_from_mqtt = false;  // Reset flag nếu state không hợp lệ
    }
}

// Hàm xử lý UNLOCK command: mở khóa
static void handle_unlock_command(cJSON *json_data)
{
    if (json_data == NULL) {
        log_error("handle_unlock_command: json_data is NULL");
        return;
    }
    
    log_info("*** UNLOCK command received ***");
    
    // Parse UNLOCK: "1" hoặc 1 để mở, "0" hoặc 0 để đóng
    cJSON *unlock_item = cJSON_GetObjectItem(json_data, "UNLOCK");
    int unlock_action = 0;  // 0 = đóng, 1 = mở
    
    if (unlock_item != NULL) {
        if (cJSON_IsNumber(unlock_item)) {
            unlock_action = unlock_item->valueint;
        } else if (cJSON_IsString(unlock_item)) {
            unlock_action = (strcmp(unlock_item->valuestring, "1") == 0) ? 1 : 0;
        }
        log_info("UNLOCK: %d (%s)", unlock_action, unlock_action == 1 ? "OPEN" : "CLOSE");
    } else {
        log_warning("UNLOCK field not found, defaulting to 0 (CLOSE)");
    }
    
    if (unlock_action == 1) {
        // Mở khóa
        log_info("UNLOCK=1, triggering unlock...");
        trigger_lock_control_from_wswitch(1);
    } else {
        // Đóng khóa (UNLOCK = 0)
        log_info("UNLOCK=0, no unlock action");
    }
}

// Hàm xử lý f_cronjob_setting từ MQTT - format mới: {"d":{"total":0,"sch":[{"e":1,"j":"{...}"}]}}
void handle_f_cronjob_setting(cJSON *json_data)
{
    if (json_data == NULL) {
        log_error("handle_f_cronjob_setting: json_data is NULL");
        return;
    }
    
    log_info("*** f_cronjob_setting received ***");
    
    // Kiểm tra format mới: có "sch" array
    cJSON *sch_array = cJSON_GetObjectItem(json_data, "sch");
    if (sch_array != NULL && cJSON_IsArray(sch_array)) {
        // Format mới: parse từng item trong sch array
        int sch_size = cJSON_GetArraySize(sch_array);
        log_info("Found %d schedule items", sch_size);
        
        for (int i = 0; i < sch_size; i++) {
            cJSON *sch_item = cJSON_GetArrayItem(sch_array, i);
            if (sch_item == NULL) continue;
            
            // Lấy field "j" chứa JSON string
            cJSON *j_item = cJSON_GetObjectItem(sch_item, "j");
            if (j_item == NULL || !cJSON_IsString(j_item)) {
                log_warning("Schedule item %d: 'j' field not found or invalid", i);
                continue;
            }
            
            const char *json_str = j_item->valuestring;
            log_info("Schedule item %d: JSON string: %s", i, json_str);
            
            // Parse JSON string
            cJSON *command_json = cJSON_Parse(json_str);
            if (command_json == NULL) {
                log_error("Failed to parse JSON string: %s", json_str);
                continue;
            }
            
            // Kiểm tra loại command
            if (cJSON_HasObjectItem(command_json, "CARD")) {
                handle_card_command(command_json);
            } else if (cJSON_HasObjectItem(command_json, "PASS")) {
                handle_pass_command(command_json);
            } else if (cJSON_HasObjectItem(command_json, "UNLOCK")) {
                handle_unlock_command(command_json);
            } else {
                log_warning("Unknown command in schedule item %d", i);
            }
            
            cJSON_Delete(command_json);
        }
    } else {
        // Format cũ: trực tiếp có CARD, PASS, UnLock
        log_info("Using old format (direct CARD/PASS/UnLock)");
        
        if (cJSON_HasObjectItem(json_data, "CARD")) {
            handle_card_command(json_data);
        }
        if (cJSON_HasObjectItem(json_data, "PASS")) {
            handle_pass_command(json_data);
        }
        if (cJSON_HasObjectItem(json_data, "UnLock") || cJSON_HasObjectItem(json_data, "UNLOCK")) {
            handle_unlock_command(json_data);
        }
    }
}

void trigger_lock_control_from_wswitch(uint8_t state)
{
    log_info("*** W_SWITCH received - Triggering lock control (state=%d) ***", state);
    
    // Nếu state = 0, không làm gì (tắt)
    // Nếu state = 1, mở khóa
    if (state == 0) {
        log_info("W_SWITCH state=0 (OFF), no action needed");
        unlock_requested_from_wswitch = false;  // Reset flag
        return;
    }
    
    // Set flag để biết unlock được yêu cầu từ W_SWITCH
    unlock_requested_from_wswitch = true;
    
    // Kiểm tra trạng thái kết nối
    ble_lock_state_t current_state = BLE_LockClient_getState();
    
    if (current_state == BLE_LOCK_STATE_CONNECTED) {
        // Đã kết nối, gửi lệnh unlock ngay
        log_info("Lock already connected, sending unlock command...");
        unlock_command_sent = false;  // Reset để có thể gửi lại
        xTaskCreate(send_unlock_command_task, "send_unlock_key", 4096, NULL, 5, NULL);
    } else if (current_state == BLE_LOCK_STATE_DISCONNECTED && !lock_connecting) {
        // Chưa kết nối, cần scan và kết nối trước
        log_info("Lock not connected, starting scan to find and connect...");
        
        // Reset flags
        lock_connecting = false;
        lock_connected = false;
        unlock_command_sent = false;
        
        // Start scanning để tìm lock
        if (!BLE_isScanning()) {
            BLE_startScanning(10);  // Scan 10 giây
            log_info("BLE scan started, waiting for lock to be found...");
        } else {
            log_info("BLE scan already in progress, waiting for lock...");
        }
        
        // Tạo task để đợi kết nối và gửi lệnh unlock
        // Khi kết nối thành công, lock_response_callback sẽ kiểm tra unlock_requested_from_wswitch
        // và gửi unlock command thay vì add_local_key
        xTaskCreate(wait_lock_connect_and_unlock_task, "wait_lock_connect", 4096, NULL, 3, NULL);
        
    } else if (lock_connecting) {
        log_info("Lock connection in progress, will send unlock command after connection");
        unlock_command_sent = false;  // Reset để gửi sau khi kết nối
        // Khi kết nối thành công, lock_response_callback sẽ kiểm tra unlock_requested_from_wswitch
        // và gửi unlock command
    } else {
        log_warning("Lock in unknown state: %d", current_state);
        unlock_requested_from_wswitch = false;  // Reset flag nếu state không hợp lệ
    }
}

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
                    log_info("Looking for lock MAC: A4:C1:38:E1:EC:4D");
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
        // IR processing disabled - skip all IR state handling
        /*
        switch (irState)
        {
            case STATE_IR_NONE:
            {
                irState = STATE_IR_TX;
                // printf("Change To IR TX\n");
                vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);
                break;
            }
            case STATE_IR_RX:
            {
                size_t rx_size = 0;
                rmt_item32_t* item = (rmt_item32_t*) xRingbufferReceive(rb, &rx_size, TIME_TASK_DELAY/portTICK_PERIOD_MS);
                raw_pul_t raw_test = {NULL, 0};

                if (item) 
                {
                    printf("RMT RX: size %d\n", rx_size/2);
                    if (rx_size/2 <= 10)
                    {
                        printf("Ignore For Noise\n");
                        vRingbufferReturnItem(rb, (void*) item);
                        break;
                    }
                    raw_test.len = 0;    
                    raw_test.buf = (uint16_t*)malloc(sizeof(uint16_t)*MAX_PULSE_U16_LEN_BUFFER); 
                    if (raw_test.buf == NULL)    
                    {
                        log_error("Pulse IR Malloc Fail");
                        vRingbufferReturnItem(rb, (void*) item);
                        break;
                    }

                    for (int i = 0; i< rx_size/4; i++)
                    {
                        uint16_t mark_us = 0, space_us = 0;
                        mark_us = (uint32_t)(item[i].duration0) * 10 / RMT_TICK_10_US;
                        space_us = (uint32_t)(item[i].duration1) * 10 / RMT_TICK_10_US;

                        if (isLearningIr)
                        {
                            printf("Item %4d: +%5d, -%5d\n", i, mark_us, space_us);
                        }
                        if (rx_size/2 > MAX_PULSE_U16_LEN_BUFFER)
                        {
                            continue;
                        }
                        raw_test.buf[raw_test.len] = mark_us;
                        raw_test.buf[raw_test.len +1] = space_us;
                        raw_test.len += 2; 
                    }

                    vRingbufferReturnItem(rb, (void*) item);
                    if (raw_test.len > 10)
                    {
                        irDecodeData_t decode = irRemoteLib_decodeTest((uint16_t*)raw_test.buf, raw_test.len);

                        if (isLearningIr)
                        {
                            if (isLearningIr) 
                            {
                                remoteControl_logReturnLearn(decode);
                                remoteControl_learnReturnCode((uint16_t*)raw_test.buf, raw_test.len);
                                remoteControl_updateMode(false);
                            }
                            isLearningIr = false;
                        }
                        free(raw_test.buf);
                        raw_test.len = 0;
                        break;
                    }
                    free(raw_test.buf);
                    raw_test.len = 0;               
                } 
                else 
                {
                    if (isLearningIr)
                    {
                        timeoutCnt++;
                        if (timeoutCnt%2) Out_setLedColor(COLOR_PINK);
                        else Out_setLedColor(COLOR_NONE);
                        printf("%d\n",100-timeoutCnt);
                    }
                    else 
                    {
                        if (timeoutCnt > 0)
                        {
                            Out_setLedColor(COLOR_NONE);
                        }
                        timeoutCnt = 0;
                    }

                    if ((isLearningIr) && (timeoutCnt >= 100)) 
                    {
                        if (isLearningIr)
                        {
                            remoteControl_learnReturnCode(NULL, 0);
                            remoteControl_updateMode(false);
                            isLearningIr = false;
                        }
                        timeoutCnt = 0;
                        if (raw_test.buf != NULL)
                        {
                            free(raw_test.buf);
                            raw_test.len = 0;
                        }
                        break;
                    }
                }
                if (irRecording && !isLearningIr)
                {
                    rmt_stopTxOrRx(false);
                    irState = STATE_IR_TX;
                    printf("Change To IR TX\n");
                    irRecording = false;
                    needStopSendToRecord = false;
                }
                break;
            }
            case STATE_IR_TX:
            {
                if (irSending)
                {
                    for(uint8_t i = 0; i < 4; i++)
                    {
                        Out_setLedColor(COLOR_PINK);
                        vTaskDelay(30/portTICK_PERIOD_MS);
                        Out_setLedColor(COLOR_NONE);
                        vTaskDelay(30/portTICK_PERIOD_MS);
                    }
                    irSending = false;
                }
                if (isLearningIr)
                {
                    if (!needStopSendToRecord)
                    {
                        rmt_stopTxOrRx(true);
                        vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);
                        IRrecord_start();
                        needStopSendToRecord = true;
                    }

                    if (rmt_get_ringbuf_handle(RMT_RX_CHANNEL, &rb) == ESP_OK)
                    {
                        printf("Change To IR RX\n");
                        irState = STATE_IR_RX;
                        rmt_rx_start(RMT_RX_CHANNEL, 1);
                        irRecording = true;
                        irSending = false;
                    }
                }
                vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);
                break;
            }
            default:
                break;
        }
        */

        // khi có mạng sẽ cập nhật thời gian online,start cron job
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

        // IR command timeout handling disabled - IR feature not used
        /*
        // sau khi lệnh IR được bắt đầu,sau 2s nếu lệnh không đc thực hiện sẽ cho lệnh tiếp theo bắt đầu
        if (checkStateIrSendCmd) 
        {
            if (timeOutIrSendCmd == 0) timeOutIrSendCmd = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeOutIrSendCmd) > TIME_OUT_IR_SEND)
            {
                checkStateIrSendCmd = false;
                timeOutIrSendCmd = 0;
            }
        }
        */
        
        // Add delay to prevent task from consuming too much CPU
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
                    // gửi trạng thái update info normal node
                    // log_warning("=============>gửi trạng thái update info normal node");
                    // khi wifi wake up để OTA và trạng thái xác nhận từ server chưa kết thúc thì không check điều kiện offline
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
                    // IR and Voice features removed
                    // update IR local setting
                    // remoteControl_reportAllSettingIrLocal();
                    // update voice local setting
                    // voiceAuto_reportAllSetting();   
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
    
    // Đảm bảo BLE được khởi tạo trước khi khởi tạo BLE Lock Client
    // BLE Lock Client cần BLE thông thường để scan và kết nối, ngay cả khi BLE Mesh đang được sử dụng
    if (!BLE_isInitialized()) {
        log_info("BLE not initialized yet, initializing BLE for Lock Client...");
        // Gọi BLE_init() trực tiếp - nó sẽ kiểm tra bleMesh_inited và return nếu đã có
        // Nhưng nếu BLE Mesh chưa khởi tạo BLE, thì BLE_init() sẽ khởi tạo
        BLE_init();
        
        // Nếu vẫn chưa được khởi tạo (có thể do BLE Mesh đã khởi tạo nhưng không set ble_inited),
        // thì đợi một chút để BLE Mesh hoàn thành khởi tạo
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
        
        // Set communication key vì khóa đã được activate bởi app
        // Communication key: "1234567891234567" (16 bytes ASCII)
        uint8_t comm_key[16] = {'1', '2', '3', '4', '5', '6', '7', '8', 
                                '9', '1', '2', '3', '4', '5', '6', '7'};
        ret = BLE_LockClient_setCommKey(comm_key, true);  // is_activated = true
        if (ret == ESP_OK) {
            log_info("Communication key set successfully - device is already activated");
        } else {
            log_error("Failed to set communication key: %s", esp_err_to_name(ret));
        }
        
        // Tạo task heartbeat (tăng stack size để tránh overflow)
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