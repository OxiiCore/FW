#pragma once

#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OXII_ARRAY_SIZE(array) (sizeof(array) / sizeof((array)[0]))


void oxii_common_hex_to_str(const uint8_t* data, uint16_t data_len, char* output);
float oxii_common_get_precise_jitter(uint8_t percent) ;
int oxii_common_random_int_range(int min, int max);
void oxii_common_print_button_state(uint8_t data, const char* tag);

#ifdef __cplusplus
}
#endif
