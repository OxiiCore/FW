/**
 ******************************************************************************
 * @file    app_main.c
 * @author  OXII TEK Co.,LTD.
 *          diep.hd@oxiitek.com
 * @date    April 30, 2025
 ******************************************************************************/
/* Include -------------------------------------------------------------------*/
#include <string.h>
#include "esp_log.h"
#include "esp_system.h"
#include "esp_coexist.h"

#include "oxii_database.h"
#include "oxii_radio_event.h"
#include "oxii_wifi_manager.h"
#include "oxii_ble_manager.h"
#include "oxii_ble_mesh_manager.h"
#include "oxii_app_node.h"
#include "oxii_app_gateway.h"
#include "oxii_version.h"
#include "oxii_button_led.h"
#include "oxii_ir_remote.h"

#if defined(OXII_SUPPORT_VOICE)
#include "oxii_voice.h"
#endif

/* Private variables ---------------------------------------------------------*/
static const char *TAG = "APP_MAIN";
static oxii_device_info_t d_info;

/* Private functions ---------------------------------------------------------*/
static void oxii_onboard_process(void);
static void update_device_info(void);
static void oxii_app_hard_rst_task(void *args);
static void oxii_coexistence_init(void);

#if defined(OXII_SUPPORT_VOICE)
// Label definitions theo comment trong database.h
#define CTRL_LIGHT_LABEL        1     // Đèn
#define CTRL_TELEVISION_LABEL   2     // Tivi
#define CTRL_CONDITIONER_LABEL  3     // Điều hòa
#define CTRL_FAN_LABEL          4     // Quạt
#define HOT_COLD_SHOWER_LABEL   5     // Nước nóng lạnh

// Hàm xử lý voice command theo label
static void process_voice_by_label(uint8_t label, bool turn_on, int16_t score);
static void voice_send_ac(bool turn_on);
static void oxii_voice_handler_task(void *args);

#endif

#define RESTART_ONBOARD     0
#define INFO_RAM_INTERNAL (MALLOC_CAP_8BIT | MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)
#define INFO_RAM_EXTERNAL (MALLOC_CAP_SPIRAM) 

void app_main(void)
{
    oxii_database_init();

    d_info = oxii_database_read_device_info();
    if (strlen(d_info.serial_number) < 3) {
        update_device_info();
    }
    ESP_LOGW(TAG, "Thiết bị: %s", d_info.serial_number);

#if (RESTART_ONBOARD)
    oxii_database_reset_default();
    oxii_database_write_is_hard_rst(OXII_HARD_RST_NONE);
    oxii_database_erase_mesh_core();
#endif

    esp_log_level_set("wifi", ESP_LOG_WARN);

    // Đọc các trạng thái đã lưu trong database
    oxii_onboard_process_t onboard_process = oxii_database_read_onboard_process();

    // Khởi tạo các peripheral ngoại vi
    oxii_button_led_init();
    // Khởi tạo IR module sớm để voice có thể gửi IR ngay
    oxii_ir_remote_init();
    oxii_radio_event_init();
    esp_event_loop_create_default();    // Tạo event_loop mặc định, chỉ được gọi 1 lần

#if defined(OXII_SUPPORT_VOICE)
    oxii_voice_init();
    // Khởi tạo voice command handler task
    xTaskCreatePinnedToCore(oxii_voice_handler_task, 
                            "oxii_voice_handler_task", 
                            1024*4, NULL, 5, NULL, 0);
#endif

    if (onboard_process == OXII_ONBOARD_PROCESS_NONE) {
        ESP_LOGW(TAG, "Bắt đầu onboarding...");
        xTaskCreatePinnedToCore(oxii_app_hard_rst_task, 
                                "oxii_app_hard_rst_task", 
                                1024*3, &onboard_process, 5, NULL, 1);
        oxii_onboard_process();                       
    } else {
        oxii_coexistence_init();
        oxii_ble_mesh_init(d_info.serial_number, onboard_process);
        if (onboard_process == OXII_ONBOARD_PROCESS_CFG_MESH_DONE) {
            oxii_mesh_node_prov_t node_prov = oxii_database_read_mesh_node_prov();
            if (node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY) {
                ESP_LOGW(TAG, "Khởi tạo app gateway");
                xTaskCreatePinnedToCore(oxii_app_gateway_task, 
                                        "oxii_app_gateway_task", 
                                        1024*6, &d_info, 5, NULL, 1);
            } else {
                ESP_LOGW(TAG, "Khởi tạo app node role: %d", node_prov.role);
                xTaskCreatePinnedToCore(oxii_app_node_task, 
                                        "oxii_app_node_task", 
                                        1024*6, &d_info, 5, NULL, 1);
            }
        } else {
            xTaskCreatePinnedToCore(oxii_app_hard_rst_task, 
                                    "oxii_app_hard_rst_task", 
                                    1024*3, &onboard_process, 5, NULL, 1);
        }
    }
}

static void oxii_onboard_process(void)
{
    oxii_wifi_manager_init();
    oxii_ble_manager_init(d_info.serial_number);
    oxii_wifi_manager_scan();
    EventBits_t scan_bit = oxii_radio_event_wait_bits(OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT, 
                                                        pdTRUE,
                                                        pdTRUE,
                                                        pdMS_TO_TICKS(8000));
    if (scan_bit & OXII_RADIO_EVT_WIFI_SCAN_DONE_BIT) {
        char *ssid_list = (char *) malloc(OXII_RADIO_BUFFER_MAX_SIZE);
        uint16_t ssid_list_len;
        
        oxii_wifi_manager_get_ssid_list(ssid_list, &ssid_list_len);
        oxii_ble_manager_update_wifi_list(ssid_list, ssid_list_len);
        free(ssid_list);
    }
}

static void oxii_app_hard_rst_task(void *args)
{
    uint8_t process = *((uint8_t *)args);
    oxii_button_command_t button_cmd;

    oxii_hard_rst_t hard_rst = oxii_database_read_is_hard_rst();
    uint32_t start_time = pdTICKS_TO_MS(xTaskGetTickCount());

    if (process == OXII_ONBOARD_PROCESS_NONE) {
        if (hard_rst == OXII_HARD_RST_PREPARE) {
            oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_HARD_RST_PREPARE);
        } else {
            oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_ONBOARD_NONE);
        }
    } else {
        oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_ONBOARDING);
    }


    while (1) 
    {
        button_cmd = oxii_button_led_get_command();
        if (button_cmd.action == OXII_BUTTON_ACTION_HARD_RESET) {
            ESP_LOGW(TAG, "Yêu cầu hard reset");
            oxii_database_reset_default();
            oxii_database_write_is_hard_rst(OXII_HARD_RST_ACTIVE);
            oxii_database_erase_mesh_core();
            oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_OFF);
            vTaskDelay(200 / portTICK_PERIOD_MS);
            esp_restart();
        }
        
        if (process == OXII_ONBOARD_PROCESS_NONE) {
            if (hard_rst == OXII_HARD_RST_PREPARE) {
                oxii_button_led_set_led_indicator(OXII_LED_INDICATOR_HARD_RST_PREPARE);
                // Trong vòng 20s, không onboard thì trở về trạng thái cũ
                if (pdTICKS_TO_MS(xTaskGetTickCount()) - start_time > 2*60*1000) {
                    ESP_LOGW(TAG, "Không onboard trong 2 phút, trở về trạng thái cũ");
                    oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_CFG_MESH_DONE);
                    oxii_database_write_is_hard_rst(OXII_HARD_RST_NONE);
                    vTaskDelay(1000 / portTICK_PERIOD_MS);
                    esp_restart();
                }
            }
        }
        vTaskDelay(200 / portTICK_PERIOD_MS);
    }
}

static void update_device_info(void)
{
    oxii_device_info_old old = oxii_database_read_device_info_old();
    // oxii_device_info_old old = {"MOCHTC106", "OXII"};  

    ESP_LOGW(TAG, "Cập nhập thông tin từ phiên bản cũ sang phiên bản mới");
    ESP_LOGW(TAG, "Serial number: %s - %s", old.serial_number, old.password);

    memset(&d_info, 0, sizeof(oxii_device_info_t));
    memcpy(d_info.serial_number, old.serial_number, ARRAY_SIZE(d_info.serial_number));
    memcpy(d_info.password, old.password, ARRAY_SIZE(d_info.password));

    d_info.hw_version = HW_VERSION;
    d_info.common_version = COMMON_VERSION;

    oxii_database_write_device_info(d_info);
}

#if defined(OXII_SUPPORT_VOICE)
// Xử lý voice command theo label
static void process_voice_by_label(uint8_t label, bool turn_on, int16_t score)
{
    // Tối đa 4 nút nhấn nên có mảng button_id
    uint8_t button_array[4] = {0};
    uint8_t button_state_combined = 0;
    uint8_t button_id_combined = 0;
    bool has_any_button = false;

    oxii_voice_find_button_by_label(label, button_array);
    for (uint8_t i = 0; i < 4; i++) {
        if (button_array[i] == 1 && i < oxii_button_led_get_max_button()) {
            oxii_button_led_set_switch_state(i+1, turn_on ? 1 : 0);
            
            // Tổng hợp button state thay vì gửi từng cái riêng lẻ
            button_id_combined |= (1 << i);           // Set bit cho button ID
            if (turn_on) {
                button_state_combined |= (1 << i);    // Set bit cho button state
            }
            has_any_button = true;
            
            vTaskDelay(50 / portTICK_PERIOD_MS);
            ESP_LOGI(TAG, "Voice: %s %d - Button %d (Score: %d)", 
                     turn_on ? "Bật" : "Tắt", label, i+1, score);
        }
    }
    
    // Chỉ gửi 1 lần MQTT message duy nhất cho tất cả buttons cùng label
    if (has_any_button) {
        oxii_button_led_set_command_combined(button_id_combined, button_state_combined, true);
        ESP_LOGI(TAG, "🎤 Voice combined: Label %d, ButtonID=0x%02X, State=0x%02X", 
                label, button_id_combined, button_state_combined);
    }
}

// Task xử lý voice command trong app_main
static void oxii_voice_handler_task(void *args)
{
    oxii_voice_command_t voice_cmd;

    // Đồng bộ button labels lúc khởi tạo
    oxii_button_label_group_t btn_label_g = oxii_database_read_btn_label_group();
    oxii_voice_sync_button_labels(btn_label_g.btn_label);
    vTaskDelay(2000 / portTICK_PERIOD_MS);

    while (1) {
        // Lấy voice command từ queue (chờ vô thời hạn)
        if (oxii_voice_get_command(&voice_cmd, portMAX_DELAY)) {
            
            // Xử lý theo MapID
            switch (voice_cmd.map_id) {
                case VOICE_MAP_ID_TRIGGER:
                    ESP_LOGI(TAG, "🎤 Trigger word detected: %s", voice_cmd.command_text);
                    break;
                    
                case VOICE_MAP_ID_BAT_DEN:
                    ESP_LOGI(TAG, "💡 Voice: Bật đèn (Score: %d)", voice_cmd.score);
                    process_voice_by_label(CTRL_LIGHT_LABEL, true, voice_cmd.score);
                    break;
                    
                case VOICE_MAP_ID_TAT_DEN:
                    ESP_LOGI(TAG, "💡 Voice: Tắt đèn (Score: %d)", voice_cmd.score);
                    process_voice_by_label(CTRL_LIGHT_LABEL, false, voice_cmd.score);
                    break;
                    
                case VOICE_MAP_ID_BAT_TIVI:
                    ESP_LOGI(TAG, "📺 Voice: Bật TV (Score: %d)", voice_cmd.score);
                    process_voice_by_label(CTRL_TELEVISION_LABEL, true, voice_cmd.score);
                    break;
                    
                case VOICE_MAP_ID_TAT_TIVI:
                    ESP_LOGI(TAG, "📺 Voice: Tắt TV (Score: %d)", voice_cmd.score);
                    process_voice_by_label(CTRL_TELEVISION_LABEL, false, voice_cmd.score);
                    break;
                    
                case VOICE_MAP_ID_BAT_DIEU_HOA:
                    ESP_LOGI(TAG, "🌡️ Voice: Bật điều hòa (Score: %d)", voice_cmd.score);
                    voice_send_ac(true);
                    break;
                    
                case VOICE_MAP_ID_TAT_DIEU_HOA:
                    ESP_LOGI(TAG, "🌡️ Voice: Tắt điều hòa (Score: %d)", voice_cmd.score);
                    voice_send_ac(false);
                    break;

                case VOICE_MAP_ID_BAT_QUAT:
                    ESP_LOGI(TAG, "🌪️ Voice: Bật quạt (Score: %d)", voice_cmd.score);
                    process_voice_by_label(CTRL_FAN_LABEL, true, voice_cmd.score);
                    break;

                case VOICE_MAP_ID_TAT_QUAT:
                    ESP_LOGI(TAG, "🌪️ Voice: Tắt quạt (Score: %d)", voice_cmd.score);   
                    process_voice_by_label(CTRL_FAN_LABEL, false, voice_cmd.score);
                    break;

                case VOICE_MAP_ID_BAT_NONG_LANH:
                    ESP_LOGI(TAG, "🔥 Voice: Bật nóng lạnh (Score: %d)", voice_cmd.score);
                    process_voice_by_label(HOT_COLD_SHOWER_LABEL, true, voice_cmd.score);
                    break;  

                case VOICE_MAP_ID_TAT_NONG_LANH:
                    ESP_LOGI(TAG, "🔥 Voice: Tắt nóng lạnh (Score: %d)", voice_cmd.score);
                    process_voice_by_label(HOT_COLD_SHOWER_LABEL, false, voice_cmd.score);
                    break;

                default:
                    ESP_LOGI(TAG, "❓ Voice: Unknown command MapID=%d [%s]", 
                            voice_cmd.map_id, voice_cmd.command_text);
                                         break;
             }
         }
     }
}
#endif

#if defined(OXII_SUPPORT_VOICE)
static void voice_send_ac(bool turn_on)
{
    oxii_ir_ac_cmd_t cmd; 
    memset(&cmd, 0, sizeof(cmd));
    // Ưu tiên dùng cấu hình AC gần nhất (MQTT) để đồng nhất vendor/mode/temp/fan
    bool loaded_last = oxii_ir_get_last_ac_cmd(&cmd);
    if (!loaded_last) {
        // Không set vendor mặc định. Chỉ thiết lập các tham số chung.
        strncpy(cmd.mode, turn_on ? "Cool" : "Auto", sizeof(cmd.mode) - 1);
        strncpy(cmd.temp, "24", sizeof(cmd.temp) - 1);
        strncpy(cmd.fan_speed, "Medium", sizeof(cmd.fan_speed) - 1);
        strncpy(cmd.swing_h, "Off", sizeof(cmd.swing_h) - 1);
        strncpy(cmd.swing_v, "Off", sizeof(cmd.swing_v) - 1);
    }
    strncpy(cmd.power, turn_on ? "On" : "Off", sizeof(cmd.power) - 1);
    
    ESP_LOGI(TAG, "🎤 Voice IR AC req: loaded_last=%d, vendor=%s, power=%s, mode=%s, temp=%s, fan=%s",
             loaded_last, cmd.vendor, cmd.power, cmd.mode, cmd.temp, cmd.fan_speed);

    // Đọc danh sách vendor AC từ flash và gửi lần lượt
    oxii_ir_ac_vendor_list_t ac_list = {0};
    oxii_database_read_ir_ac_list(&ac_list);

    if (ac_list.count > 0) {
        ESP_LOGI(TAG, "🎤 Voice IR AC multi-send: %u vendor(s) trong DB", ac_list.count);
        bool any_success = false;
        for (uint8_t i = 0; i < ac_list.count; i++) {
            if (ac_list.items[i].status == 0) continue; // Chỉ gửi vendor đang enable

            // Gán vendor theo DB và gửi
            memset(cmd.vendor, 0, sizeof(cmd.vendor));
            strncpy(cmd.vendor, ac_list.items[i].vendor, sizeof(cmd.vendor) - 1);
            ESP_LOGI(TAG, "🎤 Voice IR AC -> gửi vendor: %s", cmd.vendor);

            esp_err_t ret = oxii_ir_ac_send_std(&cmd);
            if (ret == ESP_OK) {
                any_success = true;
                // Lưu last theo vendor cuối cùng thành công
                oxii_ir_set_last_ac_cmd(&cmd);
                // Publish kết quả cho từng vendor
                oxii_mqtt_publish_ir_ac_result(&cmd);
            } else {
                ESP_LOGW(TAG, "🎤 IR AC (vendor=%s) failed: %s", cmd.vendor, esp_err_to_name(ret));
                oxii_mqtt_publish_ir_ac_result(&cmd);
            }

            // Delay ngắn giữa các lần phát để tránh chồng tín hiệu
            vTaskDelay(80 / portTICK_PERIOD_MS);
        }

        if (any_success) {
            ESP_LOGI(TAG, "🎤 IR AC multi-send hoàn tất (ít nhất 1 thành công)");
        } else {
            ESP_LOGW(TAG, "🎤 IR AC multi-send: không vendor nào thành công");
        }
        return;
    }
    // Không có vendor trong DB (enable) -> không gửi
    ESP_LOGW(TAG, "🎤 Voice IR AC: không có vendor trong DB (enable) -> bỏ qua gửi");
}
#endif

static void oxii_coexistence_init(void) 
{
    // Set BT/BLE priority cao hơn WiFi
    esp_err_t ret = esp_coex_preference_set(ESP_COEX_PREFER_BT);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "✅ Coexistence: BT priority set successfully");
    } else {
        ESP_LOGE(TAG, "❌ Failed to set BT priority: %s", esp_err_to_name(ret));
    }
}

