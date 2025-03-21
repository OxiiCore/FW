/**
 ******************************************************************************
 * @file    scenario.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "scenario.h"
#include "FlashHandler.h"
#include "BLE_Mesh_handler.h"
#include "voiceAuto.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Scenario"

#ifndef DISABLE_LOG_ALL
#define SCENARIO_LOG_INFO_ON
#endif

#ifdef SCENARIO_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define MAX_SEND_COMMAND_REPEAT     3

#define TIME_DELAY_COMMON           250
#define TIME_DELAY_COMMAND_SET      200
#define TIME_DELAY_COMMAND_ALIVE    500

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool task_runScenario = false;
bool needCheckReportToMobile = false;
bool needCheckState_sensorDetect = true;

/* Param setting */
bool state_alive[MAX_SETTING_EW] = {false, false, false, false, false, false, false, false};
bool s_setScenario[MAX_SETTING_EW] = {false, false, false, false, false, false, false, false};

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
const char* convertIdEuroWindowToString(uint8_t id) 
{
    switch (id) 
    {
	    case CUA_SO_HAT:
		    return "Cua so hat";
        case CUA_SO_LAT:
		    return "Cua so lat";
        case CUA_SO_QUAY:
		    return "Cua so quay";
        case CUA_GO:
		    return "Cua go";
        case KINH_DIEN:
		    return "Kinh dien";
        case CUA_SONG_SONG:
		    return "Cua song song";
        case CUA_GAP:
		    return "Cua gap";
        case CAM_BIEN:
		    return "Cam bien";
        default:
            return "Unknown";
    }
}

void Scenario_resetAllParam()
{
    for (uint8_t i = 0; i < MAX_SETTING_EW; i++)
    {
        state_alive[i] = false;
        s_setScenario[i] = false;
    }
    log_warning("Reset param complete\n");
}

void Scenario_sendCommandManual(uint8_t state, uint16_t adr)
{
    BLE_Mesh_srv_send_level_set_to_node(TID_CP_STATE_EW3, state, adr, 1);
}

void Scenario_checkStateSensorDetect()
{
    BLE_Mesh_srv_send_level_set_to_node(TID_CP_SENSOR_DETECT, 1, ADR_CAM_BIEN, 1);
}

void Scenario_sendCommandManualAll(uint8_t state)
{
    for (uint8_t i = 0; i < (MAX_SETTING_EW - 1); i++)
    {
        BLE_Mesh_srv_send_level_set_to_node(TID_CP_STATE_EW3, state, (ADR_BEGIN_SW_EW + (i*2)), 1);
        vTaskDelay(1000/portTICK_PERIOD_MS);
    }
}

/*******************************************************************************
 * Process Functions
 ******************************************************************************/
void Scenario_processVoiceCommand(int16_t mapId)
{
    switch (mapId)
    {
        case VOICE_MAP_ID_MO_TAT_CA:
            Scenario_sendCommandManualAll(STATE_5);
            break;
        case VOICE_MAP_ID_DONG_TAT_CA:
            Scenario_sendCommandManualAll(STATE_6);
            break;
        case VOICE_MAP_ID_MO_CUA_HAT_LEN:
            Scenario_sendCommandManual(STATE_2, ADR_CUA_SO_HAT);
            break;
        case VOICE_MAP_ID_MO_CUA_HAT_RA:
            Scenario_sendCommandManual(STATE_1, ADR_CUA_SO_HAT);  
            break;
        case VOICE_MAP_ID_DUNG_CUA_HAT:
            Scenario_sendCommandManual(STATE_3, ADR_CUA_SO_HAT);  
            break;
        case VOICE_MAP_ID_DONG_CUA_HAT:
            Scenario_sendCommandManual(STATE_4, ADR_CUA_SO_HAT);
            break;
        case VOICE_MAP_ID_MO_CUA_LAT_VAO:
            Scenario_sendCommandManual(STATE_2, ADR_CUA_SO_LAT);  
            break;
        case VOICE_MAP_ID_MO_CUA_LAT_SANG:
            Scenario_sendCommandManual(STATE_1, ADR_CUA_SO_LAT);
            break;
        case VOICE_MAP_ID_DUNG_CUA_LAT:
            Scenario_sendCommandManual(STATE_3, ADR_CUA_SO_LAT);  
            break;
        case VOICE_MAP_ID_DONG_CUA_LAT:
            Scenario_sendCommandManual(STATE_4, ADR_CUA_SO_LAT);
            break;
        case VOICE_MAP_ID_MO_CUA_QUAY:
            Scenario_sendCommandManual(STATE_1, ADR_CUA_SO_QUAY);  
            break;
        case VOICE_MAP_ID_DUNG_CUA_QUAY:
            Scenario_sendCommandManual(STATE_3, ADR_CUA_SO_QUAY);
            break;
        case VOICE_MAP_ID_DONG_CUA_QUAY:
            Scenario_sendCommandManual(STATE_4, ADR_CUA_SO_QUAY);
            break;
        case VOICE_MAP_ID_MO_CUA_GO:
            Scenario_sendCommandManual(STATE_1, ADR_CUA_GO);
            break;
        case VOICE_MAP_ID_BAT_KINH_DIEN_HAI:
            Scenario_sendCommandManual(STATE_1, ADR_KINH_DIEN);
            break;
        case VOICE_MAP_ID_TAT_KINH_DIEN_HAI:
            Scenario_sendCommandManual(STATE_4, ADR_KINH_DIEN);
            break;
        case VOICE_MAP_ID_MO_CUA_SONG_SONG:
            Scenario_sendCommandManual(STATE_1, ADR_CUA_SONG_SONG);
            break;
        case VOICE_MAP_ID_DUNG_CUA_SONG_SONG:
            Scenario_sendCommandManual(STATE_3, ADR_CUA_SONG_SONG);
            break;
        case VOICE_MAP_ID_DONG_CUA_SONG_SONG:
            Scenario_sendCommandManual(STATE_4, ADR_CUA_SONG_SONG);
            break;
        case VOICE_MAP_ID_MO_CUA_GAP:
            Scenario_sendCommandManual(STATE_1, ADR_CUA_GAP);
            break;
        case VOICE_MAP_ID_DUNG_CUA_GAP:
            Scenario_sendCommandManual(STATE_3, ADR_CUA_GAP);
            break;
        case VOICE_MAP_ID_DONG_CUA_GAP:
            Scenario_sendCommandManual(STATE_4, ADR_CUA_GAP);
            break;
    }
}

static void Scenario_taskRunScenario(void *arg)
{
    log_warning("Begin task run scenario");

    while (1)
    {
        // kiểm tra trạng thái của radar trước khi bắt bắt đầu chạy chương trình
        if (needCheckState_sensorDetect) 
        {
            Scenario_checkStateSensorDetect();
            needCheckState_sensorDetect = false;
            vTaskDelay(1000/portTICK_PERIOD_MS);
        }
        // nếu có lệnh yêu cầu kiểm tra trạng thái alive của từng thiết bị thì chạy hàm kiểm tra
        if (needCheckReportToMobile) 
        {
            // chưa xử lý lệnh
            needCheckReportToMobile = false;
        }
        vTaskDelay(10/portTICK_PERIOD_MS);
    }
    
    log_warning("Delete task run scenario");
	vTaskDelay(100/portTICK_PERIOD_MS);
    vTaskDelete(NULL);
}

void Scenario_initialize()
{
    if (task_runScenario == true) {
        log_warning("task_runScenario is running");
        return;
    }
    task_runScenario = true;
    xTaskCreatePinnedToCore(Scenario_taskRunScenario,"taskRunScenario", 6*1024, (void *)CPU_CORE_1, 5, NULL, CPU_CORE_1);
}

/***********************************************/