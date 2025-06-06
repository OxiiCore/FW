#include "oxii_common.h"
#include "esp_random.h"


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