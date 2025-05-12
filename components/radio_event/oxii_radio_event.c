#include "oxii_radio_event.h"

// Định nghĩa event group handle và semaphore
static EventGroupHandle_t x_event_group = NULL;
static SemaphoreHandle_t x_event_semaphore = NULL;

// Khởi tạo event group và semaphore
void oxii_radio_event_init(void) 
{
    x_event_group = xEventGroupCreate();
    x_event_semaphore = xSemaphoreCreateMutex();
}

// Hủy event group và semaphore
void oxii_radio_event_deinit(void) 
{
    if (x_event_group != NULL) {
        vEventGroupDelete(x_event_group);
        x_event_group = NULL;
    }
    if (x_event_semaphore != NULL) {
        vSemaphoreDelete(x_event_semaphore);
        x_event_semaphore = NULL;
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
    if (x_event_group != NULL && x_event_semaphore != NULL) {
        if (xSemaphoreTake(x_event_semaphore, portMAX_DELAY) == pdTRUE) {
            xEventGroupSetBits(x_event_group, ux_bits_to_set);
            xSemaphoreGive(x_event_semaphore);
        }
    }
}

// Xóa bit trong event group
void oxii_radio_event_clear_bits(EventBits_t ux_bits_to_clear)
{
    if (x_event_group != NULL && x_event_semaphore != NULL) {
        if (xSemaphoreTake(x_event_semaphore, portMAX_DELAY) == pdTRUE) {
            xEventGroupClearBits(x_event_group, ux_bits_to_clear);
            xSemaphoreGive(x_event_semaphore);
        }
    }
}

// Đợi bit trong event group
EventBits_t oxii_radio_event_wait_bits(EventBits_t ux_bits_to_wait_for, 
                                      BaseType_t x_clear_on_exit,
                                      BaseType_t x_wait_for_all_bits,
                                      TickType_t x_ticks_to_wait)
{
    EventBits_t bits = 0;
    if (x_event_group != NULL && x_event_semaphore != NULL) {
        if (xSemaphoreTake(x_event_semaphore, portMAX_DELAY) == pdTRUE) {
            bits = xEventGroupWaitBits(x_event_group,
                                     ux_bits_to_wait_for,
                                     x_clear_on_exit,
                                     x_wait_for_all_bits,
                                     x_ticks_to_wait);
            xSemaphoreGive(x_event_semaphore);
        }
    }
    return bits;
}

// Lấy giá trị của các bit được chỉ định trong event group
EventBits_t oxii_radio_event_get_bits(EventBits_t ux_bits_to_get)
{
    EventBits_t bits = 0;
    if (x_event_group != NULL && x_event_semaphore != NULL) {
        if (xSemaphoreTake(x_event_semaphore, portMAX_DELAY) == pdTRUE) {
            bits = xEventGroupGetBits(x_event_group) & ux_bits_to_get;
            xSemaphoreGive(x_event_semaphore);
        }
    }
    return bits;
} 