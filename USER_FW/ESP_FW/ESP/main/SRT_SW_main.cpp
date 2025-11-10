/**
 ******************************************************************************
 * @file    SRT_SW_main.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Global.h"
#include "esp_timer.h"
#include "Gateway_config.h"
#include "Wifi_handler.h"
#include "HttpHandler.h"
#include "MqttHandler.h"
#include "HTG_Utility.h"
#include "OutputControl.h"
#include "BLE_handler.h"
#include "DateTime.h"
#include "WatchDog.h"
#include "OTA_http.h"
#include "FlashHandler.h"
#include "BLD_mcuTouch.h"
#include "UartTouch.h"
// IR and Voice features removed
// #include "UartVoice.h"
// #include "BLD_mcuVoice.h"
// #include "rmtDriver.h"
// #include "IRSender.h"
// #include "remoteControl.h"
// #include "IRrecord.h"
// #include "voiceAuto.h"
// #include "irDecode.h"
#include "myCronJob.h"
#include "timeCheck.h"
#include "wifi_repeater.h"
#include "SMT_Protocol.h"
#include "BLE_Mesh_handler.h"
#include "BLE_Mesh_flash.h"
#include <esp_system.h>

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Main App"

#ifndef DISABLE_LOG_ALL
#define MAIN_LOG_INFO_ON
#endif

#ifdef MAIN_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define INFO_RAM_DEFAULT (MALLOC_CAP_DEFAULT)
#define INFO_RAM_INTERNAL (MALLOC_CAP_8BIT | MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)
#define INFO_RAM_EXTERNAL (MALLOC_CAP_SPIRAM)

// Memory monitoring interval (milliseconds)
// Recommend: 30000 (30s) for debugging, 60000 (60s) for production
// #define MEMORY_MONITOR_INTERVAL_MS  30000 

#define TIME_TASK_DELAY 200
// IR feature removed
// #define TIME_OUT_IR_SEND 2000
#define TIME_UPDATE_INFO_NORMAL_NODE 2000
#define TIME_WIFI_WAKE_UP 120000
#define TIME_OUT_PROGRESS_PROVISIONING 25000
#define TIME_UNLOCK_CONNECT_MULTI 200
#define TIME_OUT_MOBILE_JOIN_MESH 180000
#define TIME_REPORT_LIST_NODE 600000 /* 10 phút */
#define TIME_REMOVE_STALE_NODE (30*60*1000) /* 30 phút */

#define AUTO_HARD_RESET_ON_BOOT
#define AUTO_HARD_RESET_DELAY_SEC 60  // Delay in seconds before auto hard reset (time to onboard)

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool isWifiCofg;
extern bool isHardReset;
extern bool needSendFirmVerMqtt; 
extern bool g_isMqttConnected;
extern bool g_newInfoWifiPass;
// IR and Voice features removed
// extern bool irRecording;
// extern bool irSending;
// extern bool isRmtInRx;
// extern bool isLearningIr;
// extern bool needStopSendToRecord;
// extern bool checkStateIrSendCmd;
// extern bool startLedVoice;
extern bool checkStateOtaEsp;
extern bool endProcessBuffer;
extern bool state_bleWifi;
extern bool check_userId;
extern bool checkApConnect;
extern bool stateSmartRepeater;
extern bool bleMesh_wifiWakeUp;
extern bool progress_provisioning;
extern bool lock_connect_multi;
extern bool s_mobile_join_mesh;
extern uint8_t connect_count;
extern uint8_t otaPhase;
// Voice feature removed - ra_mcu_firm was in BLD_mcuVoice.cpp
// extern uint16_t ra_mcu_firm;
static uint16_t ra_mcu_firm = 0; // Stub variable - Voice feature removed
extern uint16_t msp_mcu_firm;
extern struct tm timeLocal;
extern info_repeater_t info_repeater;
extern confirmEndOta confirmEndOta_t;
extern ble_mesh_info_provision info_provision;
extern info_gateway_node gateway_node;
extern info_normal_node normal_node;
extern ble_mesh_info_active info_active;
// IR and Voice features removed
// extern activeVoice_t active_voice;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
// IR feature removed
// typedef enum 
// {
//     STATE_IR_NONE = 0,
//     STATE_IR_RX,
//     STATE_IR_TX,
//     STATE_IX_MAX
// } ir_state_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool begin_active_device = false, end_active_device = false;
bool needCheckVersionEspOta = true;
bool getInfoWifiMobileToEsp = false;
bool time_waitConnect = false;
bool needUpdateAllSettingLocal = true;
bool checkUpdateInfoNormalNode = false;
bool needSendStatusWifiWakeUp = true;
char g_product_Id[PRODUCT_ID_LEN] = "MCTC3001";
char g_password[PASSWORD_LEN] = PASSWORD_PRODUCT;
uint8_t g_macDevice[LEN_MAC];
uint8_t timeoutCnt = 0;
uint8_t stateReportNodeAlive = 0;
uint8_t count_proxy = 0;
uint16_t count_timeResetNodeGateway = 0;
uint32_t g_user_ID = 0;
// IR feature removed
// uint32_t timeOutIrSendCmd = 0;
uint32_t timeCheckNodeAlive = 0; 
uint32_t timeUpdateInfoNormalNode = 0;
uint32_t timeCheckGatewayAlive = 0; 
uint32_t timeCheckWifiWakeUp = 0; 
uint32_t timeProgressProvisioning = 0;
uint32_t timeUnlockConnectMulti = 0;
uint32_t timeOutMobileJoinMesh = 0;
uint32_t timeReportListNode = 0;
// IR feature removed
// ir_state_t irState = STATE_IR_NONE;
// RingbufHandle_t rb = NULL;
time_t time_now;
// Alive Mesh periodic sender (Node side)
uint32_t timeSendAliveMesh = 0;
uint32_t intervalSendAliveMesh = 0;

/*******************************************************************************
 * Print Data Switch
 ******************************************************************************/
static void printResetReason()
{
    esp_reset_reason_t reset_reason = esp_reset_reason();
    log_error("Reset reason is: [%d->\"%s\"]\n", reset_reason, Reason_Reset_String(reset_reason));
    /**************************************************************************/
    // NO_MEAN                =  0,
    // POWERON_RESET          =  1,    /**<1, Vbat power on reset*/
    // SW_RESET               =  3,    /**<3, Software reset digital core*/
    // OWDT_RESET             =  4,    /**<4, Legacy watch dog reset digital core*/
    // DEEPSLEEP_RESET        =  5,    /**<3, Deep Sleep reset digital core*/
    // SDIO_RESET             =  6,    /**<6, Reset by SLC module, reset digital core*/
    // TG0WDT_SYS_RESET       =  7,    /**<7, Timer Group0 Watch dog reset digital core*/
    // TG1WDT_SYS_RESET       =  8,    /**<8, Timer Group1 Watch dog reset digital core*/
    // RTCWDT_SYS_RESET       =  9,    /**<9, RTC Watch dog Reset digital core*/
    // INTRUSION_RESET        = 10,    /**<10, Instrusion tested to reset CPU*/
    // TGWDT_CPU_RESET        = 11,    /**<11, Time Group reset CPU*/
    // SW_CPU_RESET           = 12,    /**<12, Software reset CPU*/
    // RTCWDT_CPU_RESET       = 13,    /**<13, RTC Watch dog Reset CPU*/
    // EXT_CPU_RESET          = 14,    /**<14, for APP CPU, reseted by PRO CPU*/
    // RTCWDT_BROWN_OUT_RESET = 15,    /**<15, Reset when the vdd voltage is not stable*/
    // RTCWDT_RTC_RESET       = 16     /**<16, RTC Watch dog reset digital core and rtc module*/
    /**************************************************************************/
}

static void printCommonMode()
{
    // tạm thời chưa xử lý
}

static void printCommonInfo()
{
    log_warning("Device_Name: \"%s\", Model_Number: [%d], Model_Name: \"%s\"\n", DEVICE_NAME, MODEL_VER_NUMBER, MODEL_NAME);
    log_warning("Serial_Number: \"%s\", Password: \"%s\", User_ID: [%lu]\n", g_product_Id, g_password, g_user_ID);
    log_warning("Version_String: \"%s\", Common_Ver: [%d], Firmware_Ver: [%d], Hardware_Ver: [%d]\n", VER_STRING, COMMON_VER, FIRM_VER, HARD_VER);

    wifi_config_t getDataCfgWifi;
    esp_wifi_get_config(WIFI_IF_STA, &getDataCfgWifi);
    log_warning("Info Wifi:\n\r Wifi_Name: \"%s\", Wifi_Password: \"%s\"\n", getDataCfgWifi.sta.ssid, getDataCfgWifi.sta.password);

    nvs_stats_t getNvsStatus;
    nvs_get_stats(NULL, &getNvsStatus);
    log_warning("Info Partition \"nvs\":\n\r Used_Entries = (%d), Free_Entries = (%d), All_Entries = (%d), Amount_Name_Space = (%d)\n", getNvsStatus.used_entries, getNvsStatus.free_entries, getNvsStatus.total_entries, getNvsStatus.namespace_count);
}

static void printDataSwitch()
{
    printResetReason();
    printCommonMode();
    printCommonInfo();
}

/*******************************************************************************
 * Application Sub Functions 
 ******************************************************************************/
static void app_processLedIndication()
{
    // Led Indication
    // IR and Voice features removed
    // if (isLearningIr || irSending) // led IR được set mức ưu tiên cao nhất
    // {
    //     // led được xử lý trong app_irFuntion
    // }
    // else if (startLedVoice) // led voice được set mức ưu tiên thứ 2
    if (false) // IR/Voice removed - placeholder
    {
        Out_ledVoiceFade();
    }
    else if (isHardReset) // led hard-reset được set mức ưu tiên thứ 3
    {
        Out_ledHardReset();
    }
    else if (info_repeater.checkFactoryDefault) // led factory được set mức ưu tiên thứ 4
    {
        Out_ledAddUser();
    }
    else if (isWifiCofg) // led cấu hình wifi được set mức ưu tiên thứ 5
    {
        Out_ledWaitConnect();
    }
    else if (info_active.checkBleMesh) // led status ble mesh được set mức ưu tiên thứ 6
    {
        if (BLE_Mesh_checkNodeProvisioned() == true)
        {
            if (s_proxy_conect_direct)
            {
                Out_setLedColor(COLOR_CYAN);
            }
            else
            {
                if (info_provision.state_gateway == NODE_GATEWAY) 
                {
                    if (g_isMqttConnected) Out_setLedColor(COLOR_GREEN);
                    else Out_ledBleMeshGatewayDisconnect();
                }
                else if (info_provision.state_gateway == NODE_SUB_GATEWAY) 
                {
                    if (g_isMqttConnected) Out_setLedColor(COLOR_YELLOW);
                    else Out_ledBleMeshSubGateDisconnect();
                }
                else if (info_provision.state_gateway == NODE_NORMAL) 
                {
                    Out_setLedColor(COLOR_NONE);
                }
                else 
                {
                    Out_ledBleMeshProvisionFail();
                }
            }
        }
        else
        {
            Out_ledBleMeshProvisionFail();
        }
    }
    else
    {
        Out_setLedColor((g_isMqttConnected == true) ? COLOR_NONE : COLOR_RED);
    }
}

/*******************************************************************************
 * App Task Sub Common
 ******************************************************************************/
static void app_taskSubCommon(void *arg_sub)
{
    bool cronjobIsStarted = false;
    uint8_t countTime_1 = 0;

    // IR feature disabled to save memory and resources
    // irRemoteLib_registerFuncHardwareIrSend(IRSender_sendRaw);
    // irRemoteLib_initFuncReceive();

    while (1)
    {
        // IR processing disabled - skip all IR state handling
        /*
        switch (irState)
        {
            case STATE_IR_NONE:
            {
                irState = STATE_IR_TX;
                // printf("Change To IR TX\n");
                vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);
                break;
            }
            case STATE_IR_RX:
            {
                size_t rx_size = 0;
                rmt_item32_t* item = (rmt_item32_t*) xRingbufferReceive(rb, &rx_size, TIME_TASK_DELAY/portTICK_PERIOD_MS);
                raw_pul_t raw_test = {NULL, 0};

                if (item) 
                {
                    printf("RMT RX: size %d\n", rx_size/2);
                    if (rx_size/2 <= 10)
                    {
                        printf("Ignore For Noise\n");
                        vRingbufferReturnItem(rb, (void*) item);
                        break;
                    }
                    raw_test.len = 0;    
                    raw_test.buf = (uint16_t*)malloc(sizeof(uint16_t)*MAX_PULSE_U16_LEN_BUFFER); 
                    if (raw_test.buf == NULL)    
                    {
                        log_error("Pulse IR Malloc Fail");
                        vRingbufferReturnItem(rb, (void*) item);
                        break;
                    }

                    for (int i = 0; i< rx_size/4; i++)
                    {
                        uint16_t mark_us = 0, space_us = 0;
                        mark_us = (uint32_t)(item[i].duration0) * 10 / RMT_TICK_10_US;
                        space_us = (uint32_t)(item[i].duration1) * 10 / RMT_TICK_10_US;

                        if (isLearningIr)
                        {
                            printf("Item %4d: +%5d, -%5d\n", i, mark_us, space_us);
                        }
                        if (rx_size/2 > MAX_PULSE_U16_LEN_BUFFER)
                        {
                            continue;
                        }
                        raw_test.buf[raw_test.len] = mark_us;
                        raw_test.buf[raw_test.len +1] = space_us;
                        raw_test.len += 2; 
                    }

                    vRingbufferReturnItem(rb, (void*) item);
                    if (raw_test.len > 10)
                    {
                        irDecodeData_t decode = irRemoteLib_decodeTest((uint16_t*)raw_test.buf, raw_test.len);

                        if (isLearningIr)
                        {
                            if (isLearningIr) 
                            {
                                remoteControl_logReturnLearn(decode);
                                remoteControl_learnReturnCode((uint16_t*)raw_test.buf, raw_test.len);
                                remoteControl_updateMode(false);
                            }
                            isLearningIr = false;
                        }
                        free(raw_test.buf);
                        raw_test.len = 0;
                        break;
                    }
                    free(raw_test.buf);
                    raw_test.len = 0;               
                } 
                else 
                {
                    if (isLearningIr)
                    {
                        timeoutCnt++;
                        if (timeoutCnt%2) Out_setLedColor(COLOR_PINK);
                        else Out_setLedColor(COLOR_NONE);
                        printf("%d\n",100-timeoutCnt);
                    }
                    else 
                    {
                        if (timeoutCnt > 0)
                        {
                            Out_setLedColor(COLOR_NONE);
                        }
                        timeoutCnt = 0;
                    }

                    if ((isLearningIr) && (timeoutCnt >= 100)) 
                    {
                        if (isLearningIr)
                        {
                            remoteControl_learnReturnCode(NULL, 0);
                            remoteControl_updateMode(false);
                            isLearningIr = false;
                        }
                        timeoutCnt = 0;
                        if (raw_test.buf != NULL)
                        {
                            free(raw_test.buf);
                            raw_test.len = 0;
                        }
                        break;
                    }
                }
                if (irRecording && !isLearningIr)
                {
                    rmt_stopTxOrRx(false);
                    irState = STATE_IR_TX;
                    printf("Change To IR TX\n");
                    irRecording = false;
                    needStopSendToRecord = false;
                }
                break;
            }
            case STATE_IR_TX:
            {
                if (irSending)
                {
                    for(uint8_t i = 0; i < 4; i++)
                    {
                        Out_setLedColor(COLOR_PINK);
                        vTaskDelay(30/portTICK_PERIOD_MS);
                        Out_setLedColor(COLOR_NONE);
                        vTaskDelay(30/portTICK_PERIOD_MS);
                    }
                    irSending = false;
                }
                if (isLearningIr)
                {
                    if (!needStopSendToRecord)
                    {
                        rmt_stopTxOrRx(true);
                        vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);
                        IRrecord_start();
                        needStopSendToRecord = true;
                    }

                    if (rmt_get_ringbuf_handle(RMT_RX_CHANNEL, &rb) == ESP_OK)
                    {
                        printf("Change To IR RX\n");
                        irState = STATE_IR_RX;
                        rmt_rx_start(RMT_RX_CHANNEL, 1);
                        irRecording = true;
                        irSending = false;
                    }
                }
                vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);
                break;
            }
            default:
                break;
        }
        */

        // khi có mạng sẽ cập nhật thời gian online,start cron job
        if (countTime_1++ >= 5)
        {
            countTime_1 = 0;
            time(&time_now);
            localtime_r(&time_now, &timeLocal);
            if (checkRealTimeLocal())
            {
                if (cronjobIsStarted == false)
                {
                    myScheduleStart();
                    cronjobIsStarted = true;
                }
            }
        }

        // IR command timeout handling disabled - IR feature not used
        /*
        // sau khi lệnh IR được bắt đầu,sau 2s nếu lệnh không đc thực hiện sẽ cho lệnh tiếp theo bắt đầu
        if (checkStateIrSendCmd) 
        {
            if (timeOutIrSendCmd == 0) timeOutIrSendCmd = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeOutIrSendCmd) > TIME_OUT_IR_SEND)
            {
                checkStateIrSendCmd = false;
                timeOutIrSendCmd = 0;
            }
        }
        */
        
        // Add delay to prevent task from consuming too much CPU
        vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);

        app_processLedIndication(); // Hàm xử lý Led chỉ thị
    }
}

/*******************************************************************************
 * Application Main Functions 
 ******************************************************************************/
static void app_processBleMesh()
{
    // khi bắt đầu quá trình hòa mạng mesh,quá thời gian time out sẽ reset lại toàn bộ quá trình
    if (progress_provisioning == true)
    {
        if (timeProgressProvisioning == 0) timeProgressProvisioning = xTaskGetTickCount();
        if ((xTaskGetTickCount() - timeProgressProvisioning) > TIME_OUT_PROGRESS_PROVISIONING)
        {
            progress_provisioning = false;
            log_error("Time out progress provisioning ble mesh");
            BLE_Mesh_resetProgressProvisioning();
        }
    }

    // khi connect multi sau thời gian time out sẽ unlock connect multi
    if (info_active.checkBleMesh && lock_connect_multi)
    {
        if (timeUnlockConnectMulti == 0) timeUnlockConnectMulti = xTaskGetTickCount();
        if ((xTaskGetTickCount() - timeUnlockConnectMulti) > TIME_UNLOCK_CONNECT_MULTI)
        {
            lock_connect_multi = false;
            timeUnlockConnectMulti = 0;
        }
    }

    // khi chạy các mode đặc biệt sẽ không chạy ble mesh
    // Voice feature removed - removed active_voice check
    if (info_active.checkBleMesh && !info_repeater.check_wifiRepeater) // && !active_voice.is_active)
    {
        // gửi trạng thái mobile connect
        if ((s_proxy_conect_direct == true) && (count_proxy == 0)) 
        {
            BLE_Mesh_notificationStatusProxy(1);
            count_proxy = 1;
        }
        else if ((s_proxy_conect_direct == false) && (count_proxy == 1))
        {
            BLE_Mesh_notificationStatusProxy(0);
            count_proxy = 0;
        }

        // khi mobile join mesh,quá time out sẽ ngắt trạng thái
        if (s_mobile_join_mesh == true) 
        {
            if (timeOutMobileJoinMesh == 0) timeOutMobileJoinMesh = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeOutMobileJoinMesh) > TIME_OUT_MOBILE_JOIN_MESH)
            {
                s_mobile_join_mesh = false;
                timeOutMobileJoinMesh = 0;
            }
        }

        // chương trình xử lý các tác vụ của node
        switch (info_provision.state_gateway)
        {
            case NODE_GATEWAY:
                // Tắt chu kỳ Gateway gửi check alive tới Node. Vẫn giữ report list node qua MQTT.
                if (gateway_node.state_connect == true)
                {
                    if (timeReportListNode == 0) timeReportListNode = xTaskGetTickCount();
                    if ((xTaskGetTickCount() - timeReportListNode) > TIME_REPORT_LIST_NODE)
                    {
                        BLE_Mesh_reportListNode();
                        timeReportListNode = xTaskGetTickCount();
                    }

                    // loại node im lặng quá 30 phút và report ngay
                    BLE_Mesh_removeStaleNodes(TIME_REMOVE_STALE_NODE);
                }
                else
                {
                    timeReportListNode = 0;
                }
                break;
            case NODE_SUB_GATEWAY:
                // Bỏ cơ chế Sub-Gateway đánh dấu offline dựa vào TIME_CHECK_GATEWAY_ALIVE vì Gateway không còn ping.
                timeCheckGatewayAlive = 0;

                // Sub-Gateway: gửi alive chủ động qua Mesh
                if (BLE_Mesh_checkNodeProvisioned() && info_active.checkBleMesh)
                {
                    if (intervalSendAliveMesh == 0)
                    {
                        uint32_t base = 7 * 60 * 1000; // 7 phút
                        uint32_t minv = base / 2;      // 50%
                        uint32_t span = base;          // ±50%
                        intervalSendAliveMesh = minv + (esp_random() % span); // [50%..150%]
                    }

                    if (timeSendAliveMesh == 0 || (xTaskGetTickCount() - timeSendAliveMesh) > intervalSendAliveMesh)
                    {
                        uint8_t data_temp[3] = {TID_UP_CHECK_ALIVE, info_provision.state_gateway, g_isMqttConnected};
                        uint16_t dst = (info_provision.adr_gateway != 0) ? info_provision.adr_gateway : ALL_TO_NODE;
                        
                        log_info("=============>ALIVE Mesh (SubGW) -> dst:0x%04X, role:%d, mqtt:%d, interval:%lums", dst, info_provision.state_gateway, g_isMqttConnected, intervalSendAliveMesh);
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), dst, 0);
                        timeSendAliveMesh = xTaskGetTickCount();

                        // tạo jitter mới cho chu kỳ kế tiếp
                        uint32_t base = 7 * 60 * 1000;
                        uint32_t minv = base / 2;
                        uint32_t span = base;
                        intervalSendAliveMesh = minv + (esp_random() % span);
                    }
                }
                break;
            case NODE_NORMAL:
                if (bleMesh_wifiWakeUp == true)
                {
                    // gửi trạng thái wifi wake up
                    // log_warning("=============>gửi trạng thái wifi wake up");
                    if (needSendStatusWifiWakeUp && g_isMqttConnected)
                    {
                        needSendStatusWifiWakeUp = false;
                        BLE_Mesh_reportStateWakeUp(1, info_provision.element[0]);
                    }
                    // khi wifi wake up để OTA và trạng thái xác nhận từ server chưa kết thúc thì không check điều kiện offline
                    if ((otaPhase == PHASE_OTA_NONE) && (confirmEndOta_t.state == false))
                    {
                        if (normal_node.state_connect == true)
                        {
                            if (timeCheckWifiWakeUp == 0) timeCheckWifiWakeUp = xTaskGetTickCount();
                            if ((xTaskGetTickCount() - timeCheckWifiWakeUp) > TIME_WIFI_WAKE_UP) 
                            {
                                bleMesh_wifiWakeUp = false;
                                timeCheckWifiWakeUp = 0;
                                BLE_Mesh_checkConditionStopWifi();
                                needSendStatusWifiWakeUp = true;
                            }
                        }
                    }
                }
                else if (checkUpdateInfoNormalNode && checkRealTimeLocal())
                {
                    // gửi trạng thái update info normal node
                    // log_warning("=============>gửi trạng thái update info normal node");
                    // khi wifi wake up để OTA và trạng thái xác nhận từ server chưa kết thúc thì không check điều kiện offline
                    if ((otaPhase == PHASE_OTA_NONE) && (confirmEndOta_t.state == false))
                    {
                        if (normal_node.state_connect == true)
                        {
                            if (timeUpdateInfoNormalNode == 0) timeUpdateInfoNormalNode = xTaskGetTickCount();
                            
                            if ((xTaskGetTickCount() - timeUpdateInfoNormalNode) > TIME_UPDATE_INFO_NORMAL_NODE) 
                            {
                                checkUpdateInfoNormalNode = false;
                                BLE_Mesh_checkConditionStopWifi();
                            }
                        }
                    }
                }

                // Bỏ cơ chế Node đánh dấu offline dựa vào TIME_CHECK_GATEWAY_ALIVE vì Gateway không còn ping.
                timeCheckGatewayAlive = 0;

                // Node: gửi alive chủ động qua Mesh
                if (BLE_Mesh_checkNodeProvisioned() && info_active.checkBleMesh)
                {
                    if (intervalSendAliveMesh == 0)
                    {
                        uint32_t base = 7 * 60 * 1000; // 7 phút
                        uint32_t minv = base / 2;      // 50%
                        uint32_t span = base;          // ±50%
                        intervalSendAliveMesh = minv + (esp_random() % span); // [50%..150%]
                    }

                    if (timeSendAliveMesh == 0 || (xTaskGetTickCount() - timeSendAliveMesh) > intervalSendAliveMesh)
                    {
                        uint8_t data_temp[3] = {TID_UP_CHECK_ALIVE, info_provision.state_gateway, g_isMqttConnected};
                        uint16_t dst = (info_provision.adr_gateway != 0) ? info_provision.adr_gateway : ALL_TO_NODE;
                        
                        log_info("=============>ALIVE Mesh (Node) -> dst:0x%04X, role:%d, mqtt:%d, interval:%lums", dst, info_provision.state_gateway, g_isMqttConnected, intervalSendAliveMesh);
                        
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), dst, 0);
                        timeSendAliveMesh = xTaskGetTickCount();

                        // khi wifi wake up để OTA và trạng thái xác nhận từ server chưa kết thúc thì không check điều kiện offline
                        if ((otaPhase == PHASE_OTA_NONE) && (confirmEndOta_t.state == false))
                        {
                            BLE_Mesh_checkConditionStopWifi();
                        }

                        // tạo jitter mới cho chu kỳ kế tiếp
                        uint32_t base = 7 * 60 * 1000;
                        uint32_t minv = base / 2;
                        uint32_t span = base;
                        intervalSendAliveMesh = minv + (esp_random() % span);
                    }
                }
                break;
            default:
                break;
        }
    }
}

/*******************************************************************************
 * App Task Main Common
 ******************************************************************************/
static void app_taskMainCommon(void *arg_main)
{
    bool retryConnectWhenHaveNewWifi = false;
    bool needUpdateDataActived = true;
    bool needCheckChangeWifiBuffer = true;
    bool needCheckStateEndOta = true;
    bool needCheckHardResetBuffer = true;
    uint32_t timeOutConfigWifi_2min = 0;
    uint32_t timeOutConfigWifi_20s = 0;
    uint32_t timeWifiDisconnected = 0;
    uint32_t timeCountRetryConnect = 0;
    uint32_t timeCountWaitConnect = 0;
    uint32_t timeCountHardReset = 0;
    uint32_t timeApConnectWifiRepeater = 0;

    while (1)
    {
        { /* Khối lệnh xử lý hard reset */
            // khi hard reset,nếu time out sẽ reset lại mạch
            if (isHardReset)
            {
                if (timeCountHardReset == 0) timeCountHardReset = xTaskGetTickCount();
                if ((xTaskGetTickCount() - timeCountHardReset) > TIME_OUT_HARD_RESET)
                {
                    log_error("Timeout Hard Reset, Restart Switch...\n");
                    if (info_active.bleMesh_bufHardReset) 
                    {
                        BLE_Mesh_reportStatusHardReset(1);
                        BLE_Mesh_disableBufferHardReset();
                    }
                    // Voice feature removed
                    // else if (active_voice.bufHardReset) 
                    // {
                    //     voiceAuto_disableBufferHardReset();
                    // }
                    ESP_resetChip();
                }
            }
            // bộ đệm khi chuyển từ ble mesh về ble để cấu hình hard reset
            // Voice feature removed - removed active_voice checks
            if (needCheckHardResetBuffer && (!info_active.checkBleMesh && info_active.bleMesh_bufHardReset)) // || (!active_voice.is_active && active_voice.bufHardReset))
            {
                if (GatewayConfig_takeSemaphoreHardReset(TAG)) 
                {
                    needCheckHardResetBuffer = false;
                    GatewayConfig_hardResetInit();
                }
            }
        }

        { /* Khối lệnh xử lý config wifi */
            // khi hard reset = true & wifi repeater = true & ble mesh = true & active voice = true -> không chạy config wifi
            // Voice feature removed - removed active_voice check
            // Cho phép xử lý WiFi config trong chế độ hard reset để mobile có thể onboard
            if ((isWifiCofg || info_repeater.checkFactoryDefault || isHardReset) &&            \
                (!info_repeater.check_wifiRepeater && !info_active.checkBleMesh)) // && !active_voice.is_active))
            {
                // sau khi nhận được new wifi cho phép retry connect liên tục để kết nối tới server cho tới khi time out
                if (retryConnectWhenHaveNewWifi && check_userId) // check User ID,nếu false thì không cần retry connect
                {
                    if (timeCountRetryConnect == 0) timeCountRetryConnect = xTaskGetTickCount();
                    if ((xTaskGetTickCount() - timeCountRetryConnect) > WIFI_RECONNECT_NEW_WIFI)
                    {
                        if (!state_bleWifi) Wifi_retryToConnect(); // khi có kết nối thì không cần retry connect
                        timeCountRetryConnect = xTaskGetTickCount();
                    }
                }
                // khi time out = 0,cho phép chạy scan wifi (cho phép trong chế độ hard reset)
                if (timeOutConfigWifi_2min == 0)
                {
                    Wifi_startConfigMode();
                    g_newInfoWifiPass = false;
                    timeOutConfigWifi_2min = xTaskGetTickCount();
                }
                // khi có list wifi,phát BLE truy cập cả 2 profiles A,B (cho phép trong chế độ hard reset)
                if (g_haveWifiList)
                {
                    BLE_startConfigMode();
                    g_haveWifiList = false;
                }
                // khi có new wifi call back wifi start connect (cho phép trong chế độ hard reset)
                if (g_haveNewSsid)
                {
                    g_haveNewSsid = false;
                    GatewayConfig_haveWifiFromBLE(g_new_ssid, g_new_pwd);
                    Wifi_saveConfigWifiRepeater();
                    retryConnectWhenHaveNewWifi = true;
                }
                // kiểm tra xem mobile có gửi thông tin ssid,password hay không (cho phép trong chế độ hard reset)
                if (getInfoWifiMobileToEsp) 
                {
                    if (timeOutConfigWifi_20s == 0) timeOutConfigWifi_20s = xTaskGetTickCount();
                    if ((xTaskGetTickCount() - timeOutConfigWifi_20s) > TIME_OUT_GET_DATA_WIFI) 
                    {
                        log_error("Timeout Config Wifi 25s, Restart...\n");
                        Wifi_setStateDefault();
                        if (info_repeater.checkFactoryDefault) 
                        {
                            Flash_deleteAllConfigRepeater();
                        }
                        else
                        {
                            isWifiCofg = true;
                            Flash_saveConfigWifi();
                        }
                        Out_ledFailConnect();
                        ESP_resetChip();
                    }
                }
                else if (!info_repeater.checkFactoryDefault)
                {
                    if((xTaskGetTickCount() - timeOutConfigWifi_2min) > TIME_OUT_CONFIG_WIFI)
                    {
                        log_error("Timeout Config Wifi 2min, Restart...\n");
                        isWifiCofg = false;
                        Flash_saveConfigWifi();
                        // kết thúc bộ đệm khi cấu hình wifi thất bại
                        if (info_repeater.changeWifi_Buffer)
                        {
                            log_warning("Return Wifi Repeater\n");
                            Wifi_disableWifiBuffer();
                        }
                        else if (info_active.bleMesh_bufConfigWifi)
                        {
                            log_warning("Return Ble Mesh\n");
                            BLE_Mesh_disableBufferConfigWifi();
                        }
                        // Voice feature removed
                        // else if (active_voice.bufConfigWifi)
                        // {
                        //     log_warning("Return Active Voice\n");
                        //     voiceAuto_disableBufferConfigWifi();
                        // }
                        ESP_resetChip();
                    }
                }
            }
            // biến bộ đệm khi chuyển mode để cấu hình wifi
            // Voice feature removed - removed active_voice checks
            if ((needCheckChangeWifiBuffer && !endProcessBuffer) &&                             \
                ((!info_repeater.check_wifiRepeater && info_repeater.changeWifi_Buffer) ||      \
                (!info_active.checkBleMesh && info_active.bleMesh_bufConfigWifi))) // || (!active_voice.is_active && active_voice.bufConfigWifi)))
            {
                if (GatewayConfig_takeSemaphoreConfigWifi(TAG)) 
                {
                    needCheckChangeWifiBuffer = false;
                    GatewayConfig_configWifiInit();
                }
            }
            // kết thúc bộ đệm khi cấu hình wifi thành công
            if (endProcessBuffer) 
            {
                endProcessBuffer = false;
                if (info_repeater.changeWifi_Buffer)
                {
                    log_warning("Return Wifi Repeater\n");
                    Wifi_disableWifiBuffer();
                }
                else if (info_active.bleMesh_bufConfigWifi)
                {
                    log_warning("Return Ble Mesh\n");
                    BLE_Mesh_disableBufferConfigWifi();
                }
                // Voice feature removed
                // else if (active_voice.bufConfigWifi)
                // {
                //     log_warning("Return Active Voice\n");
                //     voiceAuto_disableBufferConfigWifi();
                // }
                ESP_resetChip();
            }
        }

        { /* Khối lệnh xử lý các tính năng phụ */
            // thiết bị reconnect vào router khi router bị treo or full IP
            if (time_waitConnect) 
            {
                if (timeCountWaitConnect == 0) timeCountWaitConnect = xTaskGetTickCount();
                if ((xTaskGetTickCount() - timeCountWaitConnect) > WIFI_RECONNECT_INTERVAL)
                {
                    log_error("Timeout Wifi Wait Connect...");
                    Wifi_reConnect();
                    log_warning("Reconnect...");
                    timeCountWaitConnect = 0;
                }
            }
            // kiểm tra trạng thái wifi
            if (getWifiState() != Wifi_State_Got_IP)
            {
                // thời điểm mất kết nối
                if (timeWifiDisconnected == 0)
                {
                    timeWifiDisconnected = xTaskGetTickCount();
                }
                else if (!isWifiCofg && !info_repeater.checkFactoryDefault)
                {
                    // sau 1 khoảng thời gian, reconnect wifi
                    if (((xTaskGetTickCount() - timeWifiDisconnected) > WIFI_RECONNECT_INTERVAL) && (gateway_node.state_connect == true))
                    {
                        esp_wifi_connect();
                        timeWifiDisconnected = xTaskGetTickCount();
                    }
                }
            }       
            else
            {
                timeWifiDisconnected = 0;
            }

            // khi ở mode factory, sau khi thêm thiết bị thành công, công tắc set trạng thái công tắc mặc định
            if (info_repeater.checkFactoryDefault && !info_repeater.checkStateWifiDefault)
            {
                log_warning("Set Mode Switch Default");
                Wifi_setModeSwitchDefault();
            }

            // khi ở mode wifi repeater nếu sau 1h không có thiết bị kết nối vào,mạch sẽ tự động tắt wifi repeater
            if (info_repeater.check_wifiRepeater)
            {
                if (connect_count == 0 && stateSmartRepeater)
                {
                    if (timeApConnectWifiRepeater == 0) timeApConnectWifiRepeater = xTaskGetTickCount();
                    if ((xTaskGetTickCount() - timeApConnectWifiRepeater) > TIME_OUT_WIFI_REPEATER_CONNECT)
                    {
                        Wifi_activeSmartRepeater();
                    }
                }
                else 
                {
                    timeApConnectWifiRepeater = 0;
                }
            }
        }

        { /* Khối lệnh update thông tin cho server */
            if (g_isMqttConnected == true)
            {
                // gửi thông tin firmware lên server bằng mqtt
                if (needSendFirmVerMqtt)
                {
                    MQTT_PublishVersion(HARD_VER, COMMON_VER, FIRM_VER, ra_mcu_firm, msp_mcu_firm);
                    MQTT_PublishInfoModel(1, MODEL_VER_NUMBER);
                    needSendFirmVerMqtt = false;
                }
                // sau khi kích hoạt,khi công tắc online sẽ gửi thông tin đã active lên server
                if (needUpdateDataActived && begin_active_device && !end_active_device)
                {
                    updateInfoActiveDevice();
                    needUpdateDataActived = false;
                }
                // sau khi OTA cho esp kết thúc,chạy hàm kiểm tra xem update thành công hay thất bại
                if (needCheckVersionEspOta && checkStateOtaEsp)
                {
                    checkUpdateVerFwEsp();
                    needCheckVersionEspOta = false;
                }
                // khi OTA xong,sẽ gửi trạng thái kết thúc cho server,nếu nhận đc phản hồi sẽ kết thúc bản tin
                if (needCheckStateEndOta && confirmEndOta_t.state)
                {
                    checkEndOtaFromServer();
                    needCheckStateEndOta = false;
                }
                // mỗi khi mạch online sẽ gửi update lại toàn bộ cài đặt local
                if (needUpdateAllSettingLocal)
                {
                    // update thông tin wifi
                    Wifi_updateInfoWifi();
                    Wifi_updateStateWifiRepeater();
                    // update lại schedule
                    myCronJob_reportAllJob();
                    // IR and Voice features removed
                    // update IR local setting
                    // remoteControl_reportAllSettingIrLocal();
                    // update voice local setting
                    // voiceAuto_reportAllSetting();   
                    needUpdateAllSettingLocal = false;
                }
            }
        }

        app_processBleMesh(); // Hàm xử lý BLE Mesh
        vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);
    }
}

/*******************************************************************************
 * Application Initialize
 ******************************************************************************/
static void Application_Initialize()
{
    if (!begin_active_device || !end_active_device) timerActiveDeviceStart();
    // khi chạy mode wifi repeater thì không chạy BLE và BLE Mesh
    if (info_repeater.check_wifiRepeater) 
    {
        Wifi_repeaterStart();
    }
    else 
    {
        // Voice feature removed
        // if (active_voice.is_active) 
        // {
        //     if (info_active.checkBleMesh) BLE_Mesh_releaseBleMesh();
        //     else BLE_releaseBle();
        // }
        // else
        if (true) // Voice removed - always enter this branch 
        {
            if (info_active.checkBleMesh) BLE_Mesh_startControlMode();
            else BLE_startControlMode();
        }
        Wifi_start();
    }
    printDataSwitch();
    xTaskCreatePinnedToCore(app_taskMainCommon, "app_taskMainCommon", 6144, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
    xTaskCreatePinnedToCore(app_taskSubCommon, "app_taskSubCommon", 3072, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
}

/*******************************************************************************
 * Extern "C" app_main()
 ******************************************************************************/
extern "C" {
    void app_main();
}

/*******************************************************************************
 * Main App
 ******************************************************************************/
void app_main()
{
    Flash_Initialize();
    GPIO_Initialize();
    Uart_Touch_Initialize();
    // IR and Voice features removed
    // Uart_Voice_Initialize();
    // Voice_Initialize();
    Gateway_Initialize();
    if (info_repeater.check_wifiRepeater) Wifi_Repeater_Initialize();
    else Wifi_Initialize();
    MQTT_Initialize();
    Date_Time_Initialize();
    Schedule_Initialize(); 
    Application_Initialize();


#ifdef AUTO_HARD_RESET_ON_BOOT
    // Auto hard reset on boot for testing
    log_warning("===== AUTO HARD RESET ON BOOT ENABLED (TESTING MODE) =====");
    log_warning("Waiting %d seconds before auto hard reset (time to onboard)...", AUTO_HARD_RESET_DELAY_SEC);
    
    // Wait with periodic checks every 5 seconds
    for (uint8_t i = 0; i < AUTO_HARD_RESET_DELAY_SEC; i += 5)
    {
        vTaskDelay(5000/portTICK_PERIOD_MS);
        
        // // Check if device is now in onboarding/provisioning state
        if (isWifiCofg || info_repeater.checkFactoryDefault || progress_provisioning || 
            info_repeater.check_wifiRepeater || s_proxy_conect_direct || s_mobile_join_mesh)
        {
            log_warning("Device entered onboarding/busy state - ABORT auto hard reset");
            goto skip_auto_reset;
        }
        
        if ((AUTO_HARD_RESET_DELAY_SEC - i - 5) > 0)
        {
            log_info("Auto hard reset in %d seconds...", AUTO_HARD_RESET_DELAY_SEC - i - 5);
        }
    }
    
    // Final check before hard reset
    if (isWifiCofg || info_repeater.checkFactoryDefault || progress_provisioning || 
        info_repeater.check_wifiRepeater || s_proxy_conect_direct || s_mobile_join_mesh)
    {
        log_warning("Device is in onboarding/busy state - SKIP auto hard reset");
    }
    else
    {
        log_warning("Initiating auto hard reset NOW...");
        GatewayConfig_hardResetInit();
        log_warning("Hard reset initiated automatically");
    }
    
skip_auto_reset:

#endif

    while (1)
    {
        // Print data RAM
        log_info("Timestamp: %lld, Free heap default: %d bytes", time_now, heap_caps_get_free_size(INFO_RAM_DEFAULT));

        // Print time local
        log_info("Time local: \"day of week: %d\" \"%s%02d-%02d-%02d %02d:%02d:%02d\"", timeLocal.tm_wday+1, 
        timeLocal.tm_year >= 100 ? "20" : "19", 
        timeLocal.tm_year >= 100 ?  timeLocal.tm_year - 100 : timeLocal.tm_year, 
        timeLocal.tm_mon+1, timeLocal.tm_mday,
        timeLocal.tm_hour, timeLocal.tm_min, timeLocal.tm_sec);

        // In thông tin địa chỉ trong mạng mesh khi khởi động
        static bool s_printed_mesh_info = false;
        if (!s_printed_mesh_info && info_active.checkBleMesh)
        {
            log_warning("=============Thông tin địa chỉ trong mạng mesh=============");
            log_warning("Net Key: %s", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none");
            log_warning("App Key: %s", strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none");
            log_warning("Element Address: %u", info_provision.element[0]);
            log_warning("Gateway Address: %u", info_provision.adr_gateway);
            log_warning("Node Role: %s", 
                (info_provision.state_gateway == NODE_GATEWAY) ? "GATEWAY" :
                (info_provision.state_gateway == NODE_SUB_GATEWAY) ? "SUB_GATEWAY" :
                (info_provision.state_gateway == NODE_NORMAL) ? "NORMAL" : "UNKNOWN");
            s_printed_mesh_info = true;
        }

        // Gateway gửi danh sách node từ flash lên server khi khởi động (chỉ 1 lần)
        static bool s_sent_flash_listnode = false;
        if (!s_sent_flash_listnode && info_active.checkBleMesh && (info_provision.state_gateway == NODE_GATEWAY) && 
            gateway_node.state_connect && g_isMqttConnected && gateway_node_old.total_node > 0)
        {
            log_warning("Gateway gửi danh sách node từ flash lên server (total: %d)", gateway_node_old.total_node);
            BLE_Mesh_reportListNodeOld();  // Gửi danh sách từ flash (gateway_node_old)
            s_sent_flash_listnode = true;
        }

        // Gateway định kỳ print danh sách list node mỗi 5 phút
        if (info_active.checkBleMesh && (info_provision.state_gateway == NODE_GATEWAY))
        {
            static uint32_t last_print_listnode_time = 0;
            if (esp_timer_get_time() / 1000 - last_print_listnode_time > 300000) // 5 phút
            {
                BLE_Mesh_printListNode();
                last_print_listnode_time = esp_timer_get_time() / 1000;
            }
        }

        log_info("Free heap internal: [total - %d] [free - %d] [min free - %d]", heap_caps_get_total_size(INFO_RAM_INTERNAL), 
                                                                                heap_caps_get_free_size(INFO_RAM_INTERNAL), 
                                                                                heap_caps_get_minimum_free_size(INFO_RAM_INTERNAL));

        log_info("Free heap external: [total - %d] [free - %d] [min free - %d]", heap_caps_get_total_size(INFO_RAM_EXTERNAL), 
                                                                                heap_caps_get_free_size(INFO_RAM_EXTERNAL), 
                                                                                heap_caps_get_minimum_free_size(INFO_RAM_EXTERNAL));

        vTaskDelay(60000/portTICK_PERIOD_MS);
        printf("\r\n");
    }

    return;
}

/*******************************************************************************
 * End Code
 ******************************************************************************/