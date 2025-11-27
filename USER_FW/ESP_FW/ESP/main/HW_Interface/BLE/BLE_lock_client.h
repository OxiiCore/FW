/**
 ******************************************************************************
 * @file    BLE_lock_client.h
 * @author  Sharitek Co.,LTD.
 * @date    December 2024
 * @brief   BLE Lock Client - Giao tiếp với khóa thông minh qua BLE
 ******************************************************************************
 */

#ifndef __BLE_LOCK_CLIENT_H
#define __BLE_LOCK_CLIENT_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "esp_gattc_api.h"
#include "esp_gap_ble_api.h"
#include "mbedtls/aes.h"

extern "C" {

/* Exported constants --------------------------------------------------------*/
// Service và Characteristic UUID
#define BLE_LOCK_SERVICE_UUID        0xFFF0
#define BLE_LOCK_CHAR_UUID           0xFFF2

// Frame constants
#define FRAME_HEAD                   0x55
#define FRAME_END                    0xAA
#define MAX_FRAME_SIZE               512
#define MAX_PAYLOAD_SIZE             256

// Time epoch base: 2024-01-01 00:00:00
#define TIME_EPOCH_BASE              1704038400

// Command codes
#define CMD_CONNECT                  0x01
#define CMD_HEARTBEAT                0x02
#define CMD_SYNC_TIME                0x03
#define CMD_UNLOCK                   0x06
#define CMD_SET_MOTOR_PARAMS         0x07
#define CMD_SET_VOLUME_LANG          0x09
#define CMD_READ_VOLUME              0x0A
#define CMD_ACTIVATE                 0x0B
#define CMD_UNBIND                   0x0C
#define CMD_ADD_PASSWORD             0x0D
#define CMD_ADD_LOCAL_KEY            0x0E
#define CMD_CANCEL_LOCAL_KEY         0x10
#define CMD_DELETE_KEY               0x11
#define CMD_EDIT_KEY                 0x18
#define CMD_GET_KEY_MAP              0x19
#define CMD_GET_KEY_INFO             0x1A
#define CMD_GET_PERIPHERAL_INFO      0x1B
#define CMD_SET_FUNCTION             0x1C
#define CMD_READ_FUNCTION            0x1D
#define CMD_ADD_KEY                  0x1E
#define CMD_SET_OFFLINE_AUTH         0x1F
#define CMD_GET_OFFLINE_AUTH         0x20
#define CMD_CHECK_FUNCTION           0x21
#define CMD_GET_CHECK_STATUS         0x22
#define CMD_CANCEL_CHECK             0x23
#define CMD_SET_PERIPHERAL_PARAMS    0x24

// Notification/Event commands (Type = 0x01, không phải Response)
#define CMD_NOTIFICATION_EVENT       0x92  // Event notification từ lock
#define CMD_GET_PERIPHERAL_PARAMS    0x25
#define CMD_READ_KEY_DATA            0x26
#define CMD_GET_DEVICE_INFO          0x27

// Error codes
// Note: ERR_TIMEOUT is renamed to BLE_LOCK_ERR_TIMEOUT to avoid conflict with lwip ERR_TIMEOUT enum
#define ERR_SUCCESS                  0
#define ERR_FAILURE                  -1
#define BLE_LOCK_ERR_TIMEOUT         -2  // Use this instead of ERR_TIMEOUT to avoid lwip conflict
#define ERR_NOT_FOUND                -3
#define ERR_DUPLICATE                -4
#define ERR_NO_MEMORY                -5
#define ERR_SYSTEM                   -6
#define ERR_STORAGE                  -7
#define ERR_INVALID_PARAM            -8
#define ERR_MEMORY_FULL              -9
#define ERR_NOT_SUPPORTED            -10
#define ERR_USER_CANCEL              -11
#define ERR_REMOTE_CANCEL            -12
#define ERR_CHECK_FAILED             -13
#define ERR_LOW_BATTERY              -14
#define ERR_DUPLICATE_ID             -15

// Backward compatibility alias (only if lwip hasn't defined ERR_TIMEOUT as enum value)
// Note: This won't work if lwip/err.h is included before this header
// Use BLE_LOCK_ERR_TIMEOUT directly in new code
#if !defined(ERR_TIMEOUT) || (ERR_TIMEOUT != -3)  // lwip defines ERR_TIMEOUT = -3
#define ERR_TIMEOUT                  BLE_LOCK_ERR_TIMEOUT
#endif

// Key types
#define KEY_TYPE_PASSWORD            1
#define KEY_TYPE_CARD                2
#define KEY_TYPE_FINGERPRINT         3
#define KEY_TYPE_OFFLINE_PASSWORD    4
#define KEY_TYPE_BLUETOOTH           5

// Key permissions
#define KEY_PERM_ADMIN               0
#define KEY_PERM_USER                1

/* Exported types ------------------------------------------------------------*/
typedef enum {
    BLE_LOCK_STATE_IDLE = 0,
    BLE_LOCK_STATE_CONNECTING,
    BLE_LOCK_STATE_CONNECTED,
    BLE_LOCK_STATE_DISCONNECTED,
    BLE_LOCK_STATE_ERROR
} ble_lock_state_t;

typedef struct {
    uint8_t mac[6];
    uint32_t seq;                // Sequence number: bắt đầu từ 1 mỗi kết nối BLE, tăng dần
    uint8_t encryption_key[16];  // Default key: "TWJZ" + MAC (trước khi activate)
    bool is_activated;
    uint8_t comm_key[16];        // Communication key: được set bằng CMD 0x0B (Activate)
    uint8_t session_key[16];     // Session key: được trả về từ response CMD_CONNECT (0x01)
    bool has_session_key;        // Flag để biết đã có session key chưa
} ble_lock_client_device_t;

typedef struct {
    uint8_t result;
    uint32_t device_version;
    uint8_t battery_level;
    uint8_t session_key[16];  // Session key từ response CMD_CONNECT (KHÔNG phải comm_key!)
} ble_lock_connect_response_t;

typedef struct {
    uint8_t result;
} ble_lock_simple_response_t;

// Callback function types
typedef void (*ble_lock_connect_cb_t)(bool success, ble_lock_connect_response_t *response);
typedef void (*ble_lock_response_cb_t)(uint8_t command, uint8_t result, uint8_t *data, uint16_t data_len);
typedef void (*ble_lock_state_cb_t)(ble_lock_state_t state);

/* Exported functions ------------------------------------------------------- */
/**
 * @brief Khởi tạo BLE Lock Client
 * @return ESP_OK nếu thành công
 */
esp_err_t BLE_LockClient_init(void);

/**
 * @brief Kết nối với khóa BLE
 * @param mac Địa chỉ MAC của khóa (6 bytes)
 * @return ESP_OK nếu bắt đầu kết nối thành công
 */
esp_err_t BLE_LockClient_connect(uint8_t *mac);

/**
 * @brief Ngắt kết nối với khóa
 */
void BLE_LockClient_disconnect(void);

/**
 * @brief Lấy trạng thái kết nối hiện tại
 * @return Trạng thái kết nối
 */
ble_lock_state_t BLE_LockClient_getState(void);

/**
 * @brief Lấy MAC của lock đang kết nối
 * @param mac Buffer để lưu MAC (6 bytes), NULL nếu chưa kết nối
 * @return true nếu đang kết nối và MAC được copy, false nếu chưa kết nối
 */
bool BLE_LockClient_getConnectedMac(uint8_t *mac);

/**
 * @brief Kiểm tra xem đã có session_key chưa (từ CMD_CONNECT response)
 * @return true nếu có session_key, false nếu chưa có
 */
bool BLE_LockClient_hasSessionKey(void);

/**
 * @brief Thiết lập callback khi kết nối
 * @param callback Callback function
 */
void BLE_LockClient_setConnectCallback(ble_lock_connect_cb_t callback);

/**
 * @brief Thiết lập callback khi nhận phản hồi
 * @param callback Callback function
 */
void BLE_LockClient_setResponseCallback(ble_lock_response_cb_t callback);

/**
 * @brief Thiết lập callback khi trạng thái thay đổi
 * @param callback Callback function
 */
void BLE_LockClient_setStateCallback(ble_lock_state_cb_t callback);

/**
 * @brief Lệnh: Thiết lập kết nối (0x01)
 * @param timestamp Thời gian hiện tại (Unix timestamp)
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdConnect(uint32_t timestamp);

/**
 * @brief Lệnh: Gửi nhịp tim (0x02)
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdHeartbeat(void);

/**
 * @brief Lệnh: Đồng bộ thời gian (0x03)
 * @param timestamp Thời gian hiện tại (Unix timestamp, đã trừ TIME_EPOCH_BASE)
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdSyncTime(uint32_t timestamp);

/**
 * @brief Lệnh: Mở/Đóng khóa (0x06)
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdUnlock(void);

/**
 * @brief Lệnh: Thiết lập tham số mô tơ (0x07)
 * @param forward_time Thời gian quay thuận (ms)
 * @param reverse_time Thời gian quay ngược (ms)
 * @param auto_close_delay Độ trễ đóng khóa tự động (ms, 0 = tắt)
 * @param direction Hướng quay (0 = thuận, 1 = ngược)
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdSetMotorParams(uint16_t forward_time, uint16_t reverse_time, 
                                            uint16_t auto_close_delay, uint8_t direction);

/**
 * @brief Lệnh: Thiết lập âm lượng và ngôn ngữ (0x09)
 * @param volume Âm lượng (0=tắt, 1=nhẹ, 2=to)
 * @param language Ngôn ngữ (0=Tiếng Trung, 1=Tiếng Anh)
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdSetVolumeLang(uint8_t volume, uint8_t language);

/**
 * @brief Lệnh: Đọc thiết lập âm lượng (0x0A)
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdReadVolume(void);

/**
 * @brief Thiết lập communication key và trạng thái activated
 * @param comm_key Communication key (16 bytes)
 * @param is_activated Trạng thái activated (true nếu đã activate)
 * @return ESP_OK nếu thành công
 */
esp_err_t BLE_LockClient_setCommKey(uint8_t *comm_key, bool is_activated);

/**
 * @brief Lệnh: Kích hoạt thiết bị (0x0B)
 * @param comm_key Communication key (16 bytes) để set cho thiết bị
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdActivate(uint8_t *comm_key);

/**
 * @brief Lệnh: Thêm mật khẩu (0x0D) - Add Password (giống app)
 * @param key_id Key ID (4 bytes, big-endian) - do cloud/app cấp, unique
 * @param key_permission Key permission: 0 = Admin, 1 = User
 * @param enable_status Enable status: 0 = Disabled, 1 = Enabled
 * @param duress_flag Duress flag: 0 = normal, 1 = duress
 * @param valid_from Valid from time (deviceTime, 4 bytes BE): 0 = không giới hạn
 * @param valid_to Valid to time (deviceTime, 4 bytes BE): 0 = không giới hạn
 * @param password Password string (ASCII, max 16 characters, typically 6 digits)
 * @param password_len Password length (typically 6)
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdAddPassword(uint32_t key_id, uint8_t key_permission, uint8_t enable_status,
                                         uint8_t duress_flag, uint32_t valid_from, uint32_t valid_to,
                                         const char *password, uint8_t password_len);

/**
 * @brief Lệnh: Thêm khóa cục bộ (0x0E) - Add Local Key (thẻ/vân tay)
 * @param key_id Key ID (4 bytes, big-endian) - do cloud/app cấp, unique
 * @param key_permission Key permission: 0 = Admin, 1 = User
 * @param enable_status Enable status: 0 = Disabled, 1 = Enabled
 * @param duress_flag Duress flag: 0 = normal, 1 = duress
 * @param valid_from Valid from time (deviceTime, 4 bytes BE): 0 = không giới hạn
 * @param valid_to Valid to time (deviceTime, 4 bytes BE): 0 = không giới hạn
 * @param key_type Key type: 2 = Card, 3 = Fingerprint
 * @return ESP_OK nếu gửi thành công
 * @note Sau lệnh này, khóa sẽ gửi notify CMD 0x8F (enroll progress) và 0x93 (enroll result)
 */
esp_err_t BLE_LockClient_cmdAddLocalKey(uint32_t key_id, uint8_t key_permission, uint8_t enable_status,
                                         uint8_t duress_flag, uint32_t valid_from, uint32_t valid_to,
                                         uint8_t key_type);

/**
 * @brief Lệnh: Thêm key mới (0x1E) - Add Key
 * @param key_id Key ID (4 bytes, big-endian) - do cloud/app cấp, unique
 * @param key_permission Key permission: 0 = Admin, 1 = User
 * @param enable_status Enable status: 0 = Disabled, 1 = Enabled
 * @param duress_flag Duress flag: 0 = normal, 1 = duress
 * @param valid_from Valid from time (deviceTime, 4 bytes BE): 0 = không giới hạn
 * @param valid_to Valid to time (deviceTime, 4 bytes BE): 0 = không giới hạn
 * @param key_type Key type: 1 = Password, 2 = Card, 3 = Fingerprint, 4 = Offline Password, 5 = Bluetooth key
 * @param password Password string (ASCII, max 16 characters, typically 6 digits)
 * @param password_len Password length (typically 6)
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdAddKey(uint32_t key_id, uint8_t key_permission, uint8_t enable_status,
                                    uint8_t duress_flag, uint32_t valid_from, uint32_t valid_to,
                                    uint8_t key_type, const char *password, uint8_t password_len);

/**
 * @brief Lệnh: Gỡ liên kết thiết bị / reset (0x0C)
 * @return ESP_OK nếu gửi thành công
 */
esp_err_t BLE_LockClient_cmdUnbind(void);

/**
 * @brief Lệnh: Xóa key (0x11) - Delete Key (mật khẩu/vân tay/thẻ)
 * @param key_type Key type: 1 = Password, 2 = Card, 3 = Fingerprint, 4 = Offline Password, 5 = Bluetooth key
 * @param key_id Key ID (4 bytes, big-endian) - ID của key cần xóa
 * @return ESP_OK nếu gửi thành công
 * @note Sử dụng session_key để mã hóa
 */
esp_err_t BLE_LockClient_cmdDeleteKey(uint8_t key_type, uint32_t key_id);

/**
 * @brief Tạo khóa mã hóa từ MAC address
 * @param mac Địa chỉ MAC (6 bytes)
 * @param key Buffer để lưu khóa (16 bytes)
 */
void BLE_LockClient_generateKey(uint8_t *mac, uint8_t *key);

/**
 * @brief Chuyển đổi timestamp (trừ TIME_EPOCH_BASE)
 * @param timestamp Unix timestamp
 * @return Timestamp đã chuyển đổi
 */
uint32_t BLE_LockClient_convertTimestamp(uint32_t timestamp);

/**
 * @brief Chuyển đổi timestamp ngược lại (cộng TIME_EPOCH_BASE)
 * @param timestamp Timestamp đã chuyển đổi
 * @return Unix timestamp
 */
uint32_t BLE_LockClient_restoreTimestamp(uint32_t timestamp);

}

#endif /*__BLE_LOCK_CLIENT_H*/

