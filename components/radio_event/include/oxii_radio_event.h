#ifndef OXII_RADIO_EVENT_GROUP_H
#define OXII_RADIO_EVENT_GROUP_H

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#include "oxii_radio_bits.h"

#ifdef __cplusplus
extern "C" {
#endif

// Khởi tạo event group
void oxii_radio_event_init(void);

// Hủy event group
void oxii_radio_event_deinit(void);

// Lấy giá trị của các bit được chỉ định trong event group
EventBits_t oxii_radio_event_get_bits(EventBits_t ux_bits_to_get);

// Lấy handle của event group
EventGroupHandle_t oxii_radio_event_get_handle(void);

// Đặt bit trong event group
void oxii_radio_event_set_bits(EventBits_t ux_bits_to_set);

// Xóa bit trong event group
void oxii_radio_event_clear_bits(EventBits_t ux_bits_to_clear);

// Đợi bit trong event group
EventBits_t oxii_radio_event_wait_bits(EventBits_t ux_bits_to_wait_for, 
                                      BaseType_t x_clear_on_exit,
                                      BaseType_t x_wait_for_all_bits,
                                      TickType_t x_ticks_to_wait);

#ifdef __cplusplus
}
#endif

#endif // OXII_RADIO_EVENT_GROUP_H 