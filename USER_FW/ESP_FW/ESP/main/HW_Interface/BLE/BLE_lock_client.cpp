/**
 ******************************************************************************
 * @file    BLE_lock_client.cpp
 * @author  Sharitek Co.,LTD.
 * @date    December 2024
 * @brief   BLE Lock Client Implementation
 ******************************************************************************
 */
#include "BLE_lock_client.h"
#include <string.h>
#include <time.h>
#include <inttypes.h>
#include "esp_gattc_api.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "mbedtls/aes.h"
#include "esp_log.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "BLE_LockClient"

#define PROFILE_NUM                  1
#define PROFILE_LOCK_CLIENT_APP_ID   0

#define GATTC_TAG                    "BLE_LOCK_CLIENT"

#ifndef DISABLE_LOG_ALL
#define BLE_LOCK_LOG_INFO_ON
#endif

#ifdef BLE_LOCK_LOG_INFO_ON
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

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
struct gattc_profile_inst {
    esp_gattc_cb_t gattc_cb;
    esp_gatt_if_t gattc_if;
    uint16_t app_id;
    uint16_t conn_id;
    uint16_t service_start_handle;
    uint16_t service_end_handle;
    uint16_t char_handle;
    esp_bd_addr_t remote_bda;
};

/*******************************************************************************
 * Variables
 ******************************************************************************/
static struct gattc_profile_inst profile_inst;
static ble_lock_state_t lock_state = BLE_LOCK_STATE_IDLE;
static ble_lock_client_device_t lock_device;
static bool is_connected = false;
static bool is_service_discovered = false;

// Callbacks
static ble_lock_connect_cb_t connect_callback = NULL;
static ble_lock_response_cb_t response_callback = NULL;
static ble_lock_state_cb_t state_callback = NULL;

// AES context
static mbedtls_aes_context aes_ctx;

// Callback queue để defer execution từ BTC_TASK
typedef enum {
    CB_EVENT_CONNECT,
    CB_EVENT_RESPONSE,
    CB_EVENT_STATE
} callback_event_type_t;

typedef struct {
    callback_event_type_t type;
    union {
        struct {
            bool success;
            ble_lock_connect_response_t response;
        } connect;
        struct {
            uint8_t command;
            uint8_t result;
            uint8_t data[256];
            uint16_t data_len;
        } response;
        struct {
            ble_lock_state_t state;
        } state;
    } data;
} callback_event_t;

static QueueHandle_t callback_queue = NULL;
static TaskHandle_t callback_task_handle = NULL;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void gattc_profile_event_handler(esp_gattc_cb_event_t event,
                                        esp_gatt_if_t gattc_if,
                                        esp_ble_gattc_cb_param_t *param);
static void esp_gattc_cb(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if, esp_ble_gattc_cb_param_t *param);
static uint16_t crc16_modbus(uint8_t *data, uint16_t length);
static esp_err_t aes_encrypt(uint8_t *key, uint8_t *input, uint16_t input_len, uint8_t *output, uint16_t *output_len);
static esp_err_t aes_decrypt(uint8_t *key, uint8_t *input, uint16_t input_len, uint8_t *output, uint16_t *output_len);
static esp_err_t build_frame(uint8_t *payload, uint16_t payload_len, uint8_t *frame, uint16_t *frame_len);
static esp_err_t parse_frame(uint8_t *frame, uint16_t frame_len, uint8_t *payload, uint16_t *payload_len);
static esp_err_t build_packet(uint8_t packet_type, uint8_t command, uint8_t *params, uint16_t param_len, 
                              uint8_t *packet, uint16_t *packet_len);
static esp_err_t parse_packet(uint8_t *packet, uint16_t packet_len, uint8_t *packet_type, uint8_t *command,
                              uint8_t *result, uint8_t *data, uint16_t *data_len);
static esp_err_t send_command(uint8_t command, uint8_t *params, uint16_t param_len);
static void set_state(ble_lock_state_t new_state);
static void send_connect_command_task(void *pvParameters);
static void callback_task(void *pvParameters);
static void post_connect_callback(bool success, ble_lock_connect_response_t *response);
static void post_response_callback(uint8_t command, uint8_t result, uint8_t *data, uint16_t data_len);
static void post_state_callback(ble_lock_state_t state);

/*******************************************************************************
 * CRC16-MODBUS Calculation
 ******************************************************************************/
static uint16_t crc16_modbus(uint8_t *data, uint16_t length)
{
    uint16_t crc = 0xFFFF;
    uint16_t i, j;
    
    for (i = 0; i < length; i++) {
        crc ^= data[i];
        for (j = 0; j < 8; j++) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc = crc >> 1;
            }
        }
    }
    
    return crc;
}

/*******************************************************************************
 * AES Encryption/Decryption
 ******************************************************************************/
static esp_err_t aes_encrypt(uint8_t *key, uint8_t *input, uint16_t input_len, uint8_t *output, uint16_t *output_len)
{
    // AES-128-ECB-PKCS7 padding
    mbedtls_aes_init(&aes_ctx);
    
    int ret = mbedtls_aes_setkey_enc(&aes_ctx, key, 128);
    if (ret != 0) {
        log_error("AES setkey failed: %d", ret);
        mbedtls_aes_free(&aes_ctx);
        return ESP_FAIL;
    }
    
    // PKCS7 padding
    uint16_t pad_len = 16 - (input_len % 16);
    uint16_t padded_len = input_len + pad_len;
    
    if (padded_len > *output_len) {
        log_error("Output buffer too small");
        mbedtls_aes_free(&aes_ctx);
        return ESP_ERR_NO_MEM;
    }
    
    uint8_t padded_input[256];
    memcpy(padded_input, input, input_len);
    memset(padded_input + input_len, pad_len, pad_len);
    
    // Encrypt each 16-byte block
    for (uint16_t i = 0; i < padded_len; i += 16) {
        ret = mbedtls_aes_crypt_ecb(&aes_ctx, MBEDTLS_AES_ENCRYPT, padded_input + i, output + i);
        if (ret != 0) {
            log_error("AES encrypt failed: %d", ret);
            mbedtls_aes_free(&aes_ctx);
            return ESP_FAIL;
        }
    }
    
    *output_len = padded_len;
    mbedtls_aes_free(&aes_ctx);
    return ESP_OK;
}

static esp_err_t aes_decrypt(uint8_t *key, uint8_t *input, uint16_t input_len, uint8_t *output, uint16_t *output_len)
{
    // AES-128-ECB-PKCS7 unpadding
    mbedtls_aes_init(&aes_ctx);
    
    int ret = mbedtls_aes_setkey_dec(&aes_ctx, key, 128);
    if (ret != 0) {
        log_error("AES setkey failed: %d", ret);
        mbedtls_aes_free(&aes_ctx);
        return ESP_FAIL;
    }
    
    if (input_len % 16 != 0) {
        log_error("Input length must be multiple of 16");
        mbedtls_aes_free(&aes_ctx);
        return ESP_ERR_INVALID_ARG;
    }
    
    if (input_len > *output_len) {
        log_error("Output buffer too small");
        mbedtls_aes_free(&aes_ctx);
        return ESP_ERR_NO_MEM;
    }
    
    // Decrypt each 16-byte block
    for (uint16_t i = 0; i < input_len; i += 16) {
        ret = mbedtls_aes_crypt_ecb(&aes_ctx, MBEDTLS_AES_DECRYPT, input + i, output + i);
        if (ret != 0) {
            log_error("AES decrypt failed: %d", ret);
            mbedtls_aes_free(&aes_ctx);
            return ESP_FAIL;
        }
    }
    
    // Remove PKCS7 padding
    uint8_t pad_len = output[input_len - 1];
    if (pad_len > 16 || pad_len == 0) {
        log_error("Invalid padding");
        mbedtls_aes_free(&aes_ctx);
        return ESP_FAIL;
    }
    
    *output_len = input_len - pad_len;
    mbedtls_aes_free(&aes_ctx);
    return ESP_OK;
}

/*******************************************************************************
 * Frame Building and Parsing
 ******************************************************************************/
static esp_err_t build_frame(uint8_t *payload, uint16_t payload_len, uint8_t *frame, uint16_t *frame_len)
{
    if (payload_len + 6 > *frame_len) {
        log_error("Frame buffer too small");
        return ESP_ERR_NO_MEM;
    }
    
    uint16_t pos = 0;
    
    // Frame head
    frame[pos++] = FRAME_HEAD;
    
    // Data length (Big Endian)
    frame[pos++] = (payload_len >> 8) & 0xFF;
    frame[pos++] = payload_len & 0xFF;
    
    // Payload
    memcpy(frame + pos, payload, payload_len);
    pos += payload_len;
    
    // CRC16-MODBUS (Big Endian)
    uint16_t crc = crc16_modbus(frame + 1, pos - 1);  // CRC của length + payload
    frame[pos++] = (crc >> 8) & 0xFF;
    frame[pos++] = crc & 0xFF;
    
    // Frame end
    frame[pos++] = FRAME_END;
    
    *frame_len = pos;
    return ESP_OK;
}

static esp_err_t parse_frame(uint8_t *frame, uint16_t frame_len, uint8_t *payload, uint16_t *payload_len)
{
    if (frame_len < 6) {
        log_error("Frame too short");
        return ESP_ERR_INVALID_SIZE;
    }
    
    if (frame[0] != FRAME_HEAD) {
        log_error("Invalid frame head: 0x%02X", frame[0]);
        return ESP_ERR_INVALID_ARG;
    }
    
    if (frame[frame_len - 1] != FRAME_END) {
        log_error("Invalid frame end: 0x%02X", frame[frame_len - 1]);
        return ESP_ERR_INVALID_ARG;
    }
    
    // Get data length (Big Endian)
    uint16_t data_len = (frame[1] << 8) | frame[2];
    
    if (data_len + 6 != frame_len) {
        log_error("Frame length mismatch: expected %d, got %d", data_len + 6, frame_len);
        return ESP_ERR_INVALID_SIZE;
    }
    
    // Verify CRC
    uint16_t crc_calc = crc16_modbus(frame + 1, data_len + 2);  // CRC của length + payload
    uint16_t crc_recv = (frame[frame_len - 3] << 8) | frame[frame_len - 2];
    
    if (crc_calc != crc_recv) {
        log_error("CRC mismatch: calc=0x%04X, recv=0x%04X", crc_calc, crc_recv);
        return ESP_ERR_INVALID_CRC;
    }
    
    // Extract payload
    if (data_len > *payload_len) {
        log_error("Payload buffer too small");
        return ESP_ERR_NO_MEM;
    }
    
    memcpy(payload, frame + 3, data_len);
    *payload_len = data_len;
    
    return ESP_OK;
}

/*******************************************************************************
 * Packet Building and Parsing
 ******************************************************************************/
static esp_err_t build_packet(uint8_t packet_type, uint8_t command, uint8_t *params, uint16_t param_len,
                              uint8_t *packet, uint16_t *packet_len)
{
    if (param_len + 10 > *packet_len) {
        log_error("Packet buffer too small");
        return ESP_ERR_NO_MEM;
    }
    
    uint16_t pos = 0;
    
    // Seq (4 byte, BE): Số thứ tự bản tin, mỗi kết nối BLE bắt đầu từ 1, tăng dần
    lock_device.seq++;
    packet[pos++] = (lock_device.seq >> 24) & 0xFF;
    packet[pos++] = (lock_device.seq >> 16) & 0xFF;
    packet[pos++] = (lock_device.seq >> 8) & 0xFF;
    packet[pos++] = lock_device.seq & 0xFF;
    
    // Type (1 byte): 0x01 (Request)
    packet[pos++] = packet_type;
    
    // Cmd (1 byte)
    packet[pos++] = command;
    
    // ParamLen (2 byte, BE)
    packet[pos++] = (param_len >> 8) & 0xFF;
    packet[pos++] = param_len & 0xFF;
    
    // Param (N byte)
    if (param_len > 0 && params != NULL) {
        memcpy(packet + pos, params, param_len);
        pos += param_len;
    }
    
    // CRC Inner (2 byte, BE): CRC16-MODBUS của (Seq..Param)
    // Theo tài liệu: CRC chỉ tính từ Seq đến hết Param, KHÔNG bao gồm Type và Cmd
    uint16_t crc = crc16_modbus(packet, pos);  // Tính CRC từ đầu (Seq) đến hết Param
    packet[pos++] = (crc >> 8) & 0xFF;
    packet[pos++] = crc & 0xFF;
    
    *packet_len = pos;
    log_debug("Built packet: Seq=%" PRIu32 ", Type=0x%02X, Cmd=0x%02X, ParamLen=%d, CRC=0x%04X", 
              lock_device.seq, packet_type, command, param_len, crc);
    return ESP_OK;
}

static esp_err_t parse_packet(uint8_t *packet, uint16_t packet_len, uint8_t *packet_type, uint8_t *command,
                              uint8_t *result, uint8_t *data, uint16_t *data_len)
{
    if (packet_len < 8) {
        log_error("Packet too short: %d", packet_len);
        return ESP_ERR_INVALID_SIZE;
    }
    
    // Verify CRC
    uint16_t crc_calc = crc16_modbus(packet, packet_len - 2);
    uint16_t crc_recv = (packet[packet_len - 2] << 8) | packet[packet_len - 1];
    
    if (crc_calc != crc_recv) {
        log_error("Packet CRC mismatch: calc=0x%04X, recv=0x%04X", crc_calc, crc_recv);
        return ESP_ERR_INVALID_CRC;
    }
    
    // Parse packet
    uint16_t pos = 0;
    
    // Seq (4 byte, BE) - skip
    pos += 4;
    
    // Packet type
    if (packet_type) {
        *packet_type = packet[pos++];
    } else {
        pos++;
    }
    
    if (command) {
        *command = packet[pos++];
    } else {
        pos++;
    }
    
    // For response packets, next byte is result
    if (result) {
        if (pos < packet_len - 2) {
            *result = packet[pos++];
        } else {
            *result = 0;
        }
    } else {
        if (pos < packet_len - 2) {
            pos++;
        }
    }
    
    // Data length (Big Endian) - if there's data
    if (pos + 2 <= packet_len - 2) {
        uint16_t data_length = (packet[pos] << 8) | packet[pos + 1];
        pos += 2;
        
        // Data
        if (data_length > 0 && pos + data_length <= packet_len - 2) {
            if (data_length > *data_len) {
                log_error("Data buffer too small: need %d, have %d", data_length, *data_len);
                return ESP_ERR_NO_MEM;
            }
            memcpy(data, packet + pos, data_length);
            *data_len = data_length;
        } else {
            *data_len = 0;
        }
    } else {
        *data_len = 0;
    }
    
    return ESP_OK;
}

/*******************************************************************************
 * Send Command
 ******************************************************************************/
// Lưu command cuối cùng để map với response
static uint8_t last_sent_command = 0;

static esp_err_t send_command(uint8_t command, uint8_t *params, uint16_t param_len)
{
    if (!is_connected || !is_service_discovered) {
        log_error("Not connected or service not discovered");
        return ESP_ERR_INVALID_STATE;
    }
    
    // Lưu command để map với response
    last_sent_command = command;
    log_debug("Saved last_sent_command = 0x%02X for response mapping", command);
    
    // Build packet
    uint8_t packet[256];
    uint16_t packet_len = sizeof(packet);
    esp_err_t ret = build_packet(0x01, command, params, param_len, packet, &packet_len);
    if (ret != ESP_OK) {
        log_error("Failed to build packet");
        return ret;
    }
    
    // Encrypt packet
    // Logic chọn key theo tài liệu:
    // - CMD_CONNECT (0x01): Dùng default key (nếu chưa activate) hoặc comm_key (nếu đã activate)
    // - Các lệnh khác (0x06, 0x0B, 0x1E, ...): Dùng session_key (nếu có)
    uint8_t encrypted_packet[256];
    uint16_t encrypted_len = sizeof(encrypted_packet);
    uint8_t *key;
    
    if (command == CMD_CONNECT) {
        // CMD_CONNECT: dùng default key (nếu chưa activate) hoặc comm_key (nếu đã activate)
        if (lock_device.is_activated) {
            key = lock_device.comm_key;
            log_info("Using comm_key for CMD_CONNECT (command 0x%02X) - device already activated", command);
        } else {
            key = lock_device.encryption_key;
            log_info("Using encryption_key (default) for CMD_CONNECT (command 0x%02X) - not activated yet", command);
        }
    } else {
        // Các lệnh khác: dùng session_key (nếu có), nếu không có thì dùng encryption_key hoặc comm_key
        if (lock_device.has_session_key) {
            key = lock_device.session_key;
            log_info("Using session_key for encryption (command 0x%02X)", command);
        } else if (lock_device.is_activated) {
            key = lock_device.comm_key;
            log_warning("No session_key available, using comm_key for encryption (command 0x%02X)", command);
        } else {
            key = lock_device.encryption_key;
            log_warning("No session_key available, using encryption_key (default) for encryption (command 0x%02X)", command);
        }
    }
    
    esp_log_buffer_hex(TAG, key, 16);
    
    ret = aes_encrypt(key, packet, packet_len, encrypted_packet, &encrypted_len);
    if (ret != ESP_OK) {
        log_error("Failed to encrypt packet");
        return ret;
    }
    
    // Build frame
    uint8_t frame[512];
    uint16_t frame_len = sizeof(frame);
    ret = build_frame(encrypted_packet, encrypted_len, frame, &frame_len);
    if (ret != ESP_OK) {
        log_error("Failed to build frame");
        return ret;
    }
    
    log_info("Sending command 0x%02X, frame_len=%d bytes", command, frame_len);
    ret = esp_ble_gattc_write_char(profile_inst.gattc_if,
                                    profile_inst.conn_id,
                                    profile_inst.char_handle,
                                    frame_len,
                                    frame,
                                    ESP_GATT_WRITE_TYPE_NO_RSP,
                                    ESP_GATT_AUTH_REQ_NONE);
    
    if (ret != ESP_OK) {
        log_error("Failed to write characteristic: %s", esp_err_to_name(ret));
        return ret;
    }
    
    log_info("Command 0x%02X sent successfully, frame_len=%d", command, frame_len);
    return ESP_OK;
}

static void callback_task(void *pvParameters)
{
    callback_event_t event;
    
    while (1) {
        if (xQueueReceive(callback_queue, &event, portMAX_DELAY) == pdTRUE) {
            switch (event.type) {
                case CB_EVENT_CONNECT:
                    if (connect_callback) {
                        connect_callback(event.data.connect.success, 
                                       event.data.connect.success ? &event.data.connect.response : NULL);
                    }
                    break;
                    
                case CB_EVENT_RESPONSE:
                    if (response_callback) {
                        response_callback(event.data.response.command,
                                        event.data.response.result,
                                        event.data.response.data,
                                        event.data.response.data_len);
                    }
                    break;
                    
                case CB_EVENT_STATE:
                    if (state_callback) {
                        state_callback(event.data.state.state);
                    }
                    break;
            }
        }
    }
}

static void post_connect_callback(bool success, ble_lock_connect_response_t *response)
{
    if (callback_queue == NULL) {
        // Queue chưa được khởi tạo, gọi trực tiếp (fallback)
        if (connect_callback) {
            connect_callback(success, response);
        }
        return;
    }
    
    callback_event_t event;
    event.type = CB_EVENT_CONNECT;
    event.data.connect.success = success;
    if (success && response != NULL) {
        memcpy(&event.data.connect.response, response, sizeof(ble_lock_connect_response_t));
    }
    
    if (xQueueSend(callback_queue, &event, 0) != pdTRUE) {
        log_error("Failed to post connect callback event (queue full)");
    }
}

static void post_response_callback(uint8_t command, uint8_t result, uint8_t *data, uint16_t data_len)
{
    if (callback_queue == NULL) {
        // Queue chưa được khởi tạo, gọi trực tiếp (fallback)
        if (response_callback) {
            response_callback(command, result, data, data_len);
        }
        return;
    }
    
    callback_event_t event;
    event.type = CB_EVENT_RESPONSE;
    event.data.response.command = command;
    event.data.response.result = result;
    event.data.response.data_len = data_len > 256 ? 256 : data_len;
    if (data != NULL && data_len > 0) {
        memcpy(event.data.response.data, data, event.data.response.data_len);
    }
    
    if (xQueueSend(callback_queue, &event, 0) != pdTRUE) {
        log_error("Failed to post response callback event (queue full)");
    }
}

static void post_state_callback(ble_lock_state_t state)
{
    if (callback_queue == NULL) {
        // Queue chưa được khởi tạo, gọi trực tiếp (fallback)
        if (state_callback) {
            state_callback(state);
        }
        return;
    }
    
    callback_event_t event;
    event.type = CB_EVENT_STATE;
    event.data.state.state = state;
    
    if (xQueueSend(callback_queue, &event, 0) != pdTRUE) {
        log_error("Failed to post state callback event (queue full)");
    }
}

static void set_state(ble_lock_state_t new_state)
{
    if (lock_state != new_state) {
        lock_state = new_state;
        log_info("State changed to: %d", new_state);
        post_state_callback(new_state);
    }
}

/*******************************************************************************
 * GATT Client Event Handler
 ******************************************************************************/
static void gattc_profile_event_handler(esp_gattc_cb_event_t event,
                                        esp_gatt_if_t gattc_if,
                                        esp_ble_gattc_cb_param_t *param)
{
    switch (event) {
        case ESP_GATTC_REG_EVT: {
            log_info("ESP_GATTC_REG_EVT");
            // Scan params not needed for GATT client
            break;
        }
        case ESP_GATTC_OPEN_EVT: {
            log_info("ESP_GATTC_OPEN_EVT in gattc_profile_event_handler: status=%d, conn_id=%d", 
                     param->open.status, param->open.conn_id);
            if (param->open.status == ESP_GATT_OK) {
                log_info("Connection open successful, waiting for ESP_GATTC_CONNECT_EVT");
                profile_inst.conn_id = param->open.conn_id;
                memcpy(profile_inst.remote_bda, param->open.remote_bda, sizeof(esp_bd_addr_t));
            } else {
                log_error("Connection open failed in handler: status=%d", param->open.status);
                is_connected = false;
                is_service_discovered = false;
                profile_inst.conn_id = 0;
                set_state(BLE_LOCK_STATE_ERROR);
            }
            break;
        }
        case ESP_GATTC_CONNECT_EVT: {
            log_info("ESP_GATTC_CONNECT_EVT, conn_id=%d", param->connect.conn_id);
            esp_ble_conn_update_params_t conn_params = {0};
            memcpy(conn_params.bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));
            conn_params.latency = 0;
            conn_params.max_int = 0x20;    // max_int = 0x20*1.25ms = 40ms
            conn_params.min_int = 0x10;    // min_int = 0x10*1.25ms = 20ms
            conn_params.timeout = 400;     // timeout = 400*10ms = 4000ms
            esp_ble_gap_update_conn_params(&conn_params);
            profile_inst.conn_id = param->connect.conn_id;
            memcpy(profile_inst.remote_bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));
            is_connected = true;
            set_state(BLE_LOCK_STATE_CONNECTED);
            
            // Negotiate MTU để hỗ trợ gửi dữ liệu dài hơn (tối đa 512 bytes)
            esp_ble_gattc_send_mtu_req(gattc_if, param->connect.conn_id);
            log_info("MTU negotiation requested");
            
            // Start service discovery
            esp_ble_gattc_search_service(gattc_if, param->connect.conn_id, NULL);
            break;
        }
        case ESP_GATTC_DISCONNECT_EVT: {
            log_info("ESP_GATTC_DISCONNECT_EVT, reason = %d", param->disconnect.reason);
            // Reset seq khi disconnect (theo tài liệu: mỗi kết nối BLE bắt đầu từ 1)
            lock_device.seq = 0;
            // Reset session_key khi disconnect (session key chỉ có hiệu lực trong một BLE session)
            lock_device.has_session_key = false;
            memset(lock_device.session_key, 0, 16);
            is_connected = false;
            is_service_discovered = false;
            log_info("Disconnected: seq reset to 0, session key cleared");
            set_state(BLE_LOCK_STATE_DISCONNECTED);
            break;
        }
        case ESP_GATTC_SEARCH_RES_EVT: {
            log_info("ESP_GATTC_SEARCH_RES_EVT");
            esp_gatt_srvc_id_t *srvc_id = (esp_gatt_srvc_id_t *)&param->search_res.srvc_id;
            if (srvc_id->id.uuid.len == ESP_UUID_LEN_16 && srvc_id->id.uuid.uuid.uuid16 == BLE_LOCK_SERVICE_UUID) {
                log_info("Service found: UUID=0x%04X", BLE_LOCK_SERVICE_UUID);
                profile_inst.service_start_handle = param->search_res.start_handle;
                profile_inst.service_end_handle = param->search_res.end_handle;
            }
            break;
        }
        case ESP_GATTC_SEARCH_CMPL_EVT: {
            log_info("ESP_GATTC_SEARCH_CMPL_EVT");
            if (profile_inst.service_start_handle != 0 && profile_inst.service_end_handle != 0) {
                uint16_t count = 0;
                esp_gatt_status_t status = esp_ble_gattc_get_attr_count(gattc_if,
                                                                         param->search_cmpl.conn_id,
                                                                         ESP_GATT_DB_CHARACTERISTIC,
                                                                         profile_inst.service_start_handle,
                                                                         profile_inst.service_end_handle,
                                                                         0,
                                                                         &count);
                if (status != ESP_GATT_OK) {
                    log_error("esp_ble_gattc_get_attr_count error");
                    break;
                }
                
                if (count > 0) {
                    esp_gattc_char_elem_t *char_elem_result = (esp_gattc_char_elem_t *)malloc(sizeof(esp_gattc_char_elem_t) * count);
                    if (char_elem_result == NULL) {
                        log_error("Gattc no mem");
                        break;
                    }
                    
                    esp_bt_uuid_t char_uuid;
                    char_uuid.len = ESP_UUID_LEN_16;
                    char_uuid.uuid.uuid16 = BLE_LOCK_CHAR_UUID;
                    status = esp_ble_gattc_get_char_by_uuid(gattc_if,
                                                             param->search_cmpl.conn_id,
                                                             profile_inst.service_start_handle,
                                                             profile_inst.service_end_handle,
                                                             char_uuid,
                                                             char_elem_result,
                                                             &count);
                    if (status != ESP_GATT_OK) {
                        log_error("esp_ble_gattc_get_char_by_uuid error");
                        free(char_elem_result);
                        break;
                    }
                    
                    if (count > 0) {
                        profile_inst.char_handle = char_elem_result[0].char_handle;
                        log_info("Characteristic found: handle=%d, UUID=0x%04X", 
                                profile_inst.char_handle, BLE_LOCK_CHAR_UUID);
                        
                        // Enable notification
                        esp_ble_gattc_register_for_notify(gattc_if, profile_inst.remote_bda, char_elem_result[0].char_handle);
                        
                        is_service_discovered = true;
                    }
                    
                    free(char_elem_result);
                }
            }
            break;
        }
        case ESP_GATTC_REG_FOR_NOTIFY_EVT: {
            log_info("ESP_GATTC_REG_FOR_NOTIFY_EVT - Notification enabled successfully");
            log_info("    Characteristic handle: 0x%04X, status: %d", param->reg_for_notify.handle, param->reg_for_notify.status);
            if (param->reg_for_notify.status != ESP_GATT_OK) {
                log_error("    Notification registration failed with status: %d", param->reg_for_notify.status);
            } else {
                log_info("    Notification successfully registered for handle 0x%04X", param->reg_for_notify.handle);
            }
            // Sau khi enable notification thành công, gửi lệnh connect
            // Không gọi vTaskDelay trong callback vì có thể gây stack overflow
            // Thay vào đó, tạo task để gửi lệnh connect
            if (is_service_discovered && profile_inst.char_handle != 0) {
                log_info("Service discovery complete, will send connect command...");
                // Tạo task để gửi lệnh connect (tránh stack overflow trong callback)
                xTaskCreate(send_connect_command_task, "send_connect", 3072, NULL, 5, NULL);
            }
            break;
        }
        case ESP_GATTC_NOTIFY_EVT: {
            log_info("*** ESP_GATTC_NOTIFY_EVT *** len=%d, last_sent_cmd=0x%02X, handle=0x%04X, expected_handle=0x%04X, conn_id=%d", 
                    param->notify.value_len, last_sent_command, param->notify.handle, profile_inst.char_handle, param->notify.conn_id);
            
            // Kiểm tra handle có khớp không
            if (param->notify.handle != profile_inst.char_handle) {
                log_warning("Notification handle mismatch: received=0x%04X, expected=0x%04X - may be from different characteristic", 
                           param->notify.handle, profile_inst.char_handle);
            }
            
            // Log raw notification data để debug
            if (param->notify.value_len > 0) {
                log_info("Raw notification data (first 32 bytes):");
                esp_log_buffer_hex(TAG, param->notify.value, param->notify.value_len > 32 ? 32 : param->notify.value_len);
            }
            
            // Parse received data
            uint8_t frame[512];
            uint16_t frame_len = param->notify.value_len;
            if (frame_len > sizeof(frame)) {
                log_error("Frame too large: %d", frame_len);
                break;
            }
            memcpy(frame, param->notify.value, frame_len);
            
            // Parse frame
            uint8_t encrypted_payload[256];
            uint16_t encrypted_payload_len = sizeof(encrypted_payload);
            esp_err_t ret = parse_frame(frame, frame_len, encrypted_payload, &encrypted_payload_len);
            if (ret != ESP_OK) {
                log_error("Failed to parse frame");
                break;
            }
            
            uint8_t packet[256];
            uint16_t packet_len = sizeof(packet);
            uint8_t *key;
            
            if (lock_device.has_session_key) {
                key = lock_device.session_key;
                log_debug("Using session_key for decryption");
            } else if (lock_device.is_activated) {
                key = lock_device.comm_key;
                log_debug("Using comm_key for decryption (no session_key)");
            } else {
                key = lock_device.encryption_key;
                log_debug("Using encryption_key (default) for decryption");
            }
            
            ret = aes_decrypt(key, encrypted_payload, encrypted_payload_len, packet, &packet_len);
            if (ret != ESP_OK) {
                log_error("Failed to decrypt packet");
                break;
            }
            
            // Log raw decrypted packet - chỉ log khi debug
            // log_info("Decrypted packet (len=%d bytes):", packet_len);
            // esp_log_buffer_hex(TAG, packet, packet_len > 64 ? 64 : packet_len);
            
            // Parse packet - response packets có cấu trúc khác request
            // Response: Serial(4) + Type(1) + Result(1) + DataLen(2) + Data(n) + CRC(2)
            uint8_t packet_type, result;
            uint8_t data[256];
            uint16_t data_len = sizeof(data);
            uint8_t command = 0; // Sẽ được xác định từ context
            
            // Parse response packet
            if (packet_len < 8) {
                log_error("Packet too short: %d", packet_len);
                break;
            }
            
            uint16_t pos = 0;
            
            // Seq (4 byte, BE) - response từ lock có seq riêng
            uint32_t response_seq = (packet[0] << 24) | (packet[1] << 16) | (packet[2] << 8) | packet[3];
            pos += 4;
            log_debug("Response seq: %" PRIu32, response_seq);
            
            // Packet type: 0x02 = Response, 0x01 = Notification/Event
            packet_type = packet[pos++];
            log_debug("Packet type: 0x%02X (0x02 = Response, 0x01 = Notification/Event)", packet_type);
            
            // Verify CRC trước khi parse tiếp
            uint16_t crc_calc = crc16_modbus(packet, packet_len - 2);
            uint16_t crc_recv = (packet[packet_len - 2] << 8) | packet[packet_len - 1];
            
            if (crc_calc != crc_recv) {
                log_error("Packet CRC mismatch: calc=0x%04X, recv=0x%04X", crc_calc, crc_recv);
                break;
            }
            
            if (packet_type == 0x02) {
                // Đây là Response (Type = 0x02)
                // Command (1 byte) - echo của request command
                uint8_t response_command = packet[pos++];
                log_debug("Response command: 0x%02X (echo of request)", response_command);
                
                // ParamLen (2 byte, BE)
                uint16_t param_length = 0;
                if (pos + 2 <= packet_len - 2) {
                    param_length = (packet[pos] << 8) | packet[pos + 1];
                    pos += 2;
                    log_debug("Response param_length: %d, available bytes: %d", param_length, packet_len - pos - 2);
                } else {
                    log_error("Response too short for param_length field");
                    break;
                }
                
                // Params: Result (1 byte) + Data (N-1 bytes)
                // Result luôn là byte đầu tiên của Params
                if (param_length > 0 && pos + param_length <= packet_len - 2) {
                    // Extract Result (byte đầu tiên)
                    result = packet[pos++];
                    param_length--;  // Giảm param_length vì đã lấy Result
                    
                    // Extract data (phần còn lại của Params)
                    if (param_length > 0) {
                        if (param_length > data_len) {
                            log_error("Data buffer too small: need %d, have %d", param_length, data_len);
                            break;
                        }
                        memcpy(data, packet + pos, param_length);
                        data_len = param_length;
                        // log_info("Extracted %d bytes of response data (after Result)", param_length);
                        // esp_log_buffer_hex(TAG, data, param_length > 32 ? 32 : param_length);
                    } else {
                        data_len = 0;
                    }
                } else {
                    // Không có Params (param_length = 0)
                    result = 0;
                    data_len = 0;
                    log_debug("Response has no params (param_length=0)");
                }
                
                // Sử dụng command từ response (echo của request)
                command = response_command;
                
                // Verify command match với last_sent_command
                if (command != last_sent_command) {
                    log_warning("Response command (0x%02X) doesn't match last sent (0x%02X), using response command", 
                               command, last_sent_command);
                }
                
                // log_info("Received response: type=0x%02X, cmd=0x%02X (last_sent=0x%02X), result=%d, data_len=%d", 
                //         packet_type, command, last_sent_command, result, data_len);
                
            } else if (packet_type == 0x01) {
                // Đây là Notification/Event (Type = 0x01)
                // Command (1 byte) - command của event (không phải echo)
                uint8_t event_command = packet[pos++];
                // log_info("Received notification/event: CMD=0x%02X", event_command);
                
                // ParamLen (2 byte, BE)
                uint16_t param_length = 0;
                if (pos + 2 <= packet_len - 2) {
                    param_length = (packet[pos] << 8) | packet[pos + 1];
                    pos += 2;
                    log_debug("Event param_length: %d, available bytes: %d", param_length, packet_len - pos - 2);
                } else {
                    log_error("Event packet too short for param_length field");
                    break;
                }
                
                // Extract params (không có Result field, chỉ có data)
                if (param_length > 0 && pos + param_length <= packet_len - 2) {
                    if (param_length > data_len) {
                        log_error("Data buffer too small: need %d, have %d", param_length, data_len);
                        break;
                    }
                    memcpy(data, packet + pos, param_length);
                    data_len = param_length;
                    // log_info("Extracted %d bytes of event data", param_length);
                    // esp_log_buffer_hex(TAG, data, param_length > 32 ? 32 : param_length);
                } else {
                    data_len = 0;
                }
                
                // Sử dụng command từ event
                command = event_command;
                result = 0;  // Event không có result code
                
                // log_info("Received event: type=0x%02X, cmd=0x%02X, data_len=%d", 
                //         packet_type, command, data_len);
                post_response_callback(command, result, data, data_len);
                
                // Không xử lý tiếp như response, break để không vào phần xử lý response
                break;
                
            } else {
                log_warning("Unknown packet type: 0x%02X", packet_type);
                break;
            }
            
            if (command == CMD_CONNECT) {
                // log_info("Processing CMD_CONNECT response: result=%d, data_len=%d", result, data_len);
                
                bool parse_success = false;
                ble_lock_connect_response_t response;
                response.result = result;
                
                if (data_len >= 21) {
                    // Cấu trúc chuẩn: Device version (4) + Battery (1) + Session key (16) = 21 bytes
                    response.device_version = (data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3];
                    response.battery_level = data[4];
                    // 16 bytes cuối cùng là Session key
                    memcpy(response.session_key, data + 5, 16);
                    parse_success = true;
                    log_info("Parsed CMD_CONNECT response: version=0x%08" PRIx32 ", battery=%d", 
                            response.device_version, response.battery_level);
                } else {
                    log_warning("CMD_CONNECT response data too short: %d bytes (expected >= 21)", data_len);
                }
                
                // Xử lý result code: result = 0 là success
                bool is_success = (result == ERR_SUCCESS) && parse_success;
                
                if (is_success && parse_success) {
                    memcpy(lock_device.session_key, response.session_key, 16);
                    lock_device.has_session_key = true;
                    
                    log_info("LOCK: Connected - Version=0x%08" PRIx32 ", Battery=%d%%", 
                            response.device_version, response.battery_level);
                    
                    post_connect_callback(true, &response);
                } else {
                    log_warning("Connection failed or parse error: result=%d, parse_success=%d, data_len=%d", 
                               result, parse_success, data_len);
                    post_connect_callback(false, NULL);
                }
            }
            
            if (command == CMD_ACTIVATE) {
                if (result == ERR_SUCCESS) {
                    lock_device.is_activated = true;
                    log_info("Device activated successfully");
                    // Nếu response có data, có thể đó là comm_key
                    if (data_len >= 16) {
                        memcpy(lock_device.comm_key, data, 16);
                        log_info("Comm_key received from activate response:");
                        esp_log_buffer_hex(TAG, lock_device.comm_key, 16);
                    } else if (data_len > 0) {
                        log_warning("Activate response has data but length < 16: %d", data_len);
                    }
                } else {
                    log_error("Activate failed with result: %d", result);
                }
            }
            
            // Call response callback
            post_response_callback(command, result, data, data_len);
            break;
        }
        case ESP_GATTC_WRITE_CHAR_EVT: {
            if (param->write.status != ESP_GATT_OK) {
                log_error("Write char failed, status=%d", param->write.status);
            } else {
                log_debug("Write char success");
            }
            break;
        }
        default:
            break;
    }
}

static void esp_gattc_cb(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if, esp_ble_gattc_cb_param_t *param)
{
    // Log tất cả NOTIFY events TRƯỚC KHI filter để debug
    if (event == ESP_GATTC_NOTIFY_EVT) {
        log_info("*** RAW GATTC Callback: ESP_GATTC_NOTIFY_EVT ***");
        log_info("    gattc_if=%d, our_if=%d, conn_id=%d", gattc_if, profile_inst.gattc_if, param->notify.conn_id);
        log_info("    handle=0x%04X, value_len=%d", param->notify.handle, param->notify.value_len);
        if (param->notify.value_len > 0) {
            log_info("    Raw notification data (first 32 bytes):");
            esp_log_buffer_hex(TAG, param->notify.value, param->notify.value_len > 32 ? 32 : param->notify.value_len);
        }
    }
    
    log_debug("esp_gattc_cb: event=%d, gattc_if=%d", event, gattc_if);
    
    if (event == ESP_GATTC_REG_EVT) {
        log_info("ESP_GATTC_REG_EVT received: app_id=%04x, gattc_if=%d, status=%d", 
                 param->reg.app_id, gattc_if, param->reg.status);
        if (param->reg.status == ESP_GATT_OK) {
            if (param->reg.app_id == PROFILE_LOCK_CLIENT_APP_ID) {
                profile_inst.gattc_if = gattc_if;
                log_info("GATTC interface registered successfully: %d", gattc_if);
            } else {
                log_warning("ESP_GATTC_REG_EVT for different app_id: %04x (expected %04x)", 
                           param->reg.app_id, PROFILE_LOCK_CLIENT_APP_ID);
            }
        } else {
            log_error("Reg app failed, app_id=%04x, status=%d", param->reg.app_id, param->reg.status);
            return;
        }
    }
    
    // Chỉ xử lý events cho interface của chúng ta hoặc ESP_GATT_IF_NONE
    if (gattc_if != ESP_GATT_IF_NONE && gattc_if != profile_inst.gattc_if) {
        if (event == ESP_GATTC_NOTIFY_EVT) {
            log_warning("*** IGNORING NOTIFY EVENT: gattc_if mismatch (received=%d, ours=%d) ***", gattc_if, profile_inst.gattc_if);
        } else {
            log_debug("Ignoring event for different gattc_if: %d (ours: %d)", gattc_if, profile_inst.gattc_if);
        }
        return;
    }
    
    // Handle connection open event - log but forward to handler
    if (event == ESP_GATTC_OPEN_EVT) {
        log_info("ESP_GATTC_OPEN_EVT received in esp_gattc_cb: status=%d, conn_id=%d, remote_bda=%02X:%02X:%02X:%02X:%02X:%02X",
                 param->open.status, param->open.conn_id,
                 param->open.remote_bda[0], param->open.remote_bda[1], param->open.remote_bda[2],
                 param->open.remote_bda[3], param->open.remote_bda[4], param->open.remote_bda[5]);
        
        if (param->open.status != ESP_GATT_OK) {
            log_error("Connection open failed: status=%d (0x%02X)", param->open.status, param->open.status);
            // Clean up state on connection failure to free memory
            is_connected = false;
            is_service_discovered = false;
            profile_inst.conn_id = 0;
            set_state(BLE_LOCK_STATE_ERROR);
            // Notify callback of connection failure
            post_connect_callback(false, NULL);
            return;  // Don't forward failed connection
        } else {
            log_info("Connection open successful, forwarding to handler and waiting for ESP_GATTC_CONNECT_EVT");
            // Forward to handler for further processing
        }
        // Continue to forward to handler
    }
    
    // Handle connection close event for cleanup
    if (event == ESP_GATTC_CLOSE_EVT) {
        log_info("ESP_GATTC_CLOSE_EVT: status=%d", param->close.status);
        // Ensure state is cleaned up
        is_connected = false;
        is_service_discovered = false;
        profile_inst.conn_id = 0;
        set_state(BLE_LOCK_STATE_DISCONNECTED);
        return;
    }
    
    // Forward all relevant events to gattc_profile_event_handler
    if (event == ESP_GATTC_OPEN_EVT || event == ESP_GATTC_CONNECT_EVT || event == ESP_GATTC_DISCONNECT_EVT || 
        event == ESP_GATTC_SEARCH_CMPL_EVT || event == ESP_GATTC_NOTIFY_EVT ||
        event == ESP_GATTC_SEARCH_RES_EVT || event == ESP_GATTC_WRITE_CHAR_EVT ||
        event == ESP_GATTC_REG_FOR_NOTIFY_EVT || event == ESP_GATTC_CLOSE_EVT) {
        gattc_profile_event_handler(event, gattc_if, param);
    }
}

/*******************************************************************************
 * Send Connect Command Task
 ******************************************************************************/
static void send_connect_command_task(void *pvParameters)
{
    // Đợi một chút để đảm bảo notification đã được enable hoàn toàn
    vTaskDelay(500 / portTICK_PERIOD_MS);
    
    log_info("Sending CMD_CONNECT command...");
    
    // Gửi lệnh connect với timestamp hiện tại
    time_t now;
    time(&now);
    if (now > 0) {
        log_info("Sending CMD_CONNECT with timestamp: %lld", (long long)now);
        BLE_LockClient_cmdConnect((uint32_t)now);
    } else {
        log_warning("System time not set, using default timestamp");
        // Sử dụng timestamp mặc định (0 hoặc thời gian hiện tại nếu có)
        BLE_LockClient_cmdConnect((uint32_t)time(NULL));
    }
    
    // Task tự xóa sau khi hoàn thành
    vTaskDelete(NULL);
}

/*******************************************************************************
 * Public Functions
 ******************************************************************************/
esp_err_t BLE_LockClient_init(void)
{
    log_info("Initializing BLE Lock Client");
    
    memset(&profile_inst, 0, sizeof(profile_inst));
    memset(&lock_device, 0, sizeof(lock_device));
    profile_inst.gattc_cb = gattc_profile_event_handler;
    profile_inst.app_id = PROFILE_LOCK_CLIENT_APP_ID;
    profile_inst.gattc_if = ESP_GATT_IF_NONE;  // Initialize to NONE
    
    // Tạo queue cho callback events
    callback_queue = xQueueCreate(10, sizeof(callback_event_t));
    if (callback_queue == NULL) {
        log_error("Failed to create callback queue");
        return ESP_ERR_NO_MEM;
    }
    
    // Tạo task để xử lý callbacks (tránh stack overflow trong BTC_TASK)
    BaseType_t ret_task = xTaskCreate(callback_task, "ble_lock_cb", 4096, NULL, 5, &callback_task_handle);
    if (ret_task != pdPASS) {
        log_error("Failed to create callback task");
        vQueueDelete(callback_queue);
        callback_queue = NULL;
        return ESP_ERR_NO_MEM;
    }
    
    // Đăng ký callback TRƯỚC khi register app để không miss event
    esp_ble_gattc_register_callback(esp_gattc_cb);
    
    // Đợi một chút để callback được đăng ký
    vTaskDelay(100 / portTICK_PERIOD_MS);
    
    esp_err_t ret = esp_ble_gattc_app_register(PROFILE_LOCK_CLIENT_APP_ID);
    if (ret != ESP_OK) {
        log_error("GATTC app register failed: %s", esp_err_to_name(ret));
        if (callback_task_handle) {
            vTaskDelete(callback_task_handle);
            callback_task_handle = NULL;
        }
        if (callback_queue) {
            vQueueDelete(callback_queue);
            callback_queue = NULL;
        }
        return ret;
    }
    
    log_info("GATTC app registered, waiting for interface...");
    
    set_state(BLE_LOCK_STATE_IDLE);
    return ESP_OK;
}

/**
 * @brief Connect to BLE lock device
 * 
 * This function includes memory management fixes to handle occasional malloc failures
 * in the Bluetooth stack (l2cu_allocate_ccb, btc_transfer_context):
 * - Forces cleanup of existing connections before new attempts
 * - Adds delays to allow memory cleanup
 * - Implements retry logic with exponential backoff
 * - Handles connection failures gracefully
 */
esp_err_t BLE_LockClient_connect(uint8_t *mac)
{
    // Force cleanup of any existing connections first to free memory
    if (lock_state == BLE_LOCK_STATE_CONNECTING || lock_state == BLE_LOCK_STATE_CONNECTED || is_connected) {
        log_warning("Cleaning up existing connection before new connection attempt");
        BLE_LockClient_disconnect();
        // Wait for cleanup to complete and allow memory to be freed
        vTaskDelay(500 / portTICK_PERIOD_MS);
    }
    
    // Additional cleanup: ensure connection state is reset
    if (profile_inst.conn_id != 0) {
        log_warning("Force closing stale connection (conn_id=%d)", profile_inst.conn_id);
        if (profile_inst.gattc_if != ESP_GATT_IF_NONE) {
            esp_ble_gattc_close(profile_inst.gattc_if, profile_inst.conn_id);
        }
        profile_inst.conn_id = 0;
        vTaskDelay(300 / portTICK_PERIOD_MS);
    }
    
    // Kiểm tra xem gattc_if đã được khởi tạo chưa
    if (profile_inst.gattc_if == ESP_GATT_IF_NONE) {
        log_error("GATTC interface not ready, waiting for registration...");
        // Đợi một chút để ESP_GATTC_REG_EVT được nhận
        // Nếu vẫn chưa có sau 2 giây, trả về lỗi
        int retry_count = 0;
        while (profile_inst.gattc_if == ESP_GATT_IF_NONE && retry_count < 20) {
            vTaskDelay(100 / portTICK_PERIOD_MS);
            retry_count++;
        }
        
        if (profile_inst.gattc_if == ESP_GATT_IF_NONE) {
            log_error("GATTC interface still not ready after waiting");
            return ESP_ERR_INVALID_STATE;
        }
    }
    
    log_info("Connecting to lock: %02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    
    memcpy(lock_device.mac, mac, 6);
    lock_device.seq = 0;  // Reset về 0, sẽ tăng lên 1 khi gửi lệnh đầu tiên (theo tài liệu: bắt đầu từ 1)
    lock_device.has_session_key = false;
    memset(lock_device.session_key, 0, 16);
    // comm_key và is_activated giữ nguyên giá trị đã set
    
    // Generate encryption key (default key: "TWJZ" + MAC)
    BLE_LockClient_generateKey(mac, lock_device.encryption_key);
    
    // Reset service discovery
    is_service_discovered = false;
    profile_inst.service_start_handle = 0;
    profile_inst.service_end_handle = 0;
    profile_inst.char_handle = 0;
    
    set_state(BLE_LOCK_STATE_CONNECTING);
    
    esp_bd_addr_t remote_bda;
    memcpy(remote_bda, mac, 6);
    
    // Retry logic with exponential backoff to handle memory allocation failures
    esp_err_t ret = ESP_FAIL;
    int max_retries = 3;
    int retry_delay_ms = 200;
    
    for (int attempt = 0; attempt < max_retries; attempt++) {
        if (attempt > 0) {
            log_warning("Retry connection attempt %d/%d after %d ms delay", 
                        attempt + 1, max_retries, retry_delay_ms);
            vTaskDelay(retry_delay_ms / portTICK_PERIOD_MS);
            retry_delay_ms *= 2; // Exponential backoff: 200ms, 400ms, 800ms
        }
        
        log_info("Using GATTC interface: %d (attempt %d/%d)", 
                profile_inst.gattc_if, attempt + 1, max_retries);
        
        ret = esp_ble_gattc_open(profile_inst.gattc_if, remote_bda, BLE_ADDR_TYPE_PUBLIC, true);
        
        if (ret == ESP_OK) {
            log_info("Connection initiated successfully");
            return ESP_OK;
        }
        
        // Check if error is memory-related
        if (ret == ESP_ERR_NO_MEM || ret == ESP_FAIL) {
            log_warning("Memory allocation failed (attempt %d/%d): %s", 
                       attempt + 1, max_retries, esp_err_to_name(ret));
            // Force garbage collection by waiting longer
            if (attempt < max_retries - 1) {
                vTaskDelay(500 / portTICK_PERIOD_MS); // Additional delay for memory cleanup
            }
        } else {
            // Other errors, don't retry
            log_error("Failed to open connection: %s", esp_err_to_name(ret));
            set_state(BLE_LOCK_STATE_ERROR);
            return ret;
        }
    }
    
    // All retries failed
    log_error("Failed to open connection after %d attempts: %s", max_retries, esp_err_to_name(ret));
    set_state(BLE_LOCK_STATE_ERROR);
    return ret;
}

void BLE_LockClient_disconnect(void)
{
    if (is_connected && profile_inst.gattc_if != ESP_GATT_IF_NONE && profile_inst.conn_id != 0) {
        log_info("Closing GATTC connection (gattc_if=%d, conn_id=%d)", 
                profile_inst.gattc_if, profile_inst.conn_id);
        esp_ble_gattc_close(profile_inst.gattc_if, profile_inst.conn_id);
        // Wait a bit for the close to complete
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
    
    // Force reset all connection state
    is_connected = false;
    is_service_discovered = false;
    profile_inst.conn_id = 0;
    
    // Reset seq khi disconnect (theo tài liệu: mỗi kết nối BLE bắt đầu từ 1)
    lock_device.seq = 0;
    // Reset session_key khi disconnect (session key chỉ có hiệu lực trong một BLE session)
    lock_device.has_session_key = false;
    memset(lock_device.session_key, 0, 16);
    
    // Reset service handles
    profile_inst.service_start_handle = 0;
    profile_inst.service_end_handle = 0;
    profile_inst.char_handle = 0;
    
    log_info("Disconnected: seq reset to 0, session key cleared, all state reset");
    set_state(BLE_LOCK_STATE_DISCONNECTED);
}

ble_lock_state_t BLE_LockClient_getState(void)
{
    return lock_state;
}

bool BLE_LockClient_getConnectedMac(uint8_t *mac)
{
    if (mac == NULL) {
        return false;
    }
    
    if (lock_state == BLE_LOCK_STATE_CONNECTED && is_connected) {
        memcpy(mac, lock_device.mac, 6);
        return true;
    }
    
    return false;
}

bool BLE_LockClient_hasSessionKey(void)
{
    return (lock_state == BLE_LOCK_STATE_CONNECTED && is_connected && lock_device.has_session_key);
}

void BLE_LockClient_setConnectCallback(ble_lock_connect_cb_t callback)
{
    connect_callback = callback;
}

void BLE_LockClient_setResponseCallback(ble_lock_response_cb_t callback)
{
    response_callback = callback;
}

void BLE_LockClient_setStateCallback(ble_lock_state_cb_t callback)
{
    state_callback = callback;
}

esp_err_t BLE_LockClient_cmdConnect(uint32_t timestamp)
{
    uint32_t converted_time = BLE_LockClient_convertTimestamp(timestamp);
    uint8_t params[4];
    params[0] = (converted_time >> 24) & 0xFF;
    params[1] = (converted_time >> 16) & 0xFF;
    params[2] = (converted_time >> 8) & 0xFF;
    params[3] = converted_time & 0xFF;
    return send_command(CMD_CONNECT, params, 4);
}

esp_err_t BLE_LockClient_cmdHeartbeat(void)
{
    return send_command(CMD_HEARTBEAT, NULL, 0);
}

esp_err_t BLE_LockClient_cmdSyncTime(uint32_t timestamp)
{
    // Convert timestamp: TRỪ đi TIME_EPOCH_BASE khi gửi đến khóa
    uint32_t converted_time = BLE_LockClient_convertTimestamp(timestamp);
    uint8_t params[4];
    params[0] = (converted_time >> 24) & 0xFF;
    params[1] = (converted_time >> 16) & 0xFF;
    params[2] = (converted_time >> 8) & 0xFF;
    params[3] = converted_time & 0xFF;
    return send_command(CMD_SYNC_TIME, params, 4);
}

esp_err_t BLE_LockClient_cmdUnlock(void)
{
    log_info("Sending CMD_UNLOCK (0x06) with Type=0x01, ParamLen=0, using session_key");
    return send_command(CMD_UNLOCK, NULL, 0);
}

esp_err_t BLE_LockClient_cmdSetMotorParams(uint16_t forward_time, uint16_t reverse_time,
                                            uint16_t auto_close_delay, uint8_t direction)
{
    uint8_t params[7];
    params[0] = (forward_time >> 8) & 0xFF;
    params[1] = forward_time & 0xFF;
    params[2] = (reverse_time >> 8) & 0xFF;
    params[3] = reverse_time & 0xFF;
    params[4] = (auto_close_delay >> 8) & 0xFF;
    params[5] = auto_close_delay & 0xFF;
    params[6] = direction;
    return send_command(CMD_SET_MOTOR_PARAMS, params, 7);
}

esp_err_t BLE_LockClient_cmdSetVolumeLang(uint8_t volume, uint8_t language)
{
    uint8_t params[2] = {volume, language};
    return send_command(CMD_SET_VOLUME_LANG, params, 2);
}

esp_err_t BLE_LockClient_cmdReadVolume(void)
{
    return send_command(CMD_READ_VOLUME, NULL, 0);
}

esp_err_t BLE_LockClient_setCommKey(uint8_t *comm_key, bool is_activated)
{
    if (comm_key == NULL) {
        log_error("Communication key is NULL");
        return ESP_ERR_INVALID_ARG;
    }
    
    memcpy(lock_device.comm_key, comm_key, 16);
    lock_device.is_activated = is_activated;
    
    log_info("Communication key set:");
    esp_log_buffer_hex(TAG, lock_device.comm_key, 16);
    log_info("Device activated status: %s", is_activated ? "true" : "false");
    log_info("Next CMD_CONNECT will use %s", is_activated ? "comm_key" : "default key");
    
    return ESP_OK;
}

esp_err_t BLE_LockClient_cmdActivate(uint8_t *comm_key)
{
    if (comm_key == NULL) {
        log_error("Communication key is NULL");
        return ESP_ERR_INVALID_ARG;
    }
    
    log_info("Sending CMD_ACTIVATE (0x0B) with comm_key, using session_key for encryption");
    log_info("Communication key (16 bytes):");
    esp_log_buffer_hex(TAG, comm_key, 16);
    return send_command(CMD_ACTIVATE, comm_key, 16);
}

esp_err_t BLE_LockClient_cmdUnbind(void)
{
    return send_command(CMD_UNBIND, NULL, 0);
}

esp_err_t BLE_LockClient_cmdDeleteKey(uint8_t key_type, uint32_t key_id)
{
    // Validate key_type
    if (key_type != KEY_TYPE_PASSWORD && key_type != KEY_TYPE_CARD && 
        key_type != KEY_TYPE_FINGERPRINT && key_type != KEY_TYPE_OFFLINE_PASSWORD && 
        key_type != KEY_TYPE_BLUETOOTH) {
        log_error("Invalid key_type: %d", key_type);
        return ESP_ERR_INVALID_ARG;
    }
    
    uint8_t params[8];
    uint16_t param_pos = 0;
    
    // KeyType (1 byte)
    params[param_pos++] = key_type;
    
    // KeyID (4 bytes, big-endian)
    params[param_pos++] = (key_id >> 24) & 0xFF;
    params[param_pos++] = (key_id >> 16) & 0xFF;
    params[param_pos++] = (key_id >> 8) & 0xFF;
    params[param_pos++] = key_id & 0xFF;
    
    uint16_t param_len = param_pos;
    
    log_info("Sending CMD_DELETE_KEY (0x11) - Delete Key:");
    log_info("  KeyType: %d (1=Password, 2=Card, 3=Fingerprint, 4=Offline Password, 5=Bluetooth)", key_type);
    log_info("  KeyID: 0x%08" PRIx32 " (%" PRIu32 ")", key_id, key_id);
    log_info("  Param length: %d bytes", param_len);
    log_info("  Param data (hex):");
    esp_log_buffer_hex(TAG, params, param_len);
    log_info("  Using session_key for encryption");
    
    return send_command(CMD_DELETE_KEY, params, param_len);
}

esp_err_t BLE_LockClient_cmdAddPassword(uint32_t key_id, uint8_t key_permission, uint8_t enable_status,
                                         uint8_t duress_flag, uint32_t valid_from, uint32_t valid_to,
                                         const char *password, uint8_t password_len)
{
    // Validate parameters
    if (password == NULL || password_len == 0 || password_len > 16) {
        log_error("Invalid password: len=%d (must be 1-16)", password_len);
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t params[64];
    uint16_t param_pos = 0;
    
    // KeyID (4 bytes, big-endian)
    params[param_pos++] = (key_id >> 24) & 0xFF;
    params[param_pos++] = (key_id >> 16) & 0xFF;
    params[param_pos++] = (key_id >> 8) & 0xFF;
    params[param_pos++] = key_id & 0xFF;
    
    // KeyPermission (1 byte)
    params[param_pos++] = key_permission;
    
    // EnableStatus (1 byte)
    params[param_pos++] = enable_status;
    
    // DuressFlag (1 byte)
    params[param_pos++] = duress_flag;
    
    // ValidFrom (4 bytes, big-endian, deviceTime)
    params[param_pos++] = (valid_from >> 24) & 0xFF;
    params[param_pos++] = (valid_from >> 16) & 0xFF;
    params[param_pos++] = (valid_from >> 8) & 0xFF;
    params[param_pos++] = valid_from & 0xFF;
    
    // ValidTo (4 bytes, big-endian, deviceTime)
    params[param_pos++] = (valid_to >> 24) & 0xFF;
    params[param_pos++] = (valid_to >> 16) & 0xFF;
    params[param_pos++] = (valid_to >> 8) & 0xFF;
    params[param_pos++] = valid_to & 0xFF;
    
    // PasswordLen (1 byte)
    params[param_pos++] = password_len;
    for (uint8_t i = 0; i < password_len; i++) {
        if (password[i] < '0' || password[i] > '9') {
            log_error("Invalid password character: '%c' (must be 0-9)", password[i]);
            return ESP_ERR_INVALID_ARG;
        }
        // Convert ASCII digit to byte value: '0' -> 0, '1' -> 1, ..., '9' -> 9
        params[param_pos++] = password[i] - '0';  // Byte value, NOT ASCII
    }
    
    uint16_t param_len = param_pos;
    
    log_info("Sending CMD_ADD_PASSWORD (0x0D) - same as app:");
    log_info("  KeyID: 0x%08" PRIx32, key_id);
    log_info("  Permission: %d (0=Admin, 1=User)", key_permission);
    log_info("  EnableStatus: %d (0=Disabled, 1=Enabled)", enable_status);
    log_info("  DuressFlag: %d (0=normal, 1=duress)", duress_flag);
    log_info("  ValidFrom: %" PRIu32 " (0=unlimited)", valid_from);
    log_info("  ValidTo: %" PRIu32 " (0=unlimited)", valid_to);
    log_info("  Password: %.*s (len=%d)", password_len, password, password_len);
    log_info("  Param length: %d bytes", param_len);
    log_info("  Param data (hex):");
    esp_log_buffer_hex(TAG, params, param_len);
    
    return send_command(CMD_ADD_PASSWORD, params, param_len);
}

esp_err_t BLE_LockClient_cmdAddLocalKey(uint32_t key_id, uint8_t key_permission, uint8_t enable_status,
                                         uint8_t duress_flag, uint32_t valid_from, uint32_t valid_to,
                                         uint8_t key_type)
{
    // Validate key_type
    if (key_type != KEY_TYPE_CARD && key_type != KEY_TYPE_FINGERPRINT) {
        log_error("Invalid key_type for local key: %d (must be 2=Card or 3=Fingerprint)", key_type);
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t params[64];
    uint16_t param_pos = 0;
    
    // KeyID (4 bytes, big-endian)
    params[param_pos++] = (key_id >> 24) & 0xFF;
    params[param_pos++] = (key_id >> 16) & 0xFF;
    params[param_pos++] = (key_id >> 8) & 0xFF;
    params[param_pos++] = key_id & 0xFF;
    
    // KeyPermission (1 byte)
    params[param_pos++] = key_permission;
    
    // EnableStatus (1 byte)
    params[param_pos++] = enable_status;
    
    // DuressFlag (1 byte)
    params[param_pos++] = duress_flag;
    
    // ValidFrom (4 bytes, big-endian, deviceTime)
    params[param_pos++] = (valid_from >> 24) & 0xFF;
    params[param_pos++] = (valid_from >> 16) & 0xFF;
    params[param_pos++] = (valid_from >> 8) & 0xFF;
    params[param_pos++] = valid_from & 0xFF;
    
    // ValidTo (4 bytes, big-endian, deviceTime)
    params[param_pos++] = (valid_to >> 24) & 0xFF;
    params[param_pos++] = (valid_to >> 16) & 0xFF;
    params[param_pos++] = (valid_to >> 8) & 0xFF;
    params[param_pos++] = valid_to & 0xFF;
    
    // KeyType (1 byte): 2 = Card, 3 = Fingerprint
    params[param_pos++] = key_type;
    
    uint16_t param_len = param_pos;
    
    log_info("Sending CMD_ADD_LOCAL_KEY (0x0E) - Add Local Key:");
    log_info("  KeyID: 0x%08" PRIx32, key_id);
    log_info("  KeyType: %d (2=Card, 3=Fingerprint)", key_type);
    log_info("  Permission: %d (0=Admin, 1=User)", key_permission);
    log_info("  EnableStatus: %d (0=Disabled, 1=Enabled)", enable_status);
    log_info("  DuressFlag: %d (0=normal, 1=duress)", duress_flag);
    log_info("  ValidFrom: %" PRIu32 " (0=unlimited)", valid_from);
    log_info("  ValidTo: %" PRIu32 " (0=unlimited)", valid_to);
    log_info("  Param length: %d bytes", param_len);
    log_info("  Param data (hex):");
    esp_log_buffer_hex(TAG, params, param_len);
    log_info("  Note: After this command, lock will send notify CMD 0x8F (progress) and 0x93 (result)");
    
    return send_command(CMD_ADD_LOCAL_KEY, params, param_len);
}

esp_err_t BLE_LockClient_cmdAddKey(uint32_t key_id, uint8_t key_permission, uint8_t enable_status,
                                    uint8_t duress_flag, uint32_t valid_from, uint32_t valid_to,
                                    uint8_t key_type, const char *password, uint8_t password_len)
{
    // Validate parameters
    if (password == NULL || password_len == 0 || password_len > 16) {
        log_error("Invalid password: len=%d (must be 1-16)", password_len);
        return ESP_ERR_INVALID_ARG;
    }
    
    if (key_type != KEY_TYPE_PASSWORD && key_type != KEY_TYPE_CARD && 
        key_type != KEY_TYPE_FINGERPRINT && key_type != KEY_TYPE_OFFLINE_PASSWORD && 
        key_type != KEY_TYPE_BLUETOOTH) {
        log_error("Invalid key_type: %d", key_type);
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t params[64];
    uint16_t param_pos = 0;
    
    // KeyID (4 bytes, big-endian)
    params[param_pos++] = (key_id >> 24) & 0xFF;
    params[param_pos++] = (key_id >> 16) & 0xFF;
    params[param_pos++] = (key_id >> 8) & 0xFF;
    params[param_pos++] = key_id & 0xFF;
    
    // KeyPermission (1 byte)
    params[param_pos++] = key_permission;
    
    // EnableStatus (1 byte)
    params[param_pos++] = enable_status;
    
    // DuressFlag (1 byte)
    params[param_pos++] = duress_flag;
    
    // ValidFrom (4 bytes, big-endian, deviceTime)
    params[param_pos++] = (valid_from >> 24) & 0xFF;
    params[param_pos++] = (valid_from >> 16) & 0xFF;
    params[param_pos++] = (valid_from >> 8) & 0xFF;
    params[param_pos++] = valid_from & 0xFF;
    
    // ValidTo (4 bytes, big-endian, deviceTime)
    params[param_pos++] = (valid_to >> 24) & 0xFF;
    params[param_pos++] = (valid_to >> 16) & 0xFF;
    params[param_pos++] = (valid_to >> 8) & 0xFF;
    params[param_pos++] = valid_to & 0xFF;
    
    // KeyType (1 byte)
    params[param_pos++] = key_type;
    
    // KeyTypeParams: For Password
    if (key_type == KEY_TYPE_PASSWORD) {
        // PasswordLen (1 byte)
        params[param_pos++] = password_len;
        
        // Password (n bytes) - ASCII encoding
        for (uint8_t i = 0; i < password_len; i++) {
            if (password[i] < '0' || password[i] > '9') {
                log_error("Invalid password character: '%c' (must be 0-9)", password[i]);
                return ESP_ERR_INVALID_ARG;
            }
            params[param_pos++] = password[i];  // ASCII encoding
        }
    } else {
        // For other key types, KeyTypeParams would be different
        // For now, only Password is implemented
        log_error("KeyType %d not yet implemented (only Password=1 is supported)", key_type);
        return ESP_ERR_NOT_SUPPORTED;
    }
    
    uint16_t param_len = param_pos;
    
    log_info("Sending CMD_ADD_KEY (0x1E):");
    log_info("  KeyID: 0x%08" PRIx32, key_id);
    log_info("  KeyType: %d (1=Password)", key_type);
    log_info("  Permission: %d (0=Admin, 1=User)", key_permission);
    log_info("  EnableStatus: %d (0=Disabled, 1=Enabled)", enable_status);
    log_info("  DuressFlag: %d (0=normal, 1=duress)", duress_flag);
    log_info("  ValidFrom: %" PRIu32 " (0=unlimited)", valid_from);
    log_info("  ValidTo: %" PRIu32 " (0=unlimited)", valid_to);
    log_info("  Password: %.*s (len=%d)", password_len, password, password_len);
    log_info("  Param length: %d bytes", param_len);
    
    return send_command(CMD_ADD_KEY, params, param_len);
}

void BLE_LockClient_generateKey(uint8_t *mac, uint8_t *key)
{
    // Key = "TWJZ" + MAC (without colons)
    const char *prefix = "TWJZ";
    memcpy(key, prefix, 4);
    
    // Convert MAC to hex string (uppercase, no colons)
    for (int i = 0; i < 6; i++) {
        uint8_t high = (mac[i] >> 4) & 0x0F;
        uint8_t low = mac[i] & 0x0F;
        key[4 + i * 2] = (high < 10) ? ('0' + high) : ('A' + high - 10);
        key[4 + i * 2 + 1] = (low < 10) ? ('0' + low) : ('A' + low - 10);
    }
    
    log_debug("Generated key: %.*s", 16, key);
}

uint32_t BLE_LockClient_convertTimestamp(uint32_t timestamp)
{
    if (timestamp >= TIME_EPOCH_BASE) {
        return timestamp - TIME_EPOCH_BASE;
    }
    return 0;
}

uint32_t BLE_LockClient_restoreTimestamp(uint32_t timestamp)
{
    return timestamp + TIME_EPOCH_BASE;
}

