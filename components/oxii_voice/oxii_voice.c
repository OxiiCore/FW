#include "oxii_voice.h"
#include "driver/uart.h"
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
    xTaskCreatePinnedToCore(uart_voice_rx_task, "uart_voice_rx_task", 3*1024, NULL, 5, NULL, 1);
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