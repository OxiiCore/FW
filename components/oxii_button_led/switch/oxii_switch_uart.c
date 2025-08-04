#include <string.h>

#include "esp_log.h"
#include "driver/uart.h"
#include "oxii_switch_uart.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define OXII_UART_TOUCH_BUF_SIZE    128    /**< Size of UART buffer in bytes */
#define OXII_UART_TOUCH_QUEUE_LEN   10     /**< Length of UART event queue */
#define OXII_UART_TOUCH_TIMEOUT_MS  100    /**< Timeout for UART operations in milliseconds */

/* LED  RGB ------------------------------------------------------------*/
#define OXII_LED_RGB_RED_PIN        GPIO_NUM_13
#define OXII_LED_RGB_GREEN_PIN      GPIO_NUM_14
#define OXII_LED_RGB_BLUE_PIN       GPIO_NUM_15

/* LED SWITCH ------------------------------------------------------------*/
#define OXII_LED_SWITCH_PIN         GPIO_NUM_33
#define OXII_LED_OUTPUT_PIN_SEL  	((1ULL << OXII_LED_RGB_RED_PIN)     \
                                     | (1ULL << OXII_LED_RGB_GREEN_PIN) \
                                     | (1ULL << OXII_LED_RGB_BLUE_PIN))

#define OXII_LED_RGB_ON(led)                do { gpio_set_level(led, 0); } while (0);
#define OXII_LED_RGB_OFF(led)               do { gpio_set_level(led, 1); } while (0);
#define OXII_LED_RGB_BLINK(led, state)      do { gpio_set_level(led, state); } while (0);

static const char *TAG = "OXII_UART_TOUCH";

#define BLINK_FAST_MS           250   // Blink nhanh
#define BLINK_NORMAL_MS         500   // Blink bình thường  
#define BLINK_SLOW_MS           1000  // Blink chậm
#define BLINK_VERY_SLOW_MS      2000  // Blink rất chậm
static uint32_t blink_interval, last_blink_time;
static uint8_t led_indicator = 0;
static bool blink_led_state;

// Touch command structure
// [UP,W_SWITCH,1:0][UP,f_pwrSwitch,0]
// [HARD_RESET,1]
typedef struct {
    char action[16];      // e.g., "UP"
    char device[16];      // e.g., "W_SWITCH"
    uint8_t value1;       // e.g., 1
    uint8_t value2;       // e.g., 1
} oxii_touch_data_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
static oxii_button_command_t touch_command = {0};
static QueueHandle_t touch_queue; /**< UART event queue handle */
static SemaphoreHandle_t touch_semaphore = NULL; 
static uint8_t number_of_switch = 1;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static bool oxii_parse_touch_command(const char* data, oxii_touch_data_t* cmd);
static void oxii_process_touch_command(const oxii_touch_data_t* cmd);
static void oxii_process_uart_data(const char* data, int length);

static void oxii_led_init(void);

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
oxii_button_command_t oxii_switch_uart_get_command(void)
{   
    oxii_button_command_t ret = {0};

    // Timeout 10ms để không block main loop
    if (xSemaphoreTake(touch_semaphore, pdMS_TO_TICKS(10)) == pdTRUE) {
        ret = touch_command;
        touch_command.action = OXII_BUTTON_ACTION_NONE;
        xSemaphoreGive(touch_semaphore);
        return ret;
    }
    
    // Nếu timeout, return empty command
    ESP_LOGD(TAG, "get_command timeout - semaphore busy");
    return ret;
}

void oxii_switch_uart_set_command(uint8_t button_id, uint8_t button_state, bool is_action_switch)
{
    if (button_id > number_of_switch) {
        ESP_LOGW(TAG, "Invalid button_id: %d (max: %d)", button_id, number_of_switch);
        return;
    }

    if (xSemaphoreTake(touch_semaphore, pdMS_TO_TICKS(5000)) == pdTRUE) {
        // Tạo button command giả từ voice
        touch_command.action = is_action_switch;
        if (button_state == 0) {
            touch_command.button_state &= ~(1 << button_id);
        } else {
            touch_command.button_state |= (1 << button_id);
        }
        xSemaphoreGive(touch_semaphore);
    } else {
        ESP_LOGW(TAG, "Failed to set button command - semaphore timeout");
    }
}

void oxii_switch_uart_set_command_combined(uint8_t button_id_mask, uint8_t button_state_mask, bool is_action_switch)
{
    if (xSemaphoreTake(touch_semaphore, pdMS_TO_TICKS(5000)) == pdTRUE) {
        // Tạo combined button command từ voice (tối ưu cho multiple buttons cùng label)
        touch_command.action = is_action_switch ? OXII_BUTTON_ACTION_SWITCH : OXII_BUTTON_ACTION_NONE;
        touch_command.button_id = button_id_mask;      // Mask các button được thay đổi
        touch_command.button_state = button_state_mask; // State mới cho các button
        
        ESP_LOGI(TAG, "🎤 Voice combined command: ButtonMask=0x%02X, StateMask=0x%02X", 
                button_id_mask, button_state_mask);
        
        xSemaphoreGive(touch_semaphore);
    } else {
        ESP_LOGW(TAG, "Failed to set combined button command - semaphore timeout");
    }
}

void oxii_switch_uart_get_switch_state(void)
{
    char command[32] = "[GET_IO,1]";
    uart_write_bytes(OXII_UART_TOUCH_PORT, command, strlen(command));
}

uint8_t oxii_switch_uart_get_max_switch(void)
{
    return number_of_switch;
}

void oxii_switch_uart_set_switch_state(uint8_t switch_id, uint8_t switch_state)
{
    char command[32];

    if (switch_id > number_of_switch) {
        ESP_LOGW(TAG, "Invalid switch_id: %d (max: %d)", switch_id, number_of_switch);
        return;
    }

    snprintf(command, sizeof(command), "[CP,%s,%d:%d:0]", OXII_TAG_SWITCH_WRITE, switch_id, switch_state);
    uart_write_bytes(OXII_UART_TOUCH_PORT, command, strlen(command));

    uint8_t bit_pos = switch_id - 1;
    touch_command.button_id |= (1 << bit_pos);
    if (switch_state == 0) {
        // Xóa bít
        touch_command.button_state &= ~(1 << bit_pos);
    } else {
        // Đặt bit
        touch_command.button_state |= (1 << bit_pos);
    }

    touch_command.btn_id = switch_id;
    touch_command.btn_state = switch_state;

    // print button_id and button_state
    ESP_LOGI(TAG, "button_id: %d, button_state: %d", touch_command.button_id, touch_command.button_state);
}

void oxii_switch_uart_blink_back_light(bool is_blink)
{
    // Format: [CP,W_SWITCH,value1:value2:0]
    char command[32];

    snprintf(command, sizeof(command), "[CP,%s,%d]", OXII_TAG_SWITCH_BLINK_BL, is_blink);
    uart_write_bytes(OXII_UART_TOUCH_PORT, command, strlen(command));
}

void oxii_switch_uart_lock(bool is_lock)
{
    // Format: [CP,W_SWITCH,value1]
    char command[32];

    snprintf(command, sizeof(command), "[CP,%s,%d]", OXII_TAG_SWITCH_LOCK_TOUCH, is_lock);
    uart_write_bytes(OXII_UART_TOUCH_PORT, command, strlen(command));
}

void oxii_switch_uart_reset_msp430(void)
{
    char command[32] = "[RQS_RESET,1]";

    uart_write_bytes(OXII_UART_TOUCH_PORT, command, strlen(command));
}

static void oxii_switch_uart_event_task(void *arg)
{
    uart_event_t event;
    uint8_t *rx_data = (uint8_t *) malloc(OXII_UART_TOUCH_BUF_SIZE);
    ESP_ERROR_CHECK(rx_data == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    vTaskDelay(1000 / portTICK_PERIOD_MS);
    oxii_switch_uart_get_switch_state();

    while (1)
    {
        // Wait for event from queue with timeout
        if (xQueueReceive(touch_queue, (void *)&event, pdMS_TO_TICKS(OXII_UART_TOUCH_TIMEOUT_MS))) {
            memset(rx_data, 0, OXII_UART_TOUCH_BUF_SIZE);

            switch (event.type) {
                case UART_DATA: {
                    // Read data from UART with timeout
                    int bytes_read = uart_read_bytes(OXII_UART_TOUCH_PORT, rx_data, event.size, 
                                                   pdMS_TO_TICKS(OXII_UART_TOUCH_TIMEOUT_MS));
                    
                    if (bytes_read > 0) {
                        // Process the received data (handles multiple commands)
                        oxii_process_uart_data((const char*)rx_data, bytes_read);
                    } else {
                        ESP_LOGE(TAG, "Failed to read UART data");
                    }
                    break;
                }
                    
                case UART_FIFO_OVF:
                    uart_flush_input(OXII_UART_TOUCH_PORT);
                    xQueueReset(touch_queue);
                    break;
                    
                default:
                    break;
            }
        }

        if (led_indicator) {
            uint32_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
            if (current_time - last_blink_time >= blink_interval) {
                if (led_indicator == OXII_LED_INDICATOR_HARD_RST_PREPARE) {
                    OXII_LED_RGB_BLINK(OXII_LED_RGB_RED_PIN, blink_led_state);
                } else if (led_indicator == OXII_LED_INDICATOR_ONBOARDING) {
                    OXII_LED_RGB_BLINK(OXII_LED_RGB_BLUE_PIN, blink_led_state);
                    OXII_LED_RGB_BLINK(OXII_LED_RGB_GREEN_PIN, blink_led_state);
                    OXII_LED_RGB_BLINK(OXII_LED_RGB_RED_PIN, blink_led_state);
                }
                blink_led_state = !blink_led_state;
                last_blink_time = current_time;
            }
        }
        
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
    
    free(rx_data);
    vTaskDelete(NULL);
}

/**
 * @brief Initialize UART communication for touch interface
 * 
 * This function initializes the UART interface for communication with the MSP430.
 * It configures the UART parameters, installs the UART driver, and creates the event handling task.
 * 
 * Configuration includes:
 * - Baud rate: 115200
 * - Data bits: 8
 * - Parity: None
 * - Stop bits: 1
 * - Flow control: None
 * 
 * @return void
 */
void oxii_switch_uart_init(void)
{
    oxii_led_init();

    const uart_config_t uart_config_touch = {
        .baud_rate = OXII_UART_TOUCH_BAUDRATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .rx_flow_ctrl_thresh = 122,
        .source_clk = UART_SCLK_APB,
    };

    // Create semaphore for protecting touch command access
    touch_semaphore = xSemaphoreCreateMutex();

    // Install UART driver
    uart_driver_install(OXII_UART_TOUCH_PORT, 
                        OXII_UART_TOUCH_BUF_SIZE * 2,
                        OXII_UART_TOUCH_BUF_SIZE * 2,
                        OXII_UART_TOUCH_QUEUE_LEN,
                        &touch_queue, 0);
    
    // Configure UART parameters
    uart_param_config(OXII_UART_TOUCH_PORT, &uart_config_touch);
    
    // Set UART pins
    uart_set_pin(OXII_UART_TOUCH_PORT, 
                 OXII_UART_TOUCH_TXD_PIN,
                 OXII_UART_TOUCH_RXD_PIN,
                 UART_PIN_NO_CHANGE,
                 UART_PIN_NO_CHANGE);

    // Create UART event handling task
    xTaskCreatePinnedToCore(
        oxii_switch_uart_event_task,    // Task function
        "oxii_switch_uart_event_task",  // Task name
        3*1024,                          // Stack size
        NULL,                          // Task parameters
        5,                             // Task priority (higher than default)
        NULL,                          // Task handle
        1                              // Run on core 1
    );
}

void oxii_led_rgb_set_color(oxii_led_rgb_color_t color)
{
    switch (color) {
		case OXII_LED_RGB_COLOR_OFF:
            OXII_LED_RGB_OFF(OXII_LED_RGB_RED_PIN);
            OXII_LED_RGB_OFF(OXII_LED_RGB_GREEN_PIN);
            OXII_LED_RGB_OFF(OXII_LED_RGB_BLUE_PIN);
			break;

		case OXII_LED_RGB_COLOR_BLUE:
			OXII_LED_RGB_ON(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_GREEN:
			OXII_LED_RGB_OFF(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_RED:
			OXII_LED_RGB_OFF(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_YELLOW:
			OXII_LED_RGB_OFF(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_PINK:
			OXII_LED_RGB_ON(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_CYAN:
			OXII_LED_RGB_ON(OXII_LED_RGB_BLUE_PIN);
			OXII_LED_RGB_ON(OXII_LED_RGB_GREEN_PIN);
			OXII_LED_RGB_OFF(OXII_LED_RGB_RED_PIN);
			break;

		case OXII_LED_RGB_COLOR_WHITE:
            OXII_LED_RGB_ON(OXII_LED_RGB_RED_PIN);
            OXII_LED_RGB_ON(OXII_LED_RGB_GREEN_PIN);
            OXII_LED_RGB_ON(OXII_LED_RGB_BLUE_PIN);
			break;

        case OXII_LED_RGB_COLOR_ON_ALL:
            OXII_LED_RGB_ON(OXII_LED_RGB_RED_PIN);
            OXII_LED_RGB_ON(OXII_LED_RGB_GREEN_PIN);
            OXII_LED_RGB_ON(OXII_LED_RGB_BLUE_PIN);
			break;

        default:
            break;
	}
}

void oxii_led_rgb_set_color_by_indicator(oxii_led_indicator_t indicator)
{
    led_indicator = indicator;

    switch (indicator) {
        case OXII_LED_INDICATOR_OFF:
            led_indicator = 0;
            oxii_led_rgb_set_color(OXII_LED_RGB_COLOR_OFF);
            break;
        case OXII_LED_INDICATOR_ONBOARD_NONE:
            led_indicator = 0;
            oxii_led_rgb_set_color(OXII_LED_RGB_COLOR_ON_ALL);
            break;
        case OXII_LED_INDICATOR_HARD_RST_PREPARE:
            blink_interval = BLINK_NORMAL_MS;
            break;
        case OXII_LED_INDICATOR_ONBOARDING:
            blink_interval = BLINK_FAST_MS;
            break;
        case OXII_LED_INDICATOR_MESH_GATEWAY:
            led_indicator = 0;
            oxii_led_rgb_set_color(OXII_LED_RGB_COLOR_GREEN);
            break;
        case OXII_LED_INDICATOR_MESH_NODE:
            led_indicator = 0;
            oxii_led_rgb_set_color(OXII_LED_RGB_COLOR_BLUE);
            break;
        default:
            break;
    }
}

static void oxii_led_init(void)
{
    gpio_config_t io_conf;

	io_conf.intr_type = GPIO_INTR_DISABLE;
	io_conf.mode = GPIO_MODE_OUTPUT;
	io_conf.pin_bit_mask = (1ULL << OXII_LED_SWITCH_PIN);
	io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
	io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&io_conf);
    gpio_set_level(OXII_LED_SWITCH_PIN, 0);

	io_conf.pin_bit_mask = OXII_LED_OUTPUT_PIN_SEL;
	gpio_config(&io_conf);

    oxii_led_rgb_set_color(OXII_LED_RGB_COLOR_RED);
}

static bool oxii_parse_touch_command(const char* data, oxii_touch_data_t* cmd)
{
    // Check if data starts with '[' and ends with ']'
    if (data[0] != '[' || data[strlen(data)-1] != ']') {
        return false;
    }

    // Remove brackets and parse
    char buffer[OXII_UART_TOUCH_BUF_SIZE];
    strncpy(buffer, data + 1, strlen(data) - 2);
    buffer[strlen(data) - 2] = '\0';

    // Split by commas
    char* token = strtok(buffer, ",");
    if (token == NULL) {
        return false;
    }
    strncpy(cmd->action, token, sizeof(cmd->action) - 1);

    token = strtok(NULL, ",");
    if (token == NULL) {
        return false;
    }
    strncpy(cmd->device, token, sizeof(cmd->device) - 1);

    // Get the next token (if any)
    token = strtok(NULL, "");
    if (token == NULL) {
        // Only action and device are present
        cmd->value1 = 0;
        cmd->value2 = 0;
        return true;
    }

    // Check if there's a colon in the value part
    char* colon = strchr(token, ':');
    if (colon != NULL) {
        // Split into value1 and value2
        *colon = '\0';
        cmd->value1 = atoi(token);
        cmd->value2 = atoi(colon + 1);
    } else {
        // Only value1 is present
        cmd->value1 = atoi(token);
        cmd->value2 = 0;
    }

    return true;
}

static void oxii_process_touch_command(const oxii_touch_data_t* cmd)
{
    if (xSemaphoreTake(touch_semaphore, portMAX_DELAY) == pdTRUE) {
        if (strcmp(cmd->action, "UP") == 0) {
            if (strcmp(cmd->device, OXII_TAG_SWITCH_WRITE) == 0 ||
                strcmp(cmd->device, OXII_TAG_SWITCH_READ) == 0) {
                // Handle W_SWITCH UP command
                touch_command.action = OXII_BUTTON_ACTION_SWITCH;
                uint8_t bit_pos = cmd->value1 - 1;
                if (cmd->value1 > number_of_switch) {
                    number_of_switch = cmd->value1;
                }
                touch_command.button_id |= (1 << bit_pos);
                if (cmd->value2 == 0) {
                    // Xóa bít
                    touch_command.button_state &= ~(1 << bit_pos);
                } else {
                    // Đặt bit
                    touch_command.button_state |= (1 << bit_pos);
                }
                ESP_LOGI(TAG, "👆 Nút nhấn %d trạng thái %d", cmd->value1, cmd->value2);
                touch_command.btn_id = cmd->value1;
                touch_command.btn_state = cmd->value2;
            } else if (strcmp(cmd->device, OXII_TAG_SWITCH_LOCK_TOUCH) == 0) {
                touch_command.is_lock = cmd->value1;
            } else if (strcmp(cmd->device, OXII_TAG_SWITCH_RESTORE_MODE) == 0) {
                touch_command.wakeup_mode = cmd->value1;
            }
        } else if (strcmp(cmd->action, "HARD_RESET") == 0) {
            touch_command.action = OXII_BUTTON_ACTION_HARD_RESET;
        }
        xSemaphoreGive(touch_semaphore);
    }
}

static void oxii_process_uart_data(const char* data, int length)
{
    // Process each command in the data
    const char* current = data;
    while (*current != '\0') {
        // Find the start of a command
        if (*current == '[') {
            // Find the end of this command
            const char* end = strchr(current, ']');
            if (end != NULL) {
                // Calculate the length of this command
                int cmd_length = end - current + 1;
                
                // Create a buffer for this single command
                char cmd_buffer[OXII_UART_TOUCH_BUF_SIZE];
                
                strncpy(cmd_buffer, current, cmd_length);
                cmd_buffer[cmd_length] = '\0';
                
                // Parse and process this command
                oxii_touch_data_t cmd;
                if (oxii_parse_touch_command(cmd_buffer, &cmd)) {
                    oxii_process_touch_command(&cmd);
                } else {
                    ESP_LOGE(TAG, "Failed to parse command: %s", cmd_buffer);
                }
                
                // Move to the next command
                current = end + 1;
            } else {
                // No closing bracket found, skip to next character
                current++;
            }
        } else {
            // Skip any characters that aren't the start of a command
            current++;
        }
    }
}