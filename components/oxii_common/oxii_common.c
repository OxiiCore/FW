#include "oxii_common.h"
#include "esp_random.h"
#include "esp_log.h"
#include <string.h>

void oxii_common_hex_to_str(const uint8_t* data, uint16_t data_len, char* output)
{
    for (uint16_t i = 0; i < data_len; i++) {
        sprintf(&output[i * 2], "%02x", data[i]);
    }
    output[data_len * 2] = '\0';
}

float oxii_common_get_precise_jitter(uint8_t percent) 
{
    // Sử dụng giá trị ngẫu nhiên chuẩn hóa [0,1)
    float random_unit = (float)esp_random() / (float)UINT32_MAX;
    
    // Áp dụng jitter ±10%
    return 1.0f + (random_unit * 2.0f - 1.0f) * (percent/100.0f);
}

int oxii_common_random_int_range(int min, int max) 
{
    if (min >= max) return min; // tránh lỗi logic

    uint32_t rand_val = esp_random(); // số ngẫu nhiên 32-bit
    return min + (rand_val % (max - min + 1));
}

void oxii_common_print_button_state(uint8_t data, const char* tag)
{
    uint8_t button_mask = (data >> 4) & 0x0f;  // 4 bit MSB - vị trí nút
    uint8_t state_mask = data & 0x0f;          // 4 bit LSB - trạng thái
    
    char button_info[128];
    int pos = sprintf(button_info, "🎛️ Data: 0x%02X, Trạng thái nút: ", data);
    
    // Gộp trạng thái cho từng nút (1-4) vào một chuỗi
    for (uint8_t i = 0; i < 4; i++) {
        if ((button_mask >> i) & 0x01) {  // Nếu nút này có vị trí = 1
            uint8_t button_id = i + 1;    // Nút 1-4
            uint8_t state = (state_mask >> i) & 0x01;  // Trạng thái của nút này
            
            pos += sprintf(button_info + pos, "Nút%d:%s ", button_id, state ? "BẬT" : "TẮT");
        }
    }
    
    ESP_LOGI(tag, "%s", button_info);
}