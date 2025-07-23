#include "oxii_voice.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include <stdio.h>
#include <stdlib.h>

#define UART_VOICE_BUF_SIZE     256

static const char *TAG = "OXII_VOICE";
static QueueHandle_t voice_queue; /**< UART event queue handle */
static QueueHandle_t voice_cmd_queue; /**< Voice command queue for app_main */

// Static array lưu button labels cho 4 nút
static uint8_t cached_button_labels[4] = {0, 0, 0, 0};

// Hàm parse voice command từ dữ liệu nhận được
bool oxii_voice_parse_command(const char *data, oxii_voice_command_t *cmd)
{
    if (!data || !cmd) {
        return false;
    }
    
    // Khởi tạo struct
    memset(cmd, 0, sizeof(oxii_voice_command_t));
    cmd->timestamp = xTaskGetTickCount();
    cmd->is_valid = false;
    
    // Chỉ parse các gói tin có format "Get command(...)"
    if (!strstr(data, "Get command(")) {
        return false;
    }
    
    // Extract command text (between ": " and ", Score=")
    char *start = strstr(data, ": ");
    char *end = strstr(data, ", Score=");
    if (start && end && end > start) {
        start += 2; // Skip ": "
        int len = end - start;
        if (len > 0 && len < sizeof(cmd->command_text)) {
            strncpy(cmd->command_text, start, len);
            cmd->command_text[len] = '\0';
        }
    }
    
    // Parse Score
    char *score_pos = strstr(data, "Score=");
    if (score_pos) {
        cmd->score = atoi(score_pos + 6);
    }
    
    // Parse SG_Diff
    char *sg_diff_pos = strstr(data, "SG_Diff=");
    if (sg_diff_pos) {
        cmd->sg_diff = atoi(sg_diff_pos + 8);
    }
    
    // Parse Energy
    char *energy_pos = strstr(data, "Energy=");
    if (energy_pos) {
        cmd->energy = atoi(energy_pos + 7);
    }
    
    // Parse MapID
    char *mapid_pos = strstr(data, "MapID=");
    if (mapid_pos) {
        cmd->map_id = (voice_map_id_t)atoi(mapid_pos + 6);
    } else {
        cmd->map_id = VOICE_MAP_ID_TRIGGER;
    }
    
    cmd->is_valid = true;
    return true;
}

static void uart_voice_rx_task(void *arg)
{
    uart_event_t event;
    uint8_t *rx_data = (uint8_t *) malloc(UART_VOICE_BUF_SIZE);
    ESP_ERROR_CHECK(rx_data == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    while (1)
    {
        // Wait for event from queue with timeout
        if (xQueueReceive(voice_queue, (void *)&event, portMAX_DELAY)) {
            memset(rx_data, 0, UART_VOICE_BUF_SIZE);

            switch (event.type) {
                case UART_DATA: {
                    // Read data from UART with timeout
                    int bytes_read = uart_read_bytes(UART_NUM_1, rx_data, event.size, pdMS_TO_TICKS(100));
                    
                    if (bytes_read > 0) {
                        // Parse voice command
                        oxii_voice_command_t cmd;
                        if (oxii_voice_parse_command((const char*)rx_data, &cmd)) {
                            ESP_LOGI(TAG, "✅ Voice Command: [%s] Score=%d, SG_Diff=%d, Energy=%d, MapID=%d", 
                                    cmd.command_text, cmd.score, cmd.sg_diff, cmd.energy, cmd.map_id);
                            
                            // Gửi command vào queue để app_main xử lý
                            if (voice_cmd_queue) {
                                if (xQueueSend(voice_cmd_queue, &cmd, pdMS_TO_TICKS(10)) != pdTRUE) {
                                    ESP_LOGW(TAG, "Voice command queue full, dropped command");
                                }
                            }
                        } else {
                            ESP_LOGD(TAG, "❌ Không phải voice command hợp lệ, bỏ qua");
                        }
                    } else {
                        ESP_LOGE(TAG, "Failed to read UART data");
                    }
                    break;
                }
                    
                case UART_FIFO_OVF:
                    uart_flush_input(UART_NUM_1);
                    xQueueReset(voice_queue);
                    break;
                    
                default:
                    break;
            }
        }
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
    
    free(rx_data);
    vTaskDelete(NULL);
}

void oxii_voice_init(void)
{
    const uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .rx_flow_ctrl_thresh = 122,
        .source_clk = UART_SCLK_APB,
    };

    // Tạo queue cho voice command (lưu tối đa 5 commands)
    voice_cmd_queue = xQueueCreate(5, sizeof(oxii_voice_command_t));

    uart_driver_install(UART_NUM_1, 
                        UART_VOICE_BUF_SIZE * 2,
                        UART_VOICE_BUF_SIZE * 2,
                        10,
                        &voice_queue, 0);
    uart_param_config(UART_NUM_1, &uart_config);
    uart_set_pin(UART_NUM_1, 
                 GPIO_NUM_18,
                 GPIO_NUM_17,
                 UART_PIN_NO_CHANGE,
                 UART_PIN_NO_CHANGE);
    xTaskCreatePinnedToCore(uart_voice_rx_task, "uart_voice_rx_task", 3*1024, NULL, 4, NULL, 1);
}

void oxii_voice_get_ra_info(void)
{
    // Implementation if needed
}

void oxii_voice_send_data(char *data, size_t len)
{
    if (data && len > 0) {
        uart_write_bytes(UART_NUM_1, data, len);
    }
}

bool oxii_voice_receive_ok(uint8_t* bufout, uint16_t bufsize, uint16_t* lenCoreBslOut, uint16_t lenExpect)
{
    uint16_t timeOutCount = 1000;
    bool ret;
    ret = true;
    uint16_t len = 0;

    /* ---- Store the received data ---- */
    while (len < lenExpect)
    {
        uart_get_buffered_data_len(UART_NUM_1, (size_t*)&len);
        vTaskDelay(3/portTICK_PERIOD_MS);
        timeOutCount--;

        if (timeOutCount == 0)
        {
            len = uart_read_bytes(UART_NUM_1, bufout, bufsize, 0);
            ESP_LOGE(TAG, "Timeout Recsize: len %d, time %d\n", len, timeOutCount);
            return false;
        }
    }
    
    len = uart_read_bytes(UART_NUM_1, bufout, bufsize, 0);
    // log_buf_mcuRsp(bufout, len);

    if (len != lenExpect) return false;

    //0-sod, 1-lenH, 2- lenL, 3-RSPCOM, 4..., SUM, ETX
    if (bufout[0] != 0x81 || bufout[len - 1] != 0x03) return false;

    uint8_t cks = oxii_voice_checksum(bufout + 1, len - 3);
    cks = cks + bufout[len - 2];
    if (cks != 0) return false;

    *lenCoreBslOut = ((uint16_t)bufout[1] << 8) + bufout[2];
    return (ret);
}

uint8_t oxii_voice_checksum(uint8_t* buf, uint16_t length)
{
    uint8_t cks = 0;
    for (uint16_t i = 0; i < length; i++)
    {
        cks += buf[i];
    }
    return (uint8_t)cks;
}
// Hàm để app_main lấy voice command đã parse
bool oxii_voice_get_command(oxii_voice_command_t *cmd, uint32_t timeout_ms)
{
    if (!cmd || !voice_cmd_queue) {
        return false;
    }
    
    return xQueueReceive(voice_cmd_queue, cmd, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

// Cập nhật button labels (alias cho sync - để tương thích với code cũ)
void oxii_voice_sync_button_labels(uint8_t *btn_labels)
{
    for (uint8_t i = 0; i < 4; i++) {
        cached_button_labels[i] = btn_labels[i];
    }
    
    ESP_LOGI(TAG, "🔄 Đồng bộ button labels: [%d, %d, %d, %d]", 
            cached_button_labels[0], cached_button_labels[1], 
            cached_button_labels[2], cached_button_labels[3]);
}

// Tìm button index theo label từ cache
void oxii_voice_find_button_by_label(uint8_t target_label, uint8_t *array)
{
    for (uint8_t i = 0; i < 4; i++) {
        if (cached_button_labels[i] == target_label) {
            array[i] = 1;
        }
    }
}

// Hàm khởi tạo pin
void oxii_voice_pin_init(void)
{
    gpio_config_t io_conf = {0};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << VOICE_RES_PIN) | (1ULL << VOICE_MD_PIN);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&io_conf);    
    gpio_set_level(VOICE_MD_PIN, 1);
    gpio_set_level(VOICE_RES_PIN, 1);
    ESP_LOGW(TAG, "🔄 Voice pin init");
}

// Hàm hủy khởi tạo pin
void oxii_voice_pin_deinit(void)
{
    gpio_reset_pin(VOICE_RES_PIN);
    gpio_reset_pin(VOICE_MD_PIN);
    ESP_LOGW(TAG, "🔄 Voice pin deinit");
}

// Hàm vào chế độ boot
void oxii_voice_boot_mode_entry(void)
{
    ESP_LOGW(TAG, "🔄 Voice boot mode entry");
    gpio_set_level(VOICE_MD_PIN, 0);
    gpio_set_level(VOICE_RES_PIN, 0);
    vTaskDelay(10/portTICK_PERIOD_MS); 
    gpio_set_level(VOICE_RES_PIN, 1);           /* RES# = 1 */
    vTaskDelay(10/portTICK_PERIOD_MS);
}

// Hàm thoát chế độ boot
void oxii_mcu_voice_boot_mode_release(bool status)
{
    ESP_LOGW(TAG, "🔄 Voice boot mode release");
    gpio_set_level(VOICE_MD_PIN, 1);            /* MD = high : single chip mode */
    gpio_set_level(VOICE_RES_PIN, 0);           /* RES# = 0 */
    vTaskDelay(10/portTICK_PERIOD_MS);          /* Wait for 10ms over */
    gpio_set_level(VOICE_RES_PIN, 1);           /* RES# = 1 */
}

// Hàm xóa dữ liệu UART
void oxii_voice_uart_flush_input(void)
{
    uart_flush_input(UART_NUM_1);
}

// Hàm đồng bộ
bool oxii_voice_synchonous(void)
{
    oxii_voice_boot_mode_entry();
    oxii_voice_uart_flush_input();
    ESP_LOGW(TAG, "Synchonous Prepare...");
    vTaskDelay(100/portTICK_PERIOD_MS);
    return true;
}

// Hàm hỏi thông tin
bool oxii_voice_inquiry(void)
{
    ESP_LOGW(TAG, "🔄 Voice inquiry");
    uint8_t fr[6] = {0x01, 0x00, 0x01, 0x00, 0xFF, 0x03};
    oxii_voice_send_data((char*)fr, 6);
    uart_wait_tx_done(UART_NUM_1, 10/portTICK_PERIOD_MS);
    
    uint8_t buf[7] = {0xFF};
    uint16_t lenCore;
    if (oxii_voice_receive_ok((uint8_t*)buf, 7, &lenCore, 7) == false) return false;

    if (buf[3] == 0x00 && buf[4] == 0x00) return true;
    else return false;
}

// Hàm thay đổi baud rate
bool oxii_voice_change_baud(uint32_t baud)
{
    uint8_t fr[10] = {0x01, 0x00, 0x05, 0x34, 0x00, 0x00, 0x25, 0x80, 0x22, 0x03};
    fr[4] = baud >> 24;
    fr[5] = baud >> 16;
    fr[6] = baud >> 8;
    fr[7] = baud;
    fr[8] = 0 - oxii_voice_checksum(&fr[1], 7);
    oxii_voice_send_data((char*)fr, 10);
    uart_wait_tx_done(UART_NUM_1, 10/portTICK_PERIOD_MS);

    uint8_t buf[7] = {0xFF};
    uint16_t lenCore;
    if (oxii_voice_receive_ok((uint8_t*)buf, 7, &lenCore, 7) == false) return false;

    if (buf[3] == 0x34 && buf[4] == 0x00) return true;
    else return false;
}

void oxii_voice_change_to(uint32_t baud, bool status)
{
    vTaskDelay(52/portTICK_PERIOD_MS);          /* Wait for 52ms over */
    uart_set_baudrate(UART_NUM_1, baud);
}

bool oxii_voice_get_signature(void)
{
    uint8_t fr[6] = {0x01, 0x00, 0x01, 0x3A, 0xC5, 0x03};
    oxii_voice_send_data((char*)fr, 6);
    uart_wait_tx_done(UART_NUM_1, 10/portTICK_PERIOD_MS);

    uint8_t buf[18] = {0xFF};
    uint16_t lenCore;
    if (oxii_voice_receive_ok((uint8_t*)buf, 18, &lenCore, 18) == false) return false;

    if (buf[3] == 0x3A) 
    {
        ESP_LOGW(TAG, "🔄 Voice get signature");
        return true;
    }
    else return false;
}

bool oxii_voice_get_area_info(void)
{
    // Implementation if needed
    return true;
}

bool oxii_voice_erase_command(void)
{
    // Implementation if needed
    return true;
}

bool oxii_voice_command_send_data(void)
{
    // Implementation if needed
    return true;
}

bool oxii_voice_check_data(void)
{
    // Implementation if needed
    return true;
}


void oxii_voice_boot_mode_release(bool status)
{
    uart_flush_input(UART_NUM_1);

    oxii_voice_change_to(115200, false);
    
    oxii_mcu_voice_boot_mode_release(status);
    oxii_voice_pin_deinit();
}
