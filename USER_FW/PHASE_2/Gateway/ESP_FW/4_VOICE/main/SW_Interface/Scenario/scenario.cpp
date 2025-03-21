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
#include "UartVoice.h"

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

#define STATE_OFF       0
#define STATE_ON        1
#define STATE_PAUSE     2

#define PERIOL_OPEN     0
#define PERIOL_CLOSE    1

#define ID_SET_REPEAT   5
#define ID_SET_REM      4

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool start_periol = false, stop_periol = true;
bool task_runScenario = false;
bool needCheckReportToMobile = false;

/* Param setting */
bool state_alive[MAX_SETTING_EW] = {false, false, false, false, false, false};
bool s_setScenario[MAX_SETTING_EW] = {false, false, false, false, false, false, false, false, false, false, false};
uint8_t step_mainScenario = STEP_1, step_subScenario = STEP_1, scenario_number = SCENARIO_NONE;
uint8_t state_change[MAX_SETTING_EW] = {0, 0, 0, 0, 0, 0};
uint32_t time_beginRunScenario[MAX_SETTING_EW] = {0, 0, 0, 0, 0, 0};
uint32_t time_mainPeriol = 0, time_subPeriol = 0;

/*
 * Khởi tạo cho kịch bản 1
 * Kính điện = 1-10s-10s-0s
 * Cửa dọc = 2-25s-25s-0s
 * Cửa ngang = 3-10s-10s-0s
 * Của hất = 4-40s-40s-0s
 * Rèm 1, Rèm 2 = 5-60s-60s-0s
 * Thời gian nghỉ chu trình = 360s
 * Không chạy chu trình cuối, thời gian nghỉ chu trình cuối 360s
 */

timePeriolExecute periol_scenario = {
    .oneSinglePeriol = {{1, {10, 10}, 0},
                        {2, {25, 25}, 0}, 
                        {3, {10, 10}, 0}, 
                        {4, {40, 40}, 0}, 
                        {5, {60, 60}, 0}, 
                        {5, {60, 60}, 0}},
    .time_sleep = 360,
    .periol_final = {false, 360},
};

/*******************************************************************************
 * Application Functions
 ******************************************************************************/

    // CUA_LAT = 6,
    // CUA_BAN_LE = 7,
    // KINH_DIEN_MOT = 8,
    // KINH_DIEN_HAI = 9,
    // CUA_MAI = 10,
const char* convertIdEuroWindowToString(uint8_t id) 
{
    switch (id) 
    {
	    case KINH_DIEN:
		    return "Kinh dien";
        case CUA_DOC:
		    return "Cua so truot len";
        case CUA_NGANG:
		    return "Cua truot slim";
        case CUA_HAT:
		    return "Cua hat";
        case REM_1:
		    return "Rem";
        case REM_2:
		    return "Rem";
        case CUA_LAT:
            return "Cua lat";
        case CUA_BAN_LE:
            return "Cua ban le";
        case KINH_DIEN_MOT:
            return "Kinh dien 1";
        case KINH_DIEN_HAI:
            return "Kinh dien 2";
        case CUA_MAI:
            return "Cua mai";

        default:
            return "Unknown";
    }
}

uint32_t Scenario_findMaxTimeSetting()
{
    uint32_t result = 0;

    for (uint8_t i = 0; i < ID_SET_REPEAT; i++)
    {
        if ((state_alive[i]) && (periol_scenario.oneSinglePeriol[i].time_run[PERIOL_OPEN] > result)) {
            result = periol_scenario.oneSinglePeriol[i].time_run[PERIOL_OPEN];
        }
    }
    return result;
}

int8_t Scenario_findStepScenario(uint8_t step)
{
    int8_t result = -1;

    for (uint8_t id = 0; id < ID_SET_REPEAT; id++)
    {
        if (periol_scenario.oneSinglePeriol[id].number == step) {
            result = id;
            return result;
        }
    }
    return result;
}

void Scenario_resetAllParam()
{
    for (uint8_t i = 0; i < MAX_SETTING_EW; i++)
    {
        state_alive[i] = false;
        s_setScenario[i] = false;
        state_change[i] = 0;
        time_beginRunScenario[i] = 0;
    }
    time_mainPeriol = 0;
    time_subPeriol = 0;
    step_mainScenario = STEP_1;
    step_subScenario = STEP_1;
    scenario_number = SCENARIO_NONE;
    log_warning("Reset param complete\n");
}

void Scenario_sendStateAlive()
{
    int16_t level_send = 0;
    for (uint8_t i = 0; i < MAX_SETTING_EW; i++)
    {
        level_send = (level_send << 1) | state_alive[i];
    }
    BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_NODE_EW, level_send);
}

void Scenario_checkStateAlive()
{
    int repeat = MAX_SEND_COMMAND_REPEAT;
    for (uint8_t i = 0; i < MAX_SETTING_EW; i++)
    {
        state_alive[i] = false;
        for (uint8_t j = 0; j < repeat; j++)
        {
            log_info("Send check alive node [0x%04x]", ADR_BEGIN_SW_EW + (i*2));
            BLE_Mesh_cli_send_msg_set_level_to_node(TID_CP_CHECK_ALIVE_EW, 1, ADR_BEGIN_SW_EW + (i*2));
            vTaskDelay(TIME_DELAY_COMMAND_ALIVE/portTICK_PERIOD_MS);
            if (state_alive[i] == true) {
                // log_warning("Check alive \"%s\" complete\n", convertIdEuroWindowToString(i));
                break;
            }
        }
    }
    vTaskDelay(TIME_DELAY_COMMON/portTICK_PERIOD_MS);
    log_warning(" Kinh Dien-[%d] Cua Doc-[%d] Cua Ngang-[%d] Cua Hat-[%d] Rem 1-[%d] Rem 2-[%d]\n", state_alive[KINH_DIEN],
                                                                                                    state_alive[CUA_DOC],
                                                                                                    state_alive[CUA_NGANG],
                                                                                                    state_alive[CUA_BAN_LE],
                                                                                                    state_alive[REM_1],
                                                                                                    state_alive[REM_2]);
    Scenario_sendStateAlive();
}

void Scenario_setStateEuroWindow(uint8_t state, uint16_t adr, uint8_t name)
{
    bool result = false;
    uint8_t repeat = MAX_SEND_COMMAND_REPEAT;

    s_setScenario[name] = false;
    for (uint8_t i = 0; i < repeat; i++)
    {
        log_info("Send  level [%d] node [0x%04x]", state, adr);
        BLE_Mesh_cli_send_msg_set_level_to_node(TID_CP_SET_STATE_SCENARIO, state, adr);
        vTaskDelay(TIME_DELAY_COMMAND_SET/portTICK_PERIOD_MS);
        if (s_setScenario[name] == true) {
       
            // log_warning("Set \"%s\" state \"%s\" complete\n", convertIdEuroWindowToString(name), (state == STATE_OFF ? "Off" : (state == STATE_ON ? "On" : "Pause")));
            break;
        }
    }
}

void Scenario_sendCommandControl(uint8_t tid, int16_t level, uint16_t node)
{
    BLE_Mesh_cli_send_msg_set_level_to_node(tid, level, node);
}

void Scenario_setAllStateEuroWindow(uint8_t state)
{
    uint8_t repeat = MAX_SEND_COMMAND_REPEAT;

    for (uint8_t i = 0; i < repeat; i++)
    {
        Scenario_sendCommandControl(TID_CP_SET_STATE_SCENARIO, state, ALL_TO_NODE);
        vTaskDelay(TIME_DELAY_COMMAND_SET/portTICK_PERIOD_MS);
    }
}

void Scenario_sendCommandManual(uint8_t state, uint16_t adr, uint8_t name)
{
    if (start_periol && !stop_periol)
    {
        log_error("Periol is running, don't send command manual\n");
        return;
    }
    Scenario_setStateEuroWindow(state, adr, name);
}

void Scenario_setAllStateManual(uint8_t state)
{
    if (start_periol && !stop_periol)
    {
        log_error("Periol is running, don't send command manual\n");
        return;
    }
    Scenario_setAllStateEuroWindow(state);
}

void Scenario_sendCommandResetScenario()
{
    Scenario_resetAllParam();
    vTaskDelay(TIME_DELAY_COMMON/portTICK_PERIOD_MS);
    Scenario_checkStateAlive();
    vTaskDelay(TIME_DELAY_COMMON/portTICK_PERIOD_MS);
    Scenario_setAllStateEuroWindow(STATE_OFF);
}

void Scenario_reportStateEwToMobile()
{
    // gửi trạng thái chu trình có đang chạy hay không
    if (start_periol && !stop_periol) {
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_RUN_EW, 1);
    }
    else {
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_RUN_EW, 0);
    }
    // gửi trạng thái chu trình cuối có chạy hay không
    if (periol_scenario.periol_final.state) {
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_SCENARIO_EW, 1);
    }
    else {
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_SCENARIO_EW, 0);
    }

    if (start_periol && !stop_periol)
    {
        log_error("Periol is running, don't check alive node\n");
        Scenario_sendStateAlive();
    }
    else
    {
        Scenario_checkStateAlive();
    }
}

void Scenario_logScenarioSetting()
{
    log_warning("\"Kính Điện\": %d-%ds-%ds, \"Cửa Dọc\": %d-%ds-%ds, \"Cửa Ngang\": %d-%ds-%ds, \"Cửa Hất\": %d-%ds-%ds, \"Rèm\": %d-%ds-%ds", 
                periol_scenario.oneSinglePeriol[KINH_DIEN].number, periol_scenario.oneSinglePeriol[KINH_DIEN].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[KINH_DIEN].time_sleep, 
                periol_scenario.oneSinglePeriol[CUA_DOC].number, periol_scenario.oneSinglePeriol[CUA_DOC].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[CUA_DOC].time_sleep, 
                periol_scenario.oneSinglePeriol[CUA_NGANG].number, periol_scenario.oneSinglePeriol[CUA_NGANG].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[CUA_NGANG].time_sleep, 
                periol_scenario.oneSinglePeriol[CUA_HAT].number, periol_scenario.oneSinglePeriol[CUA_HAT].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[CUA_HAT].time_sleep, 
                periol_scenario.oneSinglePeriol[REM_1].number, periol_scenario.oneSinglePeriol[REM_1].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[REM_1].time_sleep);
    
    log_warning("\"Thời Gian Nghỉ Chính\": %ds", periol_scenario.time_sleep); 
    log_warning("\"Chu Trình Cuối\": %s, \"Thời Gian Nghỉ\": %ds", (periol_scenario.periol_final.state == true) ? "Có" : "Không", periol_scenario.periol_final.time_sleep);
}


void Scenario_all_Command_gate(uint8_t state){
    Scenario_sendCommandManual(state, ADR_ALL_GATE, ALL_GATE);
}
/*******************************************************************************
 * Process Functions
 ******************************************************************************/
void Scenario_processVoiceCommand(int16_t mapId)
{
    switch (mapId)
    {
        // case BAT_KICH_BAN_MOT:
        //     {
        //         Scenario_startPeriol(false);
        //         vTaskDelay(TIME_DELAY_COMMON/portTICK_PERIOD_MS);
        //         periol_scenario.periol_final.state = false;
        //         Flash_saveScenarioData();
        //         BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_SCENARIO_EW, 0);
        //         vTaskDelay(TIME_DELAY_COMMON/portTICK_PERIOD_MS);
        //         Scenario_startPeriol(true);
        //     }
        //     break;
        // case BAT_KICH_BAN_HAI:
        //     {
        //         Scenario_startPeriol(false);
        //         vTaskDelay(TIME_DELAY_COMMON/portTICK_PERIOD_MS);
        //         periol_scenario.periol_final.state = true;
        //         Flash_saveScenarioData();
        //         BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_SCENARIO_EW, 1);
        //         vTaskDelay(TIME_DELAY_COMMON/portTICK_PERIOD_MS);
        //         Scenario_startPeriol(true);
        //     }
        //     break;
        // case BAT_KICH_BAN:
        //     Scenario_startPeriol(true);
        //     break;
        // case TAT_KICH_BAN:
        //     Scenario_startPeriol(false);
        //     break;
        case MO_TAT_CA_CUA_RA:
            Scenario_all_Command_gate(STATE_ON);
            uartVoice_sendCallSwitch(1,1);
            break;
        case DONG_TAT_CA_CUA_VAO:
            Scenario_all_Command_gate(STATE_OFF);
            uartVoice_sendCallSwitch(1,1);
            break;

        case MO_CUA_HAT_LEN_TREN:
            Scenario_sendCommandManual(STATE_ON, ADR_CUA_HAT, CUA_HAT);
            uartVoice_sendCallSwitch(1,1);
            break;
        case MO_CUA_HAT_RA_NGOAI:
            Scenario_sendCommandManual(STATE_PAUSE, ADR_CUA_HAT, CUA_HAT);
            uartVoice_sendCallSwitch(1,1);
            break;
        case DONG_CUA_HAT_VAO: 
            Scenario_sendCommandManual(STATE_OFF, ADR_CUA_HAT, CUA_HAT);
            uartVoice_sendCallSwitch(1,1);  
            break;
        case MO_CUA_LAT_VAO_TRONG:
            Scenario_sendCommandManual(STATE_ON, ADR_CUA_LAT, CUA_LAT);
            uartVoice_sendCallSwitch(1,1);
            break;
        case MO_CUA_LAT_SANG_NGANG:
            Scenario_sendCommandManual(STATE_PAUSE, ADR_CUA_LAT, CUA_LAT);
            uartVoice_sendCallSwitch(1,1);
            break;
        case DONG_CUA_LAT_VAO: 
            Scenario_sendCommandManual(STATE_OFF, ADR_CUA_LAT, CUA_LAT);
            uartVoice_sendCallSwitch(1,1);  
            break;
        case MO_CUA_BAN_LE_RA:
            Scenario_sendCommandManual(STATE_ON, ADR_CUA_BAN_LE, CUA_BAN_LE);
            uartVoice_sendCallSwitch(1,1);
            break;
        case DONG_CUA_BAN_LE_VAO:
            Scenario_sendCommandManual(STATE_OFF, ADR_CUA_BAN_LE, CUA_BAN_LE);
            uartVoice_sendCallSwitch(1,1);
            break;
        case BAT_KINH_DIEN_MOT_LEN:
            Scenario_sendCommandManual(STATE_ON, ADR_KINH_DIEN_MOT, KINH_DIEN_MOT);
            uartVoice_sendCallSwitch(1,1);
            break;
        case TAT_KINH_DIEN_MOT_DI: 
            Scenario_sendCommandManual(STATE_OFF, ADR_KINH_DIEN_MOT, KINH_DIEN_MOT);
            uartVoice_sendCallSwitch(1,1);  
            break;
        case BAT_KINH_DIEN_HAI_LEN:
            Scenario_sendCommandManual(STATE_ON, ADR_KINH_DIEN_HAI, KINH_DIEN_HAI);
            uartVoice_sendCallSwitch(1,1);
            break;
        case TAT_KINH_DIEN_HAI_DI: 
            Scenario_sendCommandManual(STATE_OFF, ADR_KINH_DIEN_HAI, KINH_DIEN_HAI);
            uartVoice_sendCallSwitch(1,1);  
            break;
        case BAT_TAT_CA_KINH_DIEN:
            Scenario_sendCommandManual(STATE_ON, ADR_KINH_DIEN_HAI, KINH_DIEN_HAI);
            Scenario_sendCommandManual(STATE_ON, ADR_KINH_DIEN_MOT, KINH_DIEN_MOT);
            uartVoice_sendCallSwitch(1,1);
            break;
        case TAT_TAT_CA_KINH_DIEN: 
            Scenario_sendCommandManual(STATE_OFF, ADR_KINH_DIEN_HAI, KINH_DIEN_HAI);
            Scenario_sendCommandManual(STATE_OFF, ADR_KINH_DIEN_MOT, KINH_DIEN_MOT);
            uartVoice_sendCallSwitch(1,1);  
            break;
        case MO_CUA_TRUOT_NGANG_RA: 
            Scenario_sendCommandManual(STATE_ON, ADR_CUA_TRUOT_NGANG, CUA_NGANG);
            uartVoice_sendCallSwitch(1,1);  
            break;
        case DONG_CUA_TRUOT_NGANG_VAO:
            Scenario_sendCommandManual(STATE_OFF, ADR_CUA_TRUOT_NGANG, CUA_NGANG);
            uartVoice_sendCallSwitch(1,1);
            break;
        case MO_CUA_MAI_RA: 
            Scenario_sendCommandManual(STATE_ON, ADR_CUA_MAI, CUA_MAI);
            uartVoice_sendCallSwitch(1,1);  
            break;
        case DONG_CUA_MAI_VAO:
            Scenario_sendCommandManual(STATE_OFF, ADR_CUA_MAI, CUA_MAI);
            uartVoice_sendCallSwitch(1,1);
            break;
        // case DONG_CUA_TRUOT_DOC:
        //     Scenario_sendCommandManual(STATE_OFF, ADR_TRUOT_DOC, CUA_DOC);  
        //     break;
        // case MO_CUA_TRUOT_NGANG:
        //     Scenario_sendCommandManual(STATE_ON, ADR_TRUOT_NGANG, CUA_NGANG);
        //     break;
        // case DONG_CUA_TRUOT_NGANG:   
        //     Scenario_sendCommandManual(STATE_OFF, ADR_TRUOT_NGANG, CUA_NGANG);  
        //     break;
        // // case MO_CUA_HAT:
        // case 3:// mo cua hat len tren
        //     Scenario_sendCommandManual(STATE_ON, ADR_CUA_HAT, CUA_HAT);
        //     break;
        // case DONG_CUA_HAT:
        //     Scenario_sendCommandManual(STATE_OFF, ADR_CUA_HAT, CUA_HAT);  
        //     break;
        // case MO_REM:
        //     Scenario_sendCommandManual(STATE_ON, ADR_REM_1, REM_1);
        //     Scenario_sendCommandManual(STATE_ON, ADR_REM_2, REM_2);
        //     break;
        // case DONG_REM:
        //     Scenario_sendCommandManual(STATE_OFF, ADR_REM_1, REM_1);
        //     Scenario_sendCommandManual(STATE_OFF, ADR_REM_2, REM_2);
        //     break;
        // case MO_TAT_CA:
        //     Scenario_setAllStateManual(STATE_ON);
        //     break;
        // case DONG_TAT_CA:
        //     Scenario_setAllStateManual(STATE_OFF);
        //     break;
    }
}

void Scenario_runScenario()
{
    switch (scenario_number)
    {
        case SCENARIO_NONE:
            {
                scenario_number = SCENARIO_MAIN;
                log_warning("Change To SCENARIO_MAIN");
                step_mainScenario = STEP_1;
                log_warning("Change To Main STEP_%d", step_mainScenario);
            }
            break;
        case SCENARIO_MAIN:
            {
                int8_t step_run = Scenario_findStepScenario(step_mainScenario);
                if ((step_run >= 0) && (step_run < ID_SET_REM))
                {
                    if (state_alive[step_run]) {
                        if (time_beginRunScenario[step_run] == 0) {
                            log_warning("Begin periol open main step_%d [%d]", step_mainScenario, xTaskGetTickCount());
                            time_beginRunScenario[step_run] = xTaskGetTickCount();
                            Scenario_setStateEuroWindow(STATE_ON, ADR_BEGIN_SW_EW + (step_run*2), step_run);
                        }

                        if (((xTaskGetTickCount() - time_beginRunScenario[step_run]) > (uint64_t)(periol_scenario.oneSinglePeriol[step_run].time_run[PERIOL_OPEN]*1000)) && (state_change[step_run] == 0)) {
                            log_warning("Begin periol close main step_%d [%d]", step_mainScenario, xTaskGetTickCount());
                            Scenario_setStateEuroWindow(STATE_OFF, ADR_BEGIN_SW_EW + (step_run*2), step_run);
                            time_beginRunScenario[step_run] = xTaskGetTickCount();
                            state_change[step_run] = 1;
                        }

                        if (((xTaskGetTickCount() - time_beginRunScenario[step_run]) > (uint64_t)(periol_scenario.oneSinglePeriol[step_run].time_run[PERIOL_CLOSE]*1000)) && (state_change[step_run] == 1)) {
                            log_warning("Begin periol sleep main step_%d [%d]", step_mainScenario, xTaskGetTickCount());
                            time_beginRunScenario[step_run] = xTaskGetTickCount();
                            state_change[step_run] = 2;
                        }

                        if (((xTaskGetTickCount() - time_beginRunScenario[step_run]) > (uint64_t)(periol_scenario.oneSinglePeriol[step_run].time_sleep*1000)) && (state_change[step_run] == 2)) {
                            time_beginRunScenario[step_run] = 0;
                            state_change[step_run] = 0;
                            step_mainScenario++;
                            log_warning("Change To Main STEP_%d", step_mainScenario);
                        }
                    }
                    else
                    {
                        step_mainScenario++;
                        log_warning("Main STEP_%d", step_mainScenario);
                    }
                }
                else if (step_run == ID_SET_REM)
                {
                    if ((state_alive[REM_1] || state_alive[REM_2])) {
                        if ((time_beginRunScenario[REM_1] == 0) || (time_beginRunScenario[REM_2] == 0)) {
                            log_warning("Begin periol open main step_%d [%d]", step_mainScenario, xTaskGetTickCount());
                            time_beginRunScenario[REM_1] = xTaskGetTickCount();
                            time_beginRunScenario[REM_2] = xTaskGetTickCount();
                            Scenario_setStateEuroWindow(STATE_ON, ADR_REM_1, REM_1);
                            Scenario_setStateEuroWindow(STATE_ON, ADR_REM_2, REM_2);
                        }

                        if (((xTaskGetTickCount() - time_beginRunScenario[ID_SET_REM]) > (uint64_t)(periol_scenario.oneSinglePeriol[ID_SET_REM].time_run[PERIOL_OPEN]*1000)) && (state_change[ID_SET_REM] == 0)) {
                            log_warning("Begin periol close main step_%d [%d]", step_mainScenario, xTaskGetTickCount());
                            Scenario_setStateEuroWindow(STATE_OFF, ADR_REM_1, REM_2);
                            Scenario_setStateEuroWindow(STATE_OFF, ADR_REM_2, REM_2);
                            time_beginRunScenario[REM_1] = xTaskGetTickCount();
                            time_beginRunScenario[REM_2] = xTaskGetTickCount();
                            state_change[REM_1] = 1;
                            state_change[REM_2] = 1;
                        }

                        if (((xTaskGetTickCount() - time_beginRunScenario[ID_SET_REM]) > (uint64_t)(periol_scenario.oneSinglePeriol[ID_SET_REM].time_run[PERIOL_CLOSE]*1000)) && (state_change[ID_SET_REM] == 1)) {
                            log_warning("Begin periol sleep main step_%d [%d]", step_mainScenario, xTaskGetTickCount());
                            time_beginRunScenario[REM_1] = xTaskGetTickCount();
                            time_beginRunScenario[REM_2] = xTaskGetTickCount();
                            state_change[REM_1] = 2;
                            state_change[REM_2] = 2;
                        }

                        if (((xTaskGetTickCount() - time_beginRunScenario[ID_SET_REM]) > (uint64_t)(periol_scenario.oneSinglePeriol[ID_SET_REM].time_sleep*1000)) && (state_change[ID_SET_REM] == 2)) {
                            time_beginRunScenario[REM_1] = 0;
                            time_beginRunScenario[REM_2] = 0;
                            state_change[REM_1] = 0;
                            state_change[REM_2] = 0;
                            step_mainScenario++;
                            log_warning("Change To Main STEP_%d", step_mainScenario);
                        }
                    }
                    else
                    {
                        step_mainScenario++;
                        log_warning("Main STEP_%d", step_mainScenario);
                    }
                }
                else if (step_run == -1)
                {
                    if (time_mainPeriol == 0) {
                        log_warning("Begin periol main sleep [%d]", xTaskGetTickCount());
                        time_mainPeriol = xTaskGetTickCount();
                    }
                    if ((xTaskGetTickCount() - time_mainPeriol) > (uint64_t)(periol_scenario.time_sleep*1000)) {
                        log_warning("End periol main sleep [%d]", xTaskGetTickCount());
                        for (uint8_t i = 0; i < MAX_SETTING_EW; i++)
                        {
                            time_beginRunScenario[i] = 0;
                            state_change[i] = 0;
                        }
                        time_mainPeriol = 0;

                        if (periol_scenario.periol_final.state == true) {
                            scenario_number = SCENARIO_SUB;
                            log_warning("Change To SCENARIO_SUB");
                            step_subScenario = STEP_1;
                            log_warning("Change To Sub STEP_%d", step_subScenario);
                        }
                        else {
                            scenario_number = SCENARIO_NONE;
                            log_warning("Change To SCENARIO_NONE");
                        }
                    }
                }
            }
            break;
        case SCENARIO_SUB:
            {
                uint32_t maxTimeChangeStep = Scenario_findMaxTimeSetting();
                switch (step_subScenario)
                {
                    case STEP_1:
                        if (time_subPeriol == 0) {
                            log_warning("Begin periol sub [%d]", xTaskGetTickCount());
                            time_subPeriol = xTaskGetTickCount();
                        }
                        for (uint8_t i = 0; i < MAX_SETTING_EW; i++)
                        {
                            if (state_alive[i]) {
                                time_beginRunScenario[i] = xTaskGetTickCount();
                                Scenario_setStateEuroWindow(STATE_ON, ADR_BEGIN_SW_EW + (i*2), i);
                            }
                        }
                        step_subScenario = STEP_2;
                        log_warning("Change To Sub STEP_%d", step_subScenario);
                        break;
                    case STEP_2:
                        for (uint8_t i = 0; i < MAX_SETTING_EW; i++)
                        {
                            if (state_alive[i]) {
                                if (((xTaskGetTickCount() - time_beginRunScenario[i]) > (uint64_t)(periol_scenario.oneSinglePeriol[i].time_run[PERIOL_OPEN]*1000)) && (state_change[i] == 0)) {
                                    Scenario_setStateEuroWindow(STATE_OFF, ADR_BEGIN_SW_EW + (i*2), i);
                                    state_change[i] = 1;
                                }
                            }
                        }
                        
                        if ((xTaskGetTickCount() - time_subPeriol) > (uint64_t)(maxTimeChangeStep*1000*2)) {
                            log_warning("End periol sub [%d]", xTaskGetTickCount());
                            time_subPeriol = 0;
                            step_subScenario = STEP_3;
                            log_warning("Change To Sub STEP_%d", step_subScenario);
                        }
                        break;
                    case STEP_3:
                        {
                            if (time_subPeriol == 0) {
                                log_warning("Begin periol sub sleep [%d]", xTaskGetTickCount());
                                time_subPeriol = xTaskGetTickCount();
                            }
                            if ((xTaskGetTickCount() - time_subPeriol) > (uint64_t)(periol_scenario.periol_final.time_sleep*1000)) {
                                log_warning("End periol sub sleep [%d]", xTaskGetTickCount());
                                for (uint8_t i = 0; i < MAX_SETTING_EW; i++)
                                {
                                    time_beginRunScenario[i] = 0;
                                    state_change[i] = 0;
                                }
                                time_mainPeriol = 0;
                                time_subPeriol = 0;

                                scenario_number = SCENARIO_NONE;
                                log_warning("Change To SCENARIO_NONE");
                            }
                        }
                        break;
                }
            }
            break;
    }
}

static void Scenario_taskRunScenario(void *arg)
{
    uint8_t state_runScenario = 0;
    uint32_t time_resetScenario = 0;
    uint32_t time_startRunScenario = 0;

    log_warning("Begin task run scenario");
    while (1)
    {
        if (start_periol && !stop_periol)
        {
            if ((time_resetScenario == 0) && (state_runScenario == 0)) {
                Scenario_sendCommandResetScenario();
                time_startRunScenario = Scenario_findMaxTimeSetting();
                printf("Please wait after %ds...\n", time_startRunScenario);
                time_resetScenario = xTaskGetTickCount();
                state_runScenario = 1;
            }

            if (((xTaskGetTickCount() - time_resetScenario) > (uint64_t)(time_startRunScenario*1000)) && (state_runScenario == 1)) {
                printf("Start run scenario auto\n");
                state_runScenario = 2;
            }

            if (state_runScenario == 2) {
                Scenario_runScenario();
            }
        }
        else
        {
            time_resetScenario = 0;
            state_runScenario = 0;
            time_startRunScenario = 0;
        }

        vTaskDelay(10/portTICK_PERIOD_MS);

        if (needCheckReportToMobile) {
            Scenario_reportStateEwToMobile();
            needCheckReportToMobile = false;
        }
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
    xTaskCreatePinnedToCore(Scenario_taskRunScenario,"taskRunScenario", 4*1024, (void *)CPU_CORE_1, 5, NULL, CPU_CORE_1);
}

/*******************************************************************************
 * Setting Functions
 ******************************************************************************/
void Scenario_loadDataInStore()
{
    if (!Flash_loadScenarioData())
    {
        Flash_saveScenarioData();
    }
}

void Scenario_settingSubScenario(uint8_t state, uint32_t time_sleep)
{
    // nếu chu trình đang chạy tự động thì không cho phép cài đặt
    if (!start_periol && stop_periol) 
    {
        if (state == 0) {
            log_info("Active only run main scenario");
            periol_scenario.periol_final.state = false;
            Flash_saveScenarioData();
            BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_SCENARIO_EW, 0);
            BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_SUB_TASK_SCENARIO, 1);
        }
        else if (state == 1) {
            log_info("Active run main scenario with sub scenario");
            periol_scenario.periol_final.state = true;
            periol_scenario.periol_final.time_sleep = time_sleep;
            log_info("Setting sub scenario: [time sleep - %ds]", time_sleep);
            Flash_saveScenarioData();
            BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_SCENARIO_EW, 1);
            BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_SUB_TASK_SCENARIO, 1);
        }
        else {
            log_error("Setting invalid");
            BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_SUB_TASK_SCENARIO, 0);
        }
    }
    else 
    {
        log_error("Scenario is running, don't setting");
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_SUB_TASK_SCENARIO, -1);
    }
}

void Scenario_settingScenarioData(uint8_t id, uint32_t time_periol, uint32_t time_sleep)
{
    // nếu chu trình đang chạy tự động thì không cho phép cài đặt
    if (!start_periol && stop_periol) 
    {
        if (id > ID_SET_REPEAT) {
            log_error("Setting invalid");
            BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_SCENARIO, 0);
        }
        else if (id == ID_SET_REPEAT) {
            log_info("Setting main scenario: [time sleep - %ds]", time_sleep);
            periol_scenario.time_sleep = time_sleep;
            Flash_saveScenarioData();
            BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_SCENARIO, 1);
        }
        else if (id == ID_SET_REM) {
            log_info("Setting info: \"%s\" [time periol: %ds - time sleep: %ds]", convertIdEuroWindowToString(id), time_periol, time_sleep);
            for (uint8_t i = 0; i < 2; i++)
            {
                periol_scenario.oneSinglePeriol[id+i].time_run[PERIOL_OPEN] = time_periol;
                periol_scenario.oneSinglePeriol[id+i].time_run[PERIOL_CLOSE] = time_periol;
                periol_scenario.oneSinglePeriol[id+i].time_sleep = time_sleep;
            }
            Flash_saveScenarioData();
            BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_SCENARIO, 1);
        }
        else {
            log_info("Setting info: \"%s\" [time periol: %ds - time sleep: %ds]", convertIdEuroWindowToString(id), time_periol, time_sleep);
            periol_scenario.oneSinglePeriol[id].time_run[PERIOL_OPEN] = time_periol;
            periol_scenario.oneSinglePeriol[id].time_run[PERIOL_CLOSE] = time_periol;
            periol_scenario.oneSinglePeriol[id].time_sleep = time_sleep;
            Flash_saveScenarioData();
            BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_SCENARIO, 1);
        }
    }
    else 
    {
        log_error("Scenario is running, don't setting");
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_SCENARIO, -1);
    }
}

void Scenario_settingNoNumberScenario(uint8_t id_1, uint8_t id_2, uint8_t id_3, uint8_t id_4, uint8_t id_5)
{
    // nếu chu trình đang chạy tự động thì không cho phép cài đặt
    if (!start_periol && stop_periol) 
    {
        if (id_1 == ID_SET_REM) {
            periol_scenario.oneSinglePeriol[REM_1].number = 1;
            periol_scenario.oneSinglePeriol[REM_2].number = 1;
            periol_scenario.oneSinglePeriol[id_2].number = 2;
            periol_scenario.oneSinglePeriol[id_3].number = 3;
            periol_scenario.oneSinglePeriol[id_4].number = 4;
            periol_scenario.oneSinglePeriol[id_5].number = 5;
        }
        else if (id_2 == ID_SET_REM) {
            periol_scenario.oneSinglePeriol[REM_1].number = 2;
            periol_scenario.oneSinglePeriol[REM_2].number = 2;
            periol_scenario.oneSinglePeriol[id_1].number = 1;
            periol_scenario.oneSinglePeriol[id_3].number = 3;
            periol_scenario.oneSinglePeriol[id_4].number = 4;
            periol_scenario.oneSinglePeriol[id_5].number = 5;
        }
        else if (id_3 == ID_SET_REM) {
            periol_scenario.oneSinglePeriol[REM_1].number = 3;
            periol_scenario.oneSinglePeriol[REM_2].number = 3;
            periol_scenario.oneSinglePeriol[id_1].number = 1;
            periol_scenario.oneSinglePeriol[id_2].number = 2;
            periol_scenario.oneSinglePeriol[id_4].number = 4;
            periol_scenario.oneSinglePeriol[id_5].number = 5;
        }
        else if (id_4 == ID_SET_REM) {
            periol_scenario.oneSinglePeriol[REM_1].number = 4;
            periol_scenario.oneSinglePeriol[REM_2].number = 4;
            periol_scenario.oneSinglePeriol[id_1].number = 1;
            periol_scenario.oneSinglePeriol[id_2].number = 2;
            periol_scenario.oneSinglePeriol[id_3].number = 3;
            periol_scenario.oneSinglePeriol[id_5].number = 5;
        }
        else if (id_5 == ID_SET_REM) {
            periol_scenario.oneSinglePeriol[REM_1].number = 5;
            periol_scenario.oneSinglePeriol[REM_2].number = 5;
            periol_scenario.oneSinglePeriol[id_1].number = 1;
            periol_scenario.oneSinglePeriol[id_2].number = 2;
            periol_scenario.oneSinglePeriol[id_3].number = 3;
            periol_scenario.oneSinglePeriol[id_4].number = 4;
        }
        Flash_saveScenarioData();
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_NO_NUMBER_SCENARIO, 1);
        Scenario_logScenarioSetting();
    }
    else 
    {
        log_error("Scenario is running, don't setting");
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_SET_NO_NUMBER_SCENARIO, -1);
    }
}

void Scenario_startPeriol(bool state)
{
    if (state) {
        log_warning("Start Run Scenario");
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_START_TASK_SCENARIO, 1);
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_RUN_EW, 1);
        start_periol = true;
        stop_periol = false;
    }
    else {
        log_warning("Stop Run Scenario");
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_START_TASK_SCENARIO, 1);
        BLE_Mesh_srv_send_msg_status_lvl_to_mobile(TID_UP_STATE_RUN_EW, 0);
        start_periol = false;
        stop_periol = true;
    }
}

/*******************************************************************************
 * Flash Functions
 ******************************************************************************/
bool Flash_saveScenarioData()
{
    if (FlashHandler_setData(NAMESPACE_SCENARIO, KEY_SCENARIO_DATA, &periol_scenario, sizeof(periol_scenario))) {
        log_info("Set scenario data success");
        return true;
    }
    else {
        log_error("Set scenario data fail");
        return false;
    }
}

bool Flash_loadScenarioData()
{
    if (FlashHandler_getData(NAMESPACE_SCENARIO, KEY_SCENARIO_DATA, &periol_scenario)) {
        printf("Get scenario data:\r\n");
        printf(" Kinh_Dien: %d-%ds-%ds-%ds, Cua_Doc: %d-%ds-%ds-%ds, Cua_Ngang: %d-%ds-%ds-%ds, Cua_Hat: %d-%ds-%ds-%ds, Rem_1: %d-%ds-%ds-%ds, Rem_2: %d-%ds-%ds-%ds\n", 
                periol_scenario.oneSinglePeriol[KINH_DIEN].number, periol_scenario.oneSinglePeriol[KINH_DIEN].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[KINH_DIEN].time_run[PERIOL_CLOSE], periol_scenario.oneSinglePeriol[KINH_DIEN].time_sleep, 
                periol_scenario.oneSinglePeriol[CUA_DOC].number, periol_scenario.oneSinglePeriol[CUA_DOC].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[CUA_DOC].time_run[PERIOL_CLOSE], periol_scenario.oneSinglePeriol[CUA_DOC].time_sleep, 
                periol_scenario.oneSinglePeriol[CUA_NGANG].number, periol_scenario.oneSinglePeriol[CUA_NGANG].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[CUA_NGANG].time_run[PERIOL_CLOSE], periol_scenario.oneSinglePeriol[CUA_NGANG].time_sleep, 
                periol_scenario.oneSinglePeriol[CUA_HAT].number, periol_scenario.oneSinglePeriol[CUA_HAT].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[CUA_HAT].time_run[PERIOL_CLOSE], periol_scenario.oneSinglePeriol[CUA_HAT].time_sleep, 
                periol_scenario.oneSinglePeriol[REM_1].number, periol_scenario.oneSinglePeriol[REM_1].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[REM_1].time_run[PERIOL_CLOSE], periol_scenario.oneSinglePeriol[REM_1].time_sleep, 
                periol_scenario.oneSinglePeriol[REM_2].number, periol_scenario.oneSinglePeriol[REM_2].time_run[PERIOL_OPEN], periol_scenario.oneSinglePeriol[REM_2].time_run[PERIOL_CLOSE], periol_scenario.oneSinglePeriol[REM_2].time_sleep);
        
        printf(" Thoi_Gian_Nghi_Chinh: %ds\n", periol_scenario.time_sleep); 
        printf(" Chu_Trinh_Cuoi: %s, Thoi_Gian_Nghi: %ds\n", (periol_scenario.periol_final.state == true) ? "Yes" : "No", periol_scenario.periol_final.time_sleep);
        return true;
    }
    else {
        printf("Get scenario data: no data\n");
        return false;
    }
}

/***********************************************/