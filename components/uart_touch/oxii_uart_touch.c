#include <string.h>

#include "esp_log.h"
#include "driver/uart.h"
#include "oxii_uart_touch.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define OXII_UART_TOUCH_BUF_SIZE    128    /**< Size of UART buffer in bytes */
#define OXII_UART_TOUCH_QUEUE_LEN   10     /**< Length of UART event queue */
#define OXII_UART_TOUCH_TIMEOUT_MS  100    /**< Timeout for UART operations in milliseconds */

#define OXII_TOUCH_EVENT_BIT        0x01   /**< Event bit for new touch command */

static const char *TAG = "OXII_UART_TOUCH";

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
static oxii_touch_command_t touch_command = {
    .action = OXII_TOUCH_ACTION_NONE,
    .switch_id = 0,
    .switch_state = 0,
};

static QueueHandle_t touch_queue; /**< UART event queue handle */
static SemaphoreHandle_t touch_semaphore = NULL; 
static EventGroupHandle_t touch_event_group = NULL; /**< Event group for touch notifications */


/*******************************************************************************
 * Prototypes
 ******************************************************************************/
bool oxii_parse_touch_command(const char* data, oxii_touch_data_t* cmd);
void oxii_process_touch_command(const oxii_touch_data_t* cmd);
void oxii_process_uart_data(const char* data, int length);


/*******************************************************************************
 * Application Functions
 ******************************************************************************/
oxii_touch_command_t oxii_uart_touch_get_command(void)
{    
    if (xSemaphoreTake(touch_semaphore, portMAX_DELAY) == pdTRUE) {
        xEventGroupClearBits(touch_event_group, OXII_TOUCH_EVENT_BIT);
        xSemaphoreGive(touch_semaphore);
    }
    return touch_command;
}

bool oxii_uart_touch_is_new_command(void)
{
    EventBits_t bits = 0;
    if (xSemaphoreTake(touch_semaphore, portMAX_DELAY) == pdTRUE) {
        bits = xEventGroupGetBits(touch_event_group) & OXII_TOUCH_EVENT_BIT;
        xSemaphoreGive(touch_semaphore);
    }
    if (bits == OXII_TOUCH_EVENT_BIT) {
        return true;
    }
    return false;
}

void oxii_uart_touch_set_switch_state(uint8_t switch_id, uint8_t switch_state)
{
    // Format: [CP,W_SWITCH,value1:value2:0]
    char command[32];

    snprintf(command, sizeof(command), "[CP,%s,%d:%d:0]", OXII_TAG_SWITCH_WRITE, switch_id, switch_state);
    
    // Send the command over UART
    uart_write_bytes(OXII_UART_TOUCH_PORT, command, strlen(command));
}

void oxii_uart_touch_blink_back_light(bool is_blink)
{
    // Format: [CP,W_SWITCH,value1:value2:0]
    char command[32];

    snprintf(command, sizeof(command), "[CP,%s,%d]", OXII_TAG_SWITCH_BLINK_BL, is_blink);

    // Send the command over UART
    uart_write_bytes(OXII_UART_TOUCH_PORT, command, strlen(command));
}

void oxii_uart_touch_lock(bool is_lock)
{
    // Format: [CP,W_SWITCH,value1:value2:0]
    char command[32];

    snprintf(command, sizeof(command), "[CP,%s,%d]", OXII_TAG_SWITCH_LOCK_TOUCH, is_lock);
    
    // Send the command over UART
    uart_write_bytes(OXII_UART_TOUCH_PORT, command, strlen(command));
}

void oxii_uart_reset_msp430(void)
{
    char command[32] = "[RQS_RESET,1]";

    // Send the command over UART
    uart_write_bytes(OXII_UART_TOUCH_PORT, command, strlen(command));
}

static void oxii_uart_touch_event_task(void *arg)
{
    uart_event_t event;
    uint8_t *rx_data = (uint8_t *) malloc(OXII_UART_TOUCH_BUF_SIZE);
    ESP_ERROR_CHECK(rx_data == NULL ? ESP_ERR_NO_MEM : ESP_OK);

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
void oxii_uart_touch_init(void)
{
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
    ESP_ERROR_CHECK(touch_semaphore == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    // Create event group for touch notifications
    touch_event_group = xEventGroupCreate();
    ESP_ERROR_CHECK(touch_event_group == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    // Install UART driver
    ESP_ERROR_CHECK(uart_driver_install(OXII_UART_TOUCH_PORT, 
                                      OXII_UART_TOUCH_BUF_SIZE * 2,
                                      OXII_UART_TOUCH_BUF_SIZE * 2,
                                      OXII_UART_TOUCH_QUEUE_LEN,
                                      &touch_queue, 0));
    
    // Configure UART parameters
    ESP_ERROR_CHECK(uart_param_config(OXII_UART_TOUCH_PORT, &uart_config_touch));
    
    // Set UART pins
    ESP_ERROR_CHECK(uart_set_pin(OXII_UART_TOUCH_PORT, 
                               OXII_UART_TOUCH_TXD_PIN,
                               OXII_UART_TOUCH_RXD_PIN,
                               UART_PIN_NO_CHANGE,
                               UART_PIN_NO_CHANGE));

    // Create UART event handling task
    BaseType_t task_created = xTaskCreatePinnedToCore(
        oxii_uart_touch_event_task,    // Task function
        "oxii_uart_touch_event_task",  // Task name
        4096,                          // Stack size
        NULL,                          // Task parameters
        5,                             // Task priority (higher than default)
        NULL,                          // Task handle
        1                              // Run on core 1
    );

    ESP_ERROR_CHECK(task_created != pdPASS ? ESP_ERR_NO_MEM : ESP_OK);
}


bool oxii_parse_touch_command(const char* data, oxii_touch_data_t* cmd)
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

void oxii_process_touch_command(const oxii_touch_data_t* cmd)
{
    if (xSemaphoreTake(touch_semaphore, portMAX_DELAY) == pdTRUE) {
        if (strcmp(cmd->action, "UP") == 0) {
            if (strcmp(cmd->device, "W_SWITCH") == 0) {
                // Handle W_SWITCH UP command
                touch_command.action = OXII_TOUCH_ACTION_SWITCH;
                touch_command.switch_id = cmd->value1;
                touch_command.switch_state = cmd->value2;
                xEventGroupSetBits(touch_event_group, OXII_TOUCH_EVENT_BIT);
            }
        } else if (strcmp(cmd->action, "HARD_RESET") == 0) {
            touch_command.action = OXII_TOUCH_ACTION_HARD_RESET;
            xEventGroupSetBits(touch_event_group, OXII_TOUCH_EVENT_BIT);
        }
        xSemaphoreGive(touch_semaphore);
    }
}

void oxii_process_uart_data(const char* data, int length)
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