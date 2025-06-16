// components/oxii_ir_remote/src/oxii_ir_remote.cpp
#include "oxii_ir_remote.h"
#include "IRremoteESP8266.h"
#include "IRsend.h"
#include "esp_log.h"
#include <cstring>
#include <cstdlib>

static const char *TAG = "OXII_IR_REMOTE";
static IRsend *ir_send = nullptr;

extern "C" void oxii_ir_remote_init(void)
{
    ir_send = new IRsend(OXII_IR_SEND_PIN);
    ir_send->begin();
    
    ESP_LOGI(TAG, "IR remote initialized - Send Pin: GPIO%d", OXII_IR_SEND_PIN);
}

// Chuyển đổi hex string thành byte array
static esp_err_t hex_string_to_bytes(const char *hex_string, uint8_t **data, uint16_t *length)
{
    if (!hex_string || !data || !length) {
        return ESP_ERR_INVALID_ARG;
    }
    
    size_t hex_len = strlen(hex_string);
    if (hex_len % 2 != 0) {
        ESP_LOGE(TAG, "Invalid hex string length: %zu", hex_len);
        return ESP_ERR_INVALID_ARG;
    }
    
    *length = hex_len / 2;
    *data = (uint8_t*)malloc(*length);
    if (!*data) {
        return ESP_ERR_NO_MEM;
    }
    
    for (int i = 0; i < *length; i++) {
        char hex_byte[3] = {hex_string[i*2], hex_string[i*2+1], '\0'};
        (*data)[i] = (uint8_t)strtol(hex_byte, NULL, 16);
    }
    
    return ESP_OK;
}

extern "C" esp_err_t oxii_ir_remote_send(const oxii_ir_command_t *cmd)
{
    if (!cmd || !ir_send) {
        return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "Sending IR - Protocol: %s, Type: %d", cmd->protocol, cmd->data_type);
    
    // Xử lý theo data type
    if (cmd->data_type == OXII_IR_DATA_TYPE_CODE) {
        // Simple code
        ESP_LOGI(TAG, "Code: 0x%llX, Bits: %d", cmd->simple.code, cmd->simple.bits);
        
        // Gửi theo protocol
        if (strcasecmp(cmd->protocol, "NEC") == 0) {
            ir_send->sendNEC(cmd->simple.code, cmd->simple.bits, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Samsung") == 0) {
            if (cmd->simple.bits == 36) {
                // Samsung Smart TV sử dụng 36-bit protocol
                ir_send->sendSamsung36(cmd->simple.code, cmd->simple.bits, cmd->repeat);
            } else {
                // Samsung TV thường sử dụng 32-bit protocol
                ir_send->sendSAMSUNG(cmd->simple.code, cmd->simple.bits, cmd->repeat);
            }
        } else if (strcasecmp(cmd->protocol, "Samsung36") == 0) {
            ir_send->sendSamsung36(cmd->simple.code, cmd->simple.bits, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "LG") == 0) {
            ir_send->sendLG(cmd->simple.code, cmd->simple.bits, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Sony") == 0) {
            ir_send->sendSony(cmd->simple.code, cmd->simple.bits, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Panasonic") == 0) {
            ir_send->sendPanasonic64(cmd->simple.code, cmd->simple.bits, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "JVC") == 0) {
            ir_send->sendJVC(cmd->simple.code, cmd->simple.bits, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "RC5") == 0) {
            ir_send->sendRC5(cmd->simple.code, cmd->simple.bits, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "RC6") == 0) {
            ir_send->sendRC6(cmd->simple.code, cmd->simple.bits, cmd->repeat);
        } else {
            ESP_LOGW(TAG, "Unknown simple protocol: %s, using NEC", cmd->protocol);
            ir_send->sendNEC(cmd->simple.code, cmd->simple.bits, cmd->repeat);
        }
        
    } else if (cmd->data_type == OXII_IR_DATA_TYPE_RAW) {
        // Raw data
        ESP_LOGI(TAG, "Raw data length: %d", cmd->raw.length);
        ESP_LOG_BUFFER_HEX(TAG, cmd->raw.data, cmd->raw.length);
        
        // Gửi theo protocol AC
        if (strcasecmp(cmd->protocol, "Fujitsu") == 0) {
            ir_send->sendFujitsuAC(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Daikin") == 0) {
            ir_send->sendDaikin(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Mitsubishi") == 0) {
            ir_send->sendMitsubishiAC(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Samsung_AC") == 0) {
            ir_send->sendSamsungAC(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "LG_AC") == 0) {
            // LG AC cần special handling
            ir_send->sendLG(*(uint32_t*)cmd->raw.data, 32, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Sharp_AC") == 0) {
            ir_send->sendSharpAc(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Panasonic_AC") == 0) {
            ir_send->sendPanasonicAC(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Hitachi_AC") == 0) {
            ir_send->sendHitachiAC(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Gree") == 0) {
            ir_send->sendGree(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Toshiba_AC") == 0) {
            ir_send->sendToshibaAC(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Haier_AC") == 0) {
            ir_send->sendHaierAC(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Whirlpool_AC") == 0) {
            ir_send->sendWhirlpoolAC(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else if (strcasecmp(cmd->protocol, "Electra_AC") == 0) {
            ir_send->sendElectraAC(cmd->raw.data, cmd->raw.length, cmd->repeat);
        } else {
            ESP_LOGE(TAG, "Unsupported raw protocol: %s", cmd->protocol);
            return ESP_ERR_NOT_SUPPORTED;
        }
        
    } else if (cmd->data_type == OXII_IR_DATA_TYPE_HEX_STRING) {
        // Hex string - convert to raw and send
        uint8_t *data;
        uint16_t length;
        
        esp_err_t ret = hex_string_to_bytes(cmd->hex.hex_string, &data, &length);
        if (ret != ESP_OK) {
            return ret;
        }
        
        ESP_LOGI(TAG, "Hex string: %s -> %d bytes", cmd->hex.hex_string, length);
        ESP_LOG_BUFFER_HEX(TAG, data, length);
        
        // Tạo temporary raw command
        oxii_ir_command_t temp_cmd = *cmd;
        temp_cmd.data_type = OXII_IR_DATA_TYPE_RAW;
        temp_cmd.raw.data = data;
        temp_cmd.raw.length = length;
        
        ret = oxii_ir_remote_send(&temp_cmd);
        
        free(data);
        return ret;
        
    } else {
        ESP_LOGE(TAG, "Invalid data type: %d", cmd->data_type);
        return ESP_ERR_INVALID_ARG;
    }
    
    return ESP_OK;
}

// ===== HELPER FUNCTIONS =====

extern "C" esp_err_t oxii_ir_create_simple_command(const char *protocol, uint64_t code, 
                                                   uint16_t bits, oxii_ir_command_t *cmd)
{
    if (!protocol || !cmd) {
        return ESP_ERR_INVALID_ARG;
    }
    
    memset(cmd, 0, sizeof(oxii_ir_command_t));
    strncpy(cmd->protocol, protocol, sizeof(cmd->protocol) - 1);
    cmd->data_type = OXII_IR_DATA_TYPE_CODE;
    cmd->simple.code = code;
    cmd->simple.bits = bits;
    cmd->repeat = 0;
    
    return ESP_OK;
}

extern "C" esp_err_t oxii_ir_create_raw_command(const char *protocol, const uint8_t *data, 
                                                uint16_t length, oxii_ir_command_t *cmd)
{
    if (!protocol || !data || !cmd) {
        return ESP_ERR_INVALID_ARG;
    }
    
    memset(cmd, 0, sizeof(oxii_ir_command_t));
    strncpy(cmd->protocol, protocol, sizeof(cmd->protocol) - 1);
    cmd->data_type = OXII_IR_DATA_TYPE_RAW;
    cmd->raw.data = (uint8_t*)data;  // Note: không copy, chỉ reference
    cmd->raw.length = length;
    cmd->repeat = 0;
    
    return ESP_OK;
}

extern "C" esp_err_t oxii_ir_create_hex_command(const char *protocol, const char *hex_string, 
                                                oxii_ir_command_t *cmd)
{
    if (!protocol || !hex_string || !cmd) {
        return ESP_ERR_INVALID_ARG;
    }
    
    memset(cmd, 0, sizeof(oxii_ir_command_t));
    strncpy(cmd->protocol, protocol, sizeof(cmd->protocol) - 1);
    cmd->data_type = OXII_IR_DATA_TYPE_HEX_STRING;
    cmd->hex.hex_string = (char*)hex_string;  // Note: không copy, chỉ reference
    cmd->repeat = 0;
    
    return ESP_OK;
}

extern "C" void oxii_ir_free_command(oxii_ir_command_t *cmd)
{
    // Hiện tại không cần free gì vì chỉ reference pointer
    // Nếu sau này copy data thì sẽ free ở đây
}

// ===== QUICK SEND FUNCTIONS =====

extern "C" esp_err_t oxii_ir_send_code(const char *protocol, uint64_t code, uint16_t bits)
{
    oxii_ir_command_t cmd;
    esp_err_t ret = oxii_ir_create_simple_command(protocol, code, bits, &cmd);
    if (ret != ESP_OK) {
        return ret;
    }
    
    return oxii_ir_remote_send(&cmd);
}

extern "C" esp_err_t oxii_ir_send_raw(const char *protocol, const uint8_t *data, uint16_t length)
{
    oxii_ir_command_t cmd;
    esp_err_t ret = oxii_ir_create_raw_command(protocol, data, length, &cmd);
    if (ret != ESP_OK) {
        return ret;
    }
    
    return oxii_ir_remote_send(&cmd);
}

extern "C" esp_err_t oxii_ir_send_hex(const char *protocol, const char *hex_string)
{
    oxii_ir_command_t cmd;
    esp_err_t ret = oxii_ir_create_hex_command(protocol, hex_string, &cmd);
    if (ret != ESP_OK) {
        return ret;
    }
    
    return oxii_ir_remote_send(&cmd);
}