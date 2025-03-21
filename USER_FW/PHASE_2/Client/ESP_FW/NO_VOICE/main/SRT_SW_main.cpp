/**
 ******************************************************************************
 * @file    SRT_SW_main.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Gateway_config.h"
#include "nvs_flash.h"
#include "Global.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "Wifi_handler.h"
#include "HttpHandler.h"
#include "MqttHandler.h"
#include "HTG_Utility.h"
#include "OutputControl.h"
#include "BLE_handler.h"
#include "DateTime.h"
#include "esp32/rom/rtc.h"
#include "WatchDog.h"
#include "OTA_http.h"
#include "FlashHandler.h"
#include "BLD_mcu.h"
#include "UartVoice.h"
#include "BLD_mcuVoice.h"
#include "rmtDriver.h"
#include "BLE_handler.h"
#include "esp_wifi.h"
#include "IRSender.h"
#include "driver/rmt.h"
#include "remoteControl.h"
#include "IRrecord.h"
#include "myCronJob.h"
#include "voiceAuto.h"
#include "irRemoteLib.h"
#include "irDecode.h"
#include "timeCheck.h"
#include "wifi_repeater.h"
#include "SMT_Protocol.h"
#include "BLE_Mesh_handler.h"
#include "BLE_Mesh_flash.h"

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

#define TIME_TASK_IR 200
#define TIME_OUT_IR_SEND 2000
// #define TIME_OUT_CALL_SWITCH 6000
#define TIME_OUT_BLINK_LED 15000
// #define TIME_OUT_SCAN_SENSOR 10000
#define TIME_UPDATE_INFO_NORMAL_NODE 30000
#define TIME_WIFI_WAKE_UP 180000

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool isWifiCofg;
extern bool isHardReset;
extern bool needSendFirmVerMqtt; 
extern bool g_isMqttConnected;
extern bool g_newInfoWifiPass;
extern bool irRecording;
extern bool irSending;
extern bool isRmtInRx;
extern bool isLearningIr;
extern bool needStopSendToRecord;
extern bool checkStateOtaEsp;
extern bool endProcessBuffer;
extern bool checkStateIrSendCmd;
extern bool confirmBleStart;
extern bool state_bleWifi;
extern bool check_userId;
extern bool startLedVoice; // blinkLedVoice;
// extern bool confirmCallSwitch;
extern bool checkApConnect;
extern bool stateSmartRepeater;
extern bool s_bleConnectBlinkLedSwitch;
// extern bool isSensorActive;
// extern bool isAdvertisingStop;
// extern bool isScanBeaconStop;
extern bool bleMesh_wifiWakeUp;
// extern uint8_t isIrIdSetting;
extern uint8_t connect_count;
extern uint8_t otaPhase;
extern uint16_t mcuFirmVer;
extern struct tm timeLocal;
extern icon_enale_t iconEnable;
extern dataInfoWifiRepeater_t infoWifiRepeater;
extern ConfirmEndOta ConfirmEndOta_t;
extern dataTimeoutDisconnect infoTimeoutDisconnect;
extern ble_mesh_info_provision info_provision;
extern info_gateway_node gateway_node;
extern info_normal_node normal_node;
extern ble_mesh_info_active info_active;
extern ComMode_t g_comMode;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef enum 
{
    STATE_IR_NONE = 0,
    STATE_IR_RX,
    STATE_IR_TX,
    STATE_IX_MAX
} ir_state_t;

// typedef enum 
// {
//     STATE_SENSOR_IDLE = 0,
//     STATE_SENSOR_SCAN,
//     STATE_SENSOR_ACTIVE,
//     STATE_SENSOR_MAX
// } sensor_state_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool begin_active_device = false, end_active_device = false;
bool needCheckVersionEspOTA = true;
bool getInfoWifiMobileToEsp = false;
bool returnConfigWifi = false;
bool time_waitConnect = false;
bool waitScanWifiComplete = true;
bool needUpdateAllSettingLocal = true;
bool checkUpdateInfoNormalNode = true;
bool needSendStatusWifiWakeUp = true;
char g_product_Id[PRODUCT_ID_LEN] = "MCTEW020A";
char g_password[PASSWORD_LEN] = HTTP_PWD;
uint8_t g_macDevice[BD_ADDR_LEN];
uint8_t g_registerStatus = NOT_REGISTER;
uint8_t beacon_stateServer = 0; 
uint8_t timeoutCnt = 0;
uint8_t stateReportNodeAlive = 0;
// uint16_t beaconMajor_WifiState = 1000;
// uint16_t beaconMinor_DataWifiState = 0;
uint32_t g_user_ID = 0;
uint32_t timeOutIrSendCmd = 0;
uint32_t timeTurnOffBlinkLed = 0;
uint32_t timeServerDisconnected = 0;
// uint32_t timeScanSensor = 0;
// uint32_t timeSendDataSensor = 0;
uint32_t timeCheckNodeAlive = 0; 
uint32_t timeReportNodeAlive = 0; 
uint32_t timeUpdateInfoNormalNode = 0;
uint32_t timeCheckGatewayAlive = 0; 
uint32_t timeCheckWifiWakeUp = 0; 
ir_state_t irState = STATE_IR_NONE;
// sensor_state_t sensorState = STATE_SENSOR_IDLE;
RingbufHandle_t rb = NULL;
time_t time_now;

/*******************************************************************************
 * Print Data Switch
 ******************************************************************************/
void printResetReason()
{
    printf("\n\rReset reason is: [%d] \n", rtc_get_reset_reason(0));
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

void printCommonMode()
{
    if (infoWifiRepeater.check_wifiRepeater == true) {
        g_comMode = COM_MODE_WIFI_REPEATER;
        printf("\n\rMain_Mode_Name: \"COM_MODE_WIFI_REPEATER\" [%d]\n", COM_MODE_WIFI_REPEATER);
    }
    else if ((info_active.checkBleMesh == true) && (info_provision.state_gateway == true)) {
        g_comMode = COM_MODE_BLE_MESH_GATEWAY;
        printf("\n\rMain_Mode_Name: \"COM_MODE_BLE_MESH_GATEWAY\" [%d]\n", COM_MODE_BLE_MESH_GATEWAY);
    }
    else if ((info_active.checkBleMesh == true) && (info_provision.state_gateway == false)) {
        g_comMode = COM_MODE_BLE_MESH_NODE;
        printf("\n\rMain_Mode_Name: \"COM_MODE_BLE_MESH_NODE\" [%d]\n", COM_MODE_BLE_MESH_NODE);
    }
    else {
        g_comMode = COM_MODE_WIFI_BLE;
        printf("\n\rMain_Mode_Name: \"COM_MODE_WIFI_BLE\" [%d]\n", COM_MODE_WIFI_BLE);
    }
}

void printCommonInfo()
{
    printf("\n\rDevice_Name: \"%s\", Model_Number: [%d], Model_Name: \"%s\"\n", DEVICE_NAME, MODEL_VER_NUMBER, MODEL_NAME);
    printf("Serial_Number: \"%s\", Password: \"%s\", User_ID: [%d]\n", g_product_Id, g_password, g_user_ID);
    printf("Version_String: \"%s\", Common_Ver: [%d], Firmware_Ver: [%d], Hardware_Ver: [%d]\n", VER_STRING, COMMON_VER, FIRM_VER, HARD_VER);

    wifi_config_t getDataCfgWifi;
    esp_wifi_get_config(ESP_IF_WIFI_STA, &getDataCfgWifi);
    printf("\n\rInfo Wifi:\n\r Wifi_Name: \"%s\", Wifi_Password: \"%s\"\n", getDataCfgWifi.sta.ssid, getDataCfgWifi.sta.password);

    nvs_stats_t getNvsStatus;
    nvs_get_stats(NULL, &getNvsStatus);
    printf("\n\rInfo Partition \"nvs\":\n\r Used_Entries = (%d), Free_Entries = (%d), All_Entries = (%d), Amount_Name_Space = (%d)\n", getNvsStatus.used_entries, getNvsStatus.free_entries, getNvsStatus.total_entries, getNvsStatus.namespace_count);
}

void printDataSwitch()
{
    printResetReason();
    printCommonMode();
    printCommonInfo();
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void app_processIr()
{
    switch (irState)
    {
        case STATE_IR_NONE:
        {
            irState = STATE_IR_TX;
            printf("Change To IR TX\n");
            vTaskDelay(TIME_TASK_IR/portTICK_PERIOD_MS);
            break;
        }
        case STATE_IR_RX:
        {
            // Try to receive data from ringbuffer.
            // RMT driver will push all the data it receives to its ringbuffer.
            // We just need to parse the value and return the spaces of ringbuffer.
            // Ringbuffer lưu theo byte.
            size_t rx_size = 0;
            rmt_item32_t* item = (rmt_item32_t*) xRingbufferReceive(rb, &rx_size, TIME_TASK_IR/portTICK_PERIOD_MS);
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

                    if (isLearningIr /*|| isIrIdSetting*/)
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
                // After parsing the data, return spaces to ringbuffer.
                vRingbufferReturnItem(rb, (void*) item);
                if (raw_test.len > 10)
                {
                    irDecodeData_t decode = irRemoteLib_decodeTest((uint16_t*)raw_test.buf, raw_test.len);
                    // Vào học lệnh
                    if (isLearningIr /*|| isIrIdSetting*/)
                    {
                        // if(isIrIdSetting)
                        // {
                        //     irDecode_setDecode(decode,(ir_decode_id_t)(isIrIdSetting - 1));
                        //     remoteControl_idSettingLearnRequest(0); // exit
                        // }
                        if (isLearningIr) 
                        {
                            remoteControl_logReturnLearn(decode);
                            remoteControl_learnReturnCode((uint16_t*)raw_test.buf, raw_test.len);
                            remoteControl_updateMode(false);
                        }
                        isLearningIr = false;
                        // isIrIdSetting = false;
                    }
                    // else
                    // {
                    //     irDecode_checkMatchData(decode);
                    // }
                    free(raw_test.buf);
                    raw_test.len = 0;
                    break;
                }
                free(raw_test.buf);
                raw_test.len = 0;               
            } 
            else 
            {
                if (isLearningIr /*|| isIrIdSetting*/)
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

                if ((isLearningIr /*|| isIrIdSetting*/) && (timeoutCnt >= 100)) 
                {
                    if (isLearningIr)
                    {
                        remoteControl_learnReturnCode(NULL, 0);
                        remoteControl_updateMode(false);
                        isLearningIr = false;
                    }
                    // if(isIrIdSetting)
                    // {
                    //     remoteControl_idSettingLearnRequest(0); //exit
                    //     isIrIdSetting = false;
                    // }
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
                    vTaskDelay(TIME_TASK_IR/portTICK_PERIOD_MS);
                    IRrecord_start();
                    needStopSendToRecord = true;
                }
                // Get RMT RX ringbuffer
                // RB trỏ đến ringbuf đã tạo ở rmt_driver_install
                if (rmt_get_ringbuf_handle(RMT_RX_CHANNEL, &rb) == ESP_OK)
                {
                    printf("Change To IR RX\n");
                    irState = STATE_IR_RX;
                    rmt_rx_start(RMT_RX_CHANNEL, 1);
                    irRecording = true;
                    irSending = false;
                }
            }
            vTaskDelay(TIME_TASK_IR/portTICK_PERIOD_MS);
            break;
        }
        default:
            break;
    }
}

// void app_processSensor()
// {
//     switch (sensorState)
//     {
//         case STATE_SENSOR_IDLE:
//             if (isSensorActive == true)
//             {
//                 if (isAdvertisingStop && isScanBeaconStop)
//                 {
//                     BLE_scanBeaconStart();
//                     printf("Change To Sensor Scan\n");
//                     sensorState = STATE_SENSOR_SCAN;
//                 }
//             }
//             break;
//         case STATE_SENSOR_SCAN:
//             if (timeScanSensor == 0) timeScanSensor = xTaskGetTickCount();
//             if ((xTaskGetTickCount() - timeScanSensor) > TIME_OUT_SCAN_SENSOR)
//             {
//                 BLE_sendInfoSensor();
//                 printf("Change To Sensor Active\n");
//                 sensorState = STATE_SENSOR_ACTIVE;
//                 timeScanSensor = 0;
//             }
//             break;
//         case STATE_SENSOR_ACTIVE:
//             if (isSensorActive == false)
//             {
//                 if (isAdvertisingStop && !isScanBeaconStop)
//                 {
//                     BLE_scanBeaconStop();
//                     printf("Change To Sensor Idle\n");
//                     sensorState = STATE_SENSOR_IDLE;
//                     timeSendDataSensor = 0;
//                 }
//             }
//             else 
//             {
//                 if (timeSendDataSensor == 0) timeSendDataSensor = xTaskGetTickCount();
//                 if ((xTaskGetTickCount() - timeSendDataSensor) > TIME_SEND_DATA_SENSOR)
//                 {
//                     BLE_sendDataSensor();
//                     timeSendDataSensor = 0;
//                 }
//             }
//             break;
//         default:
//             break;
//     }
// }

void app_processBleMesh()
{
    // nếu chạy wifi repeater thì không chạy ble mesh
    if (!infoWifiRepeater.check_wifiRepeater && info_active.checkBleMesh)
    {
        // nếu node đc xác định là gateway,cứ 1p gửi check trạng thái alive của các node trong mạng gateway quản lý
        if (info_provision.state_gateway)
        {
            if (gateway_node.stateConnectToServer)
            {
                if (timeCheckNodeAlive == 0) timeCheckNodeAlive = xTaskGetTickCount();
                if ((xTaskGetTickCount() - timeCheckNodeAlive) > TIME_CHECK_NODE_ALIVE)
                {
                    // gửi lệnh ping tới các node trong mạng
                    // if (timeReportNodeAlive == 0) 
                    // {
                    //     BLE_Mesh_gatewayCheckNodeAlive();
                    //     timeReportNodeAlive = xTaskGetTickCount();
                    //     if (stateReportNodeAlive == 0) stateReportNodeAlive = 1;
                    // }
                    // // sau 1s kiểm tra danh sách các node
                    // if (stateReportNodeAlive == 1)
                    // {
                    //     if ((xTaskGetTickCount() - timeReportNodeAlive) > TIME_REPORT_NODE_ALIVE)
                    //     {
                    //         if (BLE_Mesh_checkListNodeGateway()) 
                    //         {
                    //             stateReportNodeAlive = 2;
                    //             gateway_node.numberNodeInRoom = 0;
                    //             timeReportNodeAlive = xTaskGetTickCount();
                    //         }
                    //         else stateReportNodeAlive = 3;
                    //     }
                    // }
                    // // nếu trong list node có node là gateway thì sẽ xử lý node gateway
                    // else if (stateReportNodeAlive == 2)
                    // {
                    //     if ((xTaskGetTickCount() - timeReportNodeAlive) > TIME_REPORT_NODE_ALIVE)
                    //     {
                    //         BLE_Mesh_procListNodeGateway();
                    //         timeCheckNodeAlive = 0;
                    //         timeReportNodeAlive = 0;
                    //         stateReportNodeAlive = 0;
                    //     }
                    // }
                    // // nếu trong list node không có node gateway thì sẽ check xem có thay đổi không rồi report server
                    // else if (stateReportNodeAlive == 3)
                    // {
                    //     BLE_Mesh_reportListNode();
                    //     timeCheckNodeAlive = 0;
                    //     timeReportNodeAlive = 0;
                    //     stateReportNodeAlive = 0;
                    // }
                }
            }
            // xử lý node gateway
            // else if (gateway_node.countVoteGateway == 2)
            // {
            //     uint8_t set_node = BLE_Mesh_processVoteGateway();
            //     BLE_Mesh_setGateway(set_node);
            // }
        }
        else
        {
            // nếu node đc xác định không phải là gateway,khi có lệnh wifi wake up từ server,nếu node online sẽ báo cáo trạng thái về server
            if (bleMesh_wifiWakeUp)
            {
                if (needSendStatusWifiWakeUp && g_isMqttConnected)
                {
                    needSendStatusWifiWakeUp = false;
                    BLE_Mesh_PublishWifiWakeUp(1, info_provision.element[0]);
                }
                // khi wifi wake up để OTA,và trạng thái xác nhận từ server chưa kết thúc thì không check điều kiện offline
                if ((otaPhase == PHASE_OTA_NONE) && (ConfirmEndOta_t.state == false))
                {
                    // sau 3 phút nếu không nhận đc lệnh nào từ server sẽ chuyển sang mode offline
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
            else if (checkUpdateInfoNormalNode && !needUpdateAllSettingLocal && checkRealTimeLocal())
            {
                // khi wifi wake up để OTA,và trạng thái xác nhận từ server chưa kết thúc thì không check điều kiện offline
                if ((otaPhase == PHASE_OTA_NONE) && (ConfirmEndOta_t.state == false))
                {
                    // sau khi update toàn bộ thông tin cho server, sau 30s node sẽ offline
                    if (timeUpdateInfoNormalNode == 0) timeUpdateInfoNormalNode = xTaskGetTickCount();
                    if ((xTaskGetTickCount() - timeUpdateInfoNormalNode) > TIME_UPDATE_INFO_NORMAL_NODE) 
                    {
                        checkUpdateInfoNormalNode = false;
                        BLE_Mesh_checkConditionStopWifi();
                    }
                }
            }
            // sau 3p nếu không ping đc đến gateway,node sẽ tự online
            if (normal_node.stateConnectToGateway) 
            {
                if (timeCheckGatewayAlive == 0) timeCheckGatewayAlive = xTaskGetTickCount();
                if ((xTaskGetTickCount() - timeCheckGatewayAlive) > TIME_CHECK_GATEWAY_ALIVE) 
                {
                    normal_node.countPingToGateway++;
                    timeCheckGatewayAlive = 0;
                }
                if (normal_node.countPingToGateway == 3) 
                {
                    normal_node.stateConnectToGateway = false;
                    BLE_Mesh_wifiWakeUp();
                }
            }
            else 
            {
                // khi wifi wake up để OTA,và trạng thái xác nhận từ server chưa kết thúc thì không set gateway khi time out
                if ((otaPhase == PHASE_OTA_NONE) && (ConfirmEndOta_t.state == false))
                {
                    // sau khi online nếu node kết nối tới server và đã được hòa mạng thì được set làm gateway
                    if ((getWifiState() == Wifi_State_Got_IP) && g_isMqttConnected && BLE_Mesh_checkNodeProvisioned())
                    {
                        info_provision.state_gateway = true;
                        BLE_Mesh_saveInfoProvision();
                        log_warning("Set node -> gateway node, when time out connect to gateway");
                        ESP_resetChip();
                    }
                    else timeCheckGatewayAlive = 0;
                }
            }
        }
    }
}

void app_processLedIndication()
{
    // led indicate
    if (startLedVoice) // || blinkLedVoice)
    {
        Out_ledVoiceWakeup();
    }
    else if (isLearningIr || irSending) // || isIrIdSetting)
    {
        // led được xử lý trong app_processIr
    }
    else if (isHardReset)
    {
        Out_ledHardReset();
    }
    else if (isWifiCofg || returnConfigWifi || infoWifiRepeater.checkFactoryDefault || infoTimeoutDisconnect.confirmTimeoutDisconnect)
    {
        if (infoWifiRepeater.checkFactoryDefault) Out_ledAddUser();
        else Out_ledWaitConnect();
    }
    else if (checkRealTimeLocal())
    {
        if(!isWifiCofg && !returnConfigWifi && !infoWifiRepeater.checkFactoryDefault && !infoTimeoutDisconnect.confirmTimeoutDisconnect)
        {
            // wait nofify sntp, nếu get được time thì chạy schedule
            Out_setLedColor((g_isMqttConnected == true) ? COLOR_NONE : COLOR_YELLOW);
        }
    }
    else
    {
        bool isEnableIcon = true;
        if (iconEnable.enable == false)
        {
            if (iconEnable.range[0] < iconEnable.range[1]) // vd 6h -> 18h
            {
                if (timeLocal.tm_hour >= iconEnable.range[0] && timeLocal.tm_hour < iconEnable.range[1])
                {
                    isEnableIcon = false;
                }
            }
            else // vd 22h -> 5h
            {
                if (timeLocal.tm_hour >= iconEnable.range[1] && timeLocal.tm_hour < iconEnable.range[0])
                {
                    // không xử lý
                }
                else
                {
                    isEnableIcon = false;
                }
            }
        }
        if (!isEnableIcon)
        {
            Out_setLedColor(COLOR_NONE);
        }
        else if (!isWifiCofg && !returnConfigWifi && !infoWifiRepeater.checkFactoryDefault && !infoTimeoutDisconnect.confirmTimeoutDisconnect)
        {
            if (g_isMqttConnected)
            {
                Out_setLedColor(COLOR_NONE);
            }
            else
            {
                Out_setLedColor(COLOR_YELLOW);
            }
        }
    }
}

void app_taskCommon(void *arg)
{
    bool checkServerDisconnect = true;
    bool cronjobIsStarted = false;
    bool retryConnectWhenHaveNewWifi = false;
    bool needUpdateDataActived = true;
    bool needCheckChangeWifiBuffer = true;
    bool needCheckStateEndOta = true;
    bool needCheckHardResetBuffer = true;
    uint8_t countTime_1 = 0, countTime_2 = 0;
    uint32_t timeOutConfigWifi_2min = 0;
    uint32_t timeOutConfigWifi_20s = 0;
    uint32_t timeWifiDisconnected = 0;
    uint32_t timeCountRetryConnect = 0;
    uint32_t timeCountWaitConnect = 0;
    // uint32_t timeCountCallSwitch = 0;
    uint32_t timeCountHardReset = 0;
    uint32_t timeApConnectWifiRepeater = 0;   
    uint32_t timeVoteGateway = 0;
    irRemoteLib_registerFuncHardwareIrSend(IRSender_sendRaw);
    irRemoteLib_initReveive();
    while (1)
    {
        // khi hard reset,nếu time out sẽ reset lại mạch
        if (isHardReset)
        {
            if (timeCountHardReset == 0) timeCountHardReset = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeCountHardReset) > TIME_OUT_HARD_RESET)
            {
                log_warning("Timeout Hard Reset, Restart Switch...\n");
                if (info_active.bleMesh_bufHardReset) BLE_Mesh_disableBufferHardReset();
                ESP_resetChip();
            }
        }
        // bộ đệm khi chuyển từ ble mesh về ble để cấu hình hard reset
        if (needCheckHardResetBuffer && !info_active.checkBleMesh && info_active.bleMesh_bufHardReset)
        {
            needCheckHardResetBuffer = false;
            GatewayConfig_hardResetInit();
        }

        // khi isHardReset = true và check_wifiRepeater = true và checkBleMesh = true thì không chạy config wifi
        if ((isWifiCofg || infoWifiRepeater.checkFactoryDefault) && (!isHardReset && !infoWifiRepeater.check_wifiRepeater && !info_active.checkBleMesh))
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
            // khi time out = 0,cho phép chạy scan wifi
            if (timeOutConfigWifi_2min == 0)
            {
                Wifi_startConfigMode();
                g_newInfoWifiPass = false;
                timeOutConfigWifi_2min = xTaskGetTickCount();
            }
            // khi có list wifi,phát BLE truy cập cả 2 profiles A,B
            if (g_haveWifiList)
            {
                BLE_start();
                g_haveWifiList = false;
            }
            // khi config wifi,sau khi scan xong và có danh sách wifi và ble start thành công,khi có kết nối server mạch sẽ gửi info cho app
            if (confirmBleStart && g_isMqttConnected) 
            {
                BLE_sendInfoWhenBleStart();
                confirmBleStart = false;
            }
            // khi có new wifi call back wifi start connect
            if (g_haveNewSsid)
            {
                g_haveNewSsid = false;
                GatewayConfig_haveWifiFromBLE(g_new_ssid, g_new_pwd);
                Wifi_saveConfigWifiRepeater();
                retryConnectWhenHaveNewWifi = true;
            }
            // kiểm tra xem mobile có gửi thông tin ssid,password hay không
            if (getInfoWifiMobileToEsp) 
            {
                if (timeOutConfigWifi_20s == 0) timeOutConfigWifi_20s = xTaskGetTickCount();
                if ((xTaskGetTickCount() - timeOutConfigWifi_20s) > TIME_OUT_GET_DATA_WIFI) 
                {
                    log_warning("Timeout Config Wifi 25s, Restart...\n");
                    uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
                    Wifi_setStateDefault();
                    if (infoWifiRepeater.checkFactoryDefault) Flash_deleteAllConfigRepeater();
                    else if (infoWifiRepeater.changeWifi_Buffer || info_active.bleMesh_bufConfigWifi)
                    {
                        returnConfigWifi = true;
                        Flash_saveReturnConfigWifi();
                    }
                    Out_ledFailConnect();
                    ESP_resetChip();
                }
            }
            else if (!infoWifiRepeater.checkFactoryDefault && !returnConfigWifi)
            {
                if((xTaskGetTickCount() - timeOutConfigWifi_2min) > TIME_OUT_CONFIG_WIFI)
                {
                    isWifiCofg = false;
                    log_warning("Timeout Config Wifi 2min, Restart...\n");
                    // sau khi sử dụng bộ đệm để cấu hình lại wifi,nếu không nhận được dữ liệu từ mobile,sau thời gian time out sẽ khôi phục về trạng thái cũ
                    if (infoWifiRepeater.changeWifi_Buffer)
                    {
                        log_warning("Return Wifi Repeater\n");
                        Wifi_disableWifiBuffer();
                    }
                    else if (info_active.bleMesh_bufConfigWifi)
                    {
                        log_warning("Return Ble Mesh\n");
                        BLE_Mesh_disableBufferConfigWifi();
                    }
                    ESP_resetChip();
                }
            }
        }
        // biến bộ đệm khi chuyển mode để cấu hình wifi
        if ((needCheckChangeWifiBuffer && !endProcessBuffer) && (infoWifiRepeater.changeWifi_Buffer || info_active.bleMesh_bufConfigWifi)) 
        {
            log_warning("Change Wifi Via Buffer\n");
            GatewayConfig_init();
            needCheckChangeWifiBuffer = false;
        }
        // biến kết thúc bộ đệm khi chuyển mode để cấu hình wifi
        if (endProcessBuffer) 
        {
            endProcessBuffer = false;
            if (infoWifiRepeater.changeWifi_Buffer)
            {
                log_warning("Return Wifi Repeater\n");
                Wifi_disableWifiBuffer();
            }
            else if (info_active.bleMesh_bufConfigWifi)
            {
                log_warning("Return Ble Mesh\n");
                BLE_Mesh_disableBufferConfigWifi();
            }
            ESP_resetChip();
        }

        // if (!g_isMqttConnected)
        // {
        //     // thời điểm mất kết nối với server
        //     if (timeServerDisconnected == 0)
        //     {
        //         timeServerDisconnected = xTaskGetTickCount();
        //     }
        //     else if (!isWifiCofg && !returnConfigWifi && !infoWifiRepeater.checkFactoryDefault)
        //     {
        //         // khi mất kết nối tới server quá lâu sẽ lưu lại trạng thái timeout disconnect
        //         if (((xTaskGetTickCount() - timeServerDisconnected) > MAX_TIME_NOT_CONNECTED) && (!infoTimeoutDisconnect.confirmTimeoutDisconnect))
        //         {
        //             if (info_active.checkBleMesh) 
        //             {
        //                 if (info_provision.state_gateway && (gateway_node.countVoteGateway < 2))
        //                 {
        //                     if (timeVoteGateway == 0) timeVoteGateway = xTaskGetTickCount();
        //                     if ((xTaskGetTickCount() - timeVoteGateway) > 10000)
        //                     {
        //                         BLE_Mesh_voteGateway();
        //                         gateway_node.stateConnectToServer = false;
        //                         gateway_node.countVoteGateway++;
        //                         timeVoteGateway = xTaskGetTickCount();
        //                     }
        //                 }
        //             }
        //             else 
        //             {
        //                 infoTimeoutDisconnect.confirmTimeoutDisconnect = true;
        //                 if (infoWifiRepeater.check_wifiRepeater) infoTimeoutDisconnect.wifiMode = 1;
        //                 else infoTimeoutDisconnect.wifiMode = 2;
        //                 Flash_saveInfoTimeoutDisconnect();
        //             }
        //         }
        //     }
        // }       
        // else
        // {
        //     timeServerDisconnected = 0;
        //     gateway_node.stateConnectToServer = true;
        //     timeVoteGateway = 0;
        // }
        // khi mất kết nối quá lâu sẽ chạy task xử lý quá trình timeout disconnect
        // if (checkServerDisconnect && infoTimeoutDisconnect.confirmTimeoutDisconnect && !g_newInfoWifiPass)
        // {
        //     checkServerDisconnect = false;
        //     waitScanWifiComplete = false;
        //     GatewayConfig_processTimeoutDisconnect();
        // }

        // thiết bị reconnect vào router khi router bị treo or full IP
        if (time_waitConnect) 
        {
            if (timeCountWaitConnect == 0) timeCountWaitConnect = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeCountWaitConnect) > WIFI_RECONNECT_INTERVAL)
            {
                log_warning("Timeout Wifi Wait Connect...");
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
            else if (!isWifiCofg && !returnConfigWifi && !infoWifiRepeater.checkFactoryDefault)
            {
                // sau 1 khoảng thời gian, reconnect wifi
                if (((xTaskGetTickCount() - timeWifiDisconnected) > WIFI_RECONNECT_INTERVAL) && (waitScanWifiComplete) && gateway_node.stateConnectToServer)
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
        if (infoWifiRepeater.checkFactoryDefault && !infoWifiRepeater.checkStateWifiDefault)
        {
            log_warning("Set Mode Switch Default");
            Wifi_setModeSwitchDefault();
        }

        // khi hard-reset thì luôn phát bản tin adv, khi chạy ble mesh thì không chạy ble
        // if((countTime_1++ >= 10) && !isHardReset && !info_active.checkBleMesh)
        // {
        //     countTime_1 = 0;
        //     if(!isWifiCofg && !returnConfigWifi && !infoWifiRepeater.checkFactoryDefault && !infoTimeoutDisconnect.confirmTimeoutDisconnect)
        //     {
        //         if(g_isMqttConnected)
        //         {
        //             if(beacon_stateServer == 0 && !infoWifiRepeater.check_wifiRepeater)
        //             {
        //                 // có kết nối tới server sẽ không phát bản tin adv
        //                 beacon_stateServer = 1;
        //                 BLE_advWhenHaveConnect(true);
        //             }
        //         }
        //         else
        //         {
        //             if(beacon_stateServer == 1 && !infoWifiRepeater.check_wifiRepeater)
        //             {
        //                 // không có kết nối tới server sẽ không làm gì
        //                 beacon_stateServer = 0;
        //                 // BLE_advWhenHaveConnect(false);
        //             }
        //         }
        //     }
        // }

        // khi có mạng sẽ cập nhật thời gian online,start cron job
        if (countTime_2++ >= 5)
        {
            countTime_2 = 0;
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

        // khi call swicth,sau 6s mới cho phép gọi lần tiếp theo
        // if (confirmCallSwitch)
        // {
        //     if (timeCountCallSwitch == 0) timeCountCallSwitch = xTaskGetTickCount();
        //     if ((xTaskGetTickCount() - timeCountCallSwitch) > TIME_OUT_CALL_SWITCH) 
        //     {
        //        confirmCallSwitch = false; 
        //        timeCountCallSwitch = 0;
        //     }
        // }

        // khi có kết nối ble,sau 15s sẽ gửi lệnh tắt trạng thái nhấp nháy led công tắc
        if (s_bleConnectBlinkLedSwitch)
        {
            if (timeTurnOffBlinkLed == 0) timeTurnOffBlinkLed = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeTurnOffBlinkLed) > TIME_OUT_BLINK_LED) 
            {
                uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
                s_bleConnectBlinkLedSwitch = false; 
                timeTurnOffBlinkLed = 0;
            }
        }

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

        // khi ở mode wifi repeater nếu sau 1h không có thiết bị kết nối vào,mạch sẽ tự động tắt wifi repeater
        if (infoWifiRepeater.check_wifiRepeater)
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

        // gửi thông tin firmware lên server bằng mqtt
        if (needSendFirmVerMqtt && g_isMqttConnected)
        {
            MQTT_PublishVersion(HARD_VER, FIRM_VER, mcuFirmVer, COMMON_VER);
            MQTT_PublishInfoModel(1, MODEL_VER_NUMBER);
            needSendFirmVerMqtt = false;
        }
        // sau khi kích hoạt,khi công tắc online sẽ gửi thông tin đã active lên server
        if (needUpdateDataActived && begin_active_device && !end_active_device && g_isMqttConnected)
        {
            updateInfoActiveDevice();
            needUpdateDataActived = false;
        }
        // sau khi OTA cho esp kết thúc,chạy hàm kiểm tra xem update thành công hay thất bại
        if (needCheckVersionEspOTA && checkStateOtaEsp && g_isMqttConnected)
        {
            checkUpdateVerFwEsp();
            needCheckVersionEspOTA = false;
        }
        // khi OTA xong,sẽ gửi trạng thái kết thúc cho server,nếu nhận đc phản hồi sẽ kết thúc bản tin
        if (needCheckStateEndOta && ConfirmEndOta_t.state && g_isMqttConnected)
        {
            checkEndOtaFromServer();
            needCheckStateEndOta = false;
        }
        // mỗi khi mạch online sẽ gửi update lại toàn bộ cài đặt local
        if (needUpdateAllSettingLocal && g_isMqttConnected)
        {
            // update thông tin wifi
            Wifi_updateInfoWifi();
            Wifi_updateStateWifiRepeater();
            // update lại schedule
            myCronJob_reportAllJob();
            // update IR local setting
            remoteControl_reportAllSettingIrLocal();
            // update voice local setting
            voiceAuto_reportAllSetting();   
            // update ble mesh mode
            BLE_Mesh_reportComMode();
            // update ble mesh gateway
            BLE_Mesh_reportStateGateway();        
            needUpdateAllSettingLocal = false;
        }

        app_processLedIndication(); // Hàm xử lý Led chỉ thị
        app_processIr(); // Hàm xử lý IR
        // app_processSensor(); // Hàm xử lý Sensor
        app_processBleMesh(); // Hàm xử lý BLE Mesh
    }
}

void app_start()
{
    // if (!begin_active_device || !end_active_device) timerActiveDeviceStart();
    // // khi chạy mode wifi repeater thì không chạy BLE và BLE Mesh
    // if (infoWifiRepeater.check_wifiRepeater) Wifi_repeaterStart();
    // else
    // {
        // khi chạy ble mesh thì không chạy ble
        // if (info_active.checkBleMesh) BLE_Mesh_startControlMode();
        // else BLE_startBleControlMode();
        // Wifi_start();
        
        BLE_Mesh_startControlMode();
        // BLE_Mesh_init();
    // }
    // IRrecord_start();
    printDataSwitch();
    xTaskCreatePinnedToCore(app_taskCommon,"appTask", 6*1024, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
}

/*******************************************************************************
 * Extern "C" app_main()
 ******************************************************************************/

void config_gpio_level(){
    // 

    gpio_pad_select_gpio(GPIO_OUTPUT_IO32_SW1);
    gpio_set_direction(GPIO_OUTPUT_IO32_SW1, GPIO_MODE_OUTPUT);
    gpio_pad_select_gpio(GPIO_OUTPUT_IO33_SW2);
    gpio_set_direction(GPIO_OUTPUT_IO33_SW2, GPIO_MODE_OUTPUT);
    gpio_pad_select_gpio(GPIO_OUTPUT_IO25_SW3);
    gpio_set_direction(GPIO_OUTPUT_IO25_SW3, GPIO_MODE_OUTPUT);
    gpio_pad_select_gpio(GPIO_OUTPUT_IO26_SW4);
    gpio_set_direction(GPIO_OUTPUT_IO26_SW4, GPIO_MODE_OUTPUT);
    gpio_pad_select_gpio(GPIO_OUTPUT_IO27_DC1);
    gpio_set_direction(GPIO_OUTPUT_IO27_DC1, GPIO_MODE_OUTPUT);
    gpio_pad_select_gpio(GPIO_OUTPUT_IO14_DC2);
    gpio_set_direction(GPIO_OUTPUT_IO14_DC2, GPIO_MODE_OUTPUT);
    gpio_pad_select_gpio(GPIO_OUTPUT_IO13_DC3);
    gpio_set_direction(GPIO_OUTPUT_IO13_DC3, GPIO_MODE_OUTPUT);
    gpio_pad_select_gpio(GPIO_OUTPUT_IO18_DC4);
    gpio_set_direction(GPIO_OUTPUT_IO18_DC4, GPIO_MODE_OUTPUT);
    gpio_pad_select_gpio(GPIO_OUTPUT_IO4_RLY1);
    gpio_set_direction(GPIO_OUTPUT_IO4_RLY1, GPIO_MODE_OUTPUT);

}
extern "C" {
    void app_main();
}

/*******************************************************************************
 * Main App
 ******************************************************************************/
void app_main()
{
    
    FlashHandler_init();
    Out_initializeLed();
    UartVoice_Init();
    voiceAuto_init();
    if (infoWifiRepeater.check_wifiRepeater) Wifi_repeaterInit();
    else Wifi_init();
    MQTT_Init();
    initDateTime();
    myCronJob_init(); 
    // rmtDriver_receive();
    // irDecode_Init();
    config_gpio_level();
    app_start();


    while (1)
    {
        // Print data RAM
        printf("Free heap default: %d bytes\n", heap_caps_get_free_size(INFO_RAM_DEFAULT));

        printf("Free heap internal: [total - %d] [free - %d] [min free - %d]\n", heap_caps_get_total_size(INFO_RAM_INTERNAL), 
                                                                                heap_caps_get_free_size(INFO_RAM_INTERNAL), 
                                                                                heap_caps_get_minimum_free_size(INFO_RAM_INTERNAL));

        printf("Free heap external: [total - %d] [free - %d] [min free - %d]\n", heap_caps_get_total_size(INFO_RAM_EXTERNAL), 
                                                                                heap_caps_get_free_size(INFO_RAM_EXTERNAL), 
                                                                                heap_caps_get_minimum_free_size(INFO_RAM_EXTERNAL));

        // Print time local
        printf("Timestamp: %ld, Time local: \"day of week: %d\" \"%s%02d-%02d-%02d %02d:%02d:%02d\"\n", time_now, timeLocal.tm_wday+1, 
                                                                                                    timeLocal.tm_year >= 100 ? "20" : "19", 
                                                                                                    timeLocal.tm_year >= 100 ?  timeLocal.tm_year - 100 : timeLocal.tm_year, 
                                                                                                    timeLocal.tm_mon+1, timeLocal.tm_mday,
                                                                                                    timeLocal.tm_hour, timeLocal.tm_min, timeLocal.tm_sec);

        vTaskDelay(10000/portTICK_PERIOD_MS);
       

        printf("\r\n");
    }

    return;
}

/*******************************************************************************
 * End Code
 ******************************************************************************/