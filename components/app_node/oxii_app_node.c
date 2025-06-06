#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "oxii_app_node.h"
#include "oxii_common.h"
#include "oxii_database.h"
#include "oxii_rtc_time.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_rtc_time.h"
#include "oxii_version.h"
#include "oxii_button_led.h"

#include "oxii_app_mpack_data.h"

static const char *TAG = "APP_NODE";

#define TIME_TO_SEND_ALIVE          30000
#define JITTER_PERCENT              10       // ±10%

static void operation_timer_callback(TimerHandle_t x_timer);
static void operation_interval_timer_process(void);
static TimerHandle_t operation_timer = NULL;
static bool is_sync_timestamp, is_timer_done, is_sync_device_info, is_sync_btn;
static oxii_device_info_t *device_info = NULL;
static oxii_mesh_node_prov_t node_prov;
static QueueHandle_t mesh_msg_queue;
static time_t time_now;
static oxii_button_command_t button_cmd;

// Danh sách CronJob - Hiện tại tối đa 10 Job
static oxii_cron_job_t cronjob_list[OXII_CRONJOB_MAX_LENGTH];
static SemaphoreHandle_t cronjob_semaphore = NULL;
static void app_cronjob_task(void *args);
static uint32_t last_rx_tick;

// Ánh xạ nút, điều khiển đa thiết bị và theo nhãn
static oxii_button_label_group_t btn_label_group;

// Xử lý ở Core 1, phụ trách:
//  - Truyền nhận UART
//  - Điều khiển LED
//  - Xử lý BLE mesh
void oxii_app_node_task(void *args)
{
    device_info = (oxii_device_info_t*)args;

    // Tạo Queue để nhận dữ liệu từ BLE mesh
    mesh_msg_queue = xQueueCreate(15, sizeof(ble_mesh_tx_rx_msg_t));
    oxii_ble_mesh_queue_init(mesh_msg_queue);

    oxii_rtc_time_init(false);
    oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_MESH_NODE);

    cronjob_semaphore = xSemaphoreCreateMutex();
    xSemaphoreGive(cronjob_semaphore);

    // Read data from database
    oxii_cronjob_get_list_from_database(cronjob_list);
    node_prov = oxii_database_read_mesh_node_prov();

    vTaskDelay(pdMS_TO_TICKS(1500));
    btn_label_group = oxii_database_read_btn_label_group();
    oxii_ble_mesh_sync_model_group_subscriptions(btn_label_group.btn_label, oxii_button_led_get_max_button());

    // Tạo 1 timer để gửi alive (đối với Node - TIME_TO_SEND_ALIVE +- 10%)
    // Hoặc kiểm tra alive (đối với gateway - 40s +- 10%)
    float jitter_factor = oxii_common_get_precise_jitter(JITTER_PERCENT);
    operation_timer = xTimerCreate(
        "Time operation timer",                 
        pdMS_TO_TICKS(TIME_TO_SEND_ALIVE * jitter_factor),        
        pdTRUE,                 
        (void *)2,               
        operation_timer_callback
    );
    xTimerStart(operation_timer, 0);
    ble_mesh_tx_rx_msg_t node_rx_msg;

    printf("Địa chỉ trong mạng mesh: %d ==============\r\n", node_prov.addr);

    while (1)
    {
        oxii_button_command_t btn_tmp = oxii_button_led_get_command();
        if (btn_tmp.action == OXII_BUTTON_ACTION_SWITCH) {
            button_cmd.button_id = btn_tmp.button_id;
            button_cmd.button_state = btn_tmp.button_state;
            // Phát tới Gateway
            oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, button_cmd.button_id, button_cmd.button_state);

        } else if (btn_tmp.action == OXII_BUTTON_ACTION_HARD_RESET) {
            ESP_LOGW(TAG, "Yêu cầu hard reset -> khôi phục cài đặt mặc định");
            oxii_database_reset_default();
            oxii_database_write_is_hard_rst(OXII_HARD_RST_ACTIVE);
            oxii_database_erase_mesh_core();
            vTaskDelay(200 / portTICK_PERIOD_MS);
            esp_restart();
        }

        if (!is_sync_btn) {
            if ((xTaskGetTickCount() - last_rx_tick) > pdMS_TO_TICKS(oxii_common_random_int_range(150,180))) {
                oxii_mesh_tid_control_onoff_sync(OXII_MESH_GATEWAY_G_ADDR, button_cmd.button_id, button_cmd.button_state);
                is_sync_btn = true;
            }
        }

        if (is_timer_done) {
            operation_interval_timer_process();
            is_timer_done = false;
        }
        

        if (xQueueReceive(mesh_msg_queue, &node_rx_msg, pdMS_TO_TICKS(10))) {
            uint8_t tid = node_rx_msg.data[0];
            uint8_t is_ack = node_rx_msg.data[1];
            switch (tid) {
                case TID_CTRL_ONOFF_SET: {
                    uint8_t button_id = (node_rx_msg.data[2] >> 4) & 0x0f;
                    uint8_t button_state = node_rx_msg.data[2] & 0x0f;
                    for (size_t j = 0; j < oxii_button_led_get_max_button(); j++) {
                        if ((button_id >> j) & 0x01) {
                            uint8_t btn_s = (button_state >> j) & 0x01;
                            oxii_button_led_set_switch_state(j+1, btn_s);
                            ESP_LOGW(TAG, "Nhấn nút %d: %d", j+1, btn_s);
                            if (btn_s == 0) {
                                // Xóa bít
                                button_cmd.button_state &= ~(1 << j);
                            } else {
                                // Đặt bit
                                button_cmd.button_state |= (1 << j);
                            }
                            vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(30,40)));
                        }
                    }
                    is_sync_btn = false;
                    break;
                }
                case TID_SYSTEM_TIMESTAMP_SET: {
                    time_now = (node_rx_msg.data[2] << 24) + (node_rx_msg.data[3] << 16) +
                                (node_rx_msg.data[4] << 8) + node_rx_msg.data[4];
                    oxii_rtc_time_set_timestamp(time_now);
                    oxii_rtc_time_get_current();
                    is_sync_timestamp = true;
                    // Chỉ bật Cronjob khi đã lấy đc time stamp
                    xTaskCreatePinnedToCore(app_cronjob_task, 
                                    "app_cronjob_task", 
                                    1024*3, NULL, 5, NULL, 1);
                    break;
                }

                case TID_SYSTEM_DEVICE_INFO: {
                    if (is_ack == OXII_MESH_FLAG_CONFRM_ACK) {
                        is_sync_device_info = true;
                    }
                    break;
                }

                case TID_SYSTEM_CRONJOB_SET:    // TID này được nén, kiểm tra Opcode
                    // if (node_msg.opcode == OXII_MESH_MODEL_OP_DATA_MPACK) {
                    //     oxii_cron_job_t new_cronjob = {0};
                    //     if (oxii_app_mpack_data_decode_cronjob(&new_cronjob, node_msg.data, node_msg.length, 2)) {
                    //         oxii_print_cronjob_data(&new_cronjob);
                    //     }
                    //     if (is_ack == OXII_MESH_FLAG_ACK) { // Có yêu cầu gửi lại ACK
                    //         oxii_mesh_tid_system_confirm_ack(node_msg.addr, TID_SYSTEM_CRONJOB_SET);
                    //     }
                    // }
                    break;

                case TID_CTRL_ONOFF_LABEL_SYNC: {
                    uint8_t label = node_rx_msg.data[2];
                    uint8_t state = node_rx_msg.data[3];
                    for (size_t i = 0; i < oxii_button_led_get_max_button(); ++i) {
                        if (btn_label_group.btn_label[i] == label) {
                            // Cập nhật trạng thái của nút nhấn theo nhãn
                            oxii_button_led_set_switch_state(i + 1, state);
                            button_cmd.button_state &= ~(0x01 << i); // Xóa bit cũ
                            button_cmd.button_state |= (state << i); // Đặt bit mới
                            vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(30,40)));
                        }
                    }
                    ESP_LOGI(TAG, "Nhận lệnh đồng bộ nhãn %d với trạng thái %d", label, state);
                    is_sync_btn = false;
                    last_rx_tick = xTaskGetTickCount();
                    break;
                }

                case TID_CTRL_ONOFF_LABEL_SET: {
                    oxii_tid_ctrl_label_t label = (oxii_tid_ctrl_label_t)node_rx_msg.data[2];
                    uint8_t btn_id = node_rx_msg.data[3];
                    if (btn_id <= oxii_button_led_get_max_button()) {
                        btn_label_group.btn_label[btn_id - 1] = label; // Cập nhật nhãn cho nút
                        oxii_database_write_btn_label_group(btn_label_group);
                        oxii_ble_mesh_sync_model_group_subscriptions(btn_label_group.btn_label, ARRAY_SIZE(btn_label_group.btn_label));
                        ESP_LOGW(TAG, "Cập nhật nhãn %d cho nút %d", label, btn_id);
                    } else {
                        ESP_LOGW(TAG, "Nút %d không hợp lệ", btn_id);
                    }

                    if (is_ack == OXII_MESH_FLAG_ACK) { // Có yêu cầu gửi lại ACK
                        oxii_mesh_tid_system_confirm_ack(OXII_MESH_GATEWAY_G_ADDR, tid);
                    }
                    break;
                }
                    
                case TID_CTRL_ONOFF_ON_ALL:
                    for (size_t i = 1; i <= oxii_button_led_get_max_button(); i++) {
                        oxii_button_led_set_switch_state(i, 1);
                        vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(30,40)));
                    }
                    button_cmd.button_state = 0x0f;
                    ESP_LOGI(TAG, "Bật tất cả");
                    is_sync_btn = false;
                    last_rx_tick = xTaskGetTickCount();
                    break;

                case TID_CTRL_ONOFF_OFF_ALL: 
                    for (size_t i = 1; i <= oxii_button_led_get_max_button(); i++) {
                        oxii_button_led_set_switch_state(i, 0);
                        vTaskDelay(pdMS_TO_TICKS(oxii_common_random_int_range(30,40)));
                    }
                    button_cmd.button_state = 0x00;
                    ESP_LOGI(TAG, "Tắt tất cả");
                    is_sync_btn = false;
                    last_rx_tick = xTaskGetTickCount();
                    break;

                default:
                    break;
            }
            
        }
    }
}


static void operation_interval_timer_process(void)
{
    // Đồng bộ thời gian
    if (!is_sync_timestamp) {
        ESP_LOGW(TAG, "Chưa lấy được timestamp; Yêu cầu lại!");
        oxii_mesh_tid_system_get_timestamp(OXII_MESH_GATEWAY_G_ADDR);
        return;
    }

    // Gửi alive tới Gateway
    uint8_t data = (button_cmd.button_id << 4) | (button_cmd.button_state & 0x0f);
    oxii_mesh_tid_system_report_alive(OXII_MESH_GATEWAY_G_ADDR, node_prov.role, data);
}

static void app_cronjob_task(void *args)
{
    while (1)
    {
        vTaskDelay(31000 / portTICK_PERIOD_MS);  

        if (xSemaphoreTake(cronjob_semaphore, portMAX_DELAY) == pdTRUE) {
            struct tm time_info = oxii_rtc_time_get_current();
            for (size_t i = 0; i < OXII_CRONJOB_MAX_LENGTH; i++) {
                if (oxii_cronjob_check_time(&cronjob_list[i], time_info)) {
                    for (size_t j = 0; j < 4; j++) {
                        if (cronjob_list[i].buttons[j].enable) {
                            if (cronjob_list[i].buttons[j].state) {
                                button_cmd.button_state |= (1 << j);
                            } else {
                                button_cmd.button_state &= ~(1 << j);
                            }
                            oxii_button_led_set_switch_state(j+1, cronjob_list[i].buttons[j].state);
                            is_sync_btn = false;
                        }
                    }
                }
            }
            xSemaphoreGive(cronjob_semaphore);
        }

        vTaskDelay(31000 / portTICK_PERIOD_MS);       
    }
}

// Callback function cho auto-reload timer
static void operation_timer_callback(TimerHandle_t x_timer)
{
    is_timer_done = true;
}


