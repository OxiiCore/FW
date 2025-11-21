#ifndef HC595_H
#define HC595_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Initialize 74HC595 driver
esp_err_t hc595_init(void);

// Set relay state (relay 0-3, state: true=ON, false=OFF)
esp_err_t hc595_set_relay(uint8_t relay_idx, bool state);

// Get relay state
bool hc595_get_relay(uint8_t relay_idx);

// Set all relays at once (4 bits: bit0=RLY1, bit1=RLY2, bit2=RLY3, bit3=RLY4)
esp_err_t hc595_set_all(uint8_t relay_states);

// Test function: toggle all relays one by one
esp_err_t hc595_test_all(void);

#ifdef __cplusplus
}
#endif

#endif // HC595_H

