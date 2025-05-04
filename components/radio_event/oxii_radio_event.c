#include "oxii_radio_event.h"

// Định nghĩa event group handle
static EventGroupHandle_t x_event_group = NULL;

// Khởi tạo event group
void oxii_radio_event_init(void) 
{
    if (x_event_group == NULL) {
        x_event_group = xEventGroupCreate();
    }
}

// Hủy event group
void oxii_radio_event_deinit(void) 
{
    if (x_event_group != NULL) {
        vEventGroupDelete(x_event_group);
        x_event_group = NULL;
    }
}

// Lấy handle của event group
EventGroupHandle_t oxii_radio_event_get_handle(void) 
{
    return x_event_group;
}

// Đặt bit trong event group
void oxii_radio_event_set_bits(EventBits_t ux_bits_to_set) 
{
    if (x_event_group != NULL) {
        xEventGroupSetBits(x_event_group, ux_bits_to_set);
    }
}

// Xóa bit trong event group
void oxii_radio_event_clear_bits(EventBits_t ux_bits_to_clear)
{
    if (x_event_group != NULL) {
        xEventGroupClearBits(x_event_group, ux_bits_to_clear);
    }
}

// Đợi bit trong event group
EventBits_t oxii_radio_event_wait_bits(EventBits_t ux_bits_to_wait_for, 
                                      BaseType_t x_clear_on_exit,
                                      BaseType_t x_wait_for_all_bits,
                                      TickType_t x_ticks_to_wait)
                                      {
    if (x_event_group != NULL) {
        return xEventGroupWaitBits(x_event_group,
                                 ux_bits_to_wait_for,
                                 x_clear_on_exit,
                                 x_wait_for_all_bits,
                                 x_ticks_to_wait);
    }
    return 0;
}

// Lấy giá trị của các bit được chỉ định trong event group
EventBits_t oxii_radio_event_get_bits(EventBits_t ux_bits_to_get)
{
    if (x_event_group != NULL) {
        return xEventGroupGetBits(x_event_group) & ux_bits_to_get;
    }
    return 0;
} 