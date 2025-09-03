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
#include "UartVoice.h"
#include "UartTouch.h"
#include "BLD_mcuVoice.h"
#include "rmtDriver.h"
#include "BLE_handler.h"
#include "IRSender.h"
#include "remoteControl.h"
#include "IRrecord.h"
#include "myCronJob.h"
#include "voiceAuto.h"
#include "irDecode.h"
#include "timeCheck.h"
#include "wifi_repeater.h"
#include "SMT_Protocol.h"
#include "BLE_Mesh_handler.h"
#include "BLE_Mesh_flash.h"
#include "UartJig.h"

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

#define TIME_TASK_DELAY 200
#define TIME_OUT_IR_SEND 2000
#define TIME_UPDATE_INFO_NORMAL_NODE 2000
#define TIME_WIFI_WAKE_UP 120000
#define TIME_OUT_PROGRESS_PROVISIONING 25000

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool g_enTest;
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
extern bool state_bleWifi;
extern bool check_userId;
extern bool startLedVoice;
extern bool checkApConnect;
extern bool stateSmartRepeater;
extern bool bleMesh_wifiWakeUp;
extern bool progress_provisioning;
extern bool beginScanWifi;
extern bool beginTestIr;
extern bool startCalib;
extern uint8_t connect_count;
extern uint8_t otaPhase;
extern uint8_t beginTestCalib;
extern uint16_t ra_mcu_firm;
extern uint16_t msp_mcu_firm;
extern uint32_t timePowerCalibTestJig;
extern uint64_t dataIrTestJig;
extern struct tm timeLocal;
extern info_repeater_t info_repeater;
extern confirmEndOta confirmEndOta_t;
extern ble_mesh_info_provision info_provision;
extern info_gateway_node gateway_node;
extern info_normal_node normal_node;
extern ble_mesh_info_active info_active;
extern activeVoice_t active_voice;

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
char g_product_Id[PRODUCT_ID_LEN];
char g_password[PASSWORD_LEN] = PASSWORD_PRODUCT;
uint8_t g_macDevice[BD_ADDR_LEN];
uint8_t timeoutCnt = 0;
uint8_t stateReportNodeAlive = 0;
uint8_t count_proxy = 0;
uint16_t count_timeResetNodeGateway = 0;
uint8_t countRetryConnectTestJig = 0;
uint16_t startScanWifi = 0;
uint32_t g_user_ID = 0;
uint32_t timeOutIrSendCmd = 0;
uint32_t timeCheckNodeAlive = 0; 
uint32_t timeUpdateInfoNormalNode = 0;
uint32_t timeCheckGatewayAlive = 0; 
uint32_t timeCheckWifiWakeUp = 0; 
uint32_t timeProgressProvisioning = 0;
uint32_t timeCountTestIr = 0;
ir_state_t irState = STATE_IR_NONE;
RingbufHandle_t rb = NULL;
time_t time_now;

/*******************************************************************************
 * Print Data Switch
 ******************************************************************************/
static void printResetReason()
{
    log_error("Reset reason is: [%d->\"%s\"]\n", rtc_get_reset_reason(0), Reason_Reset_String(rtc_get_reset_reason(0)));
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
    log_warning("Serial_Number: \"%s\", Password: \"%s\", User_ID: [%d]\n", g_product_Id, g_password, g_user_ID);
    log_warning("Version_String: \"%s\", Common_Ver: [%d], Firmware_Ver: [%d], Hardware_Ver: [%d]\n", VER_STRING, COMMON_VER, FIRM_VER, HARD_VER);

    wifi_config_t getDataCfgWifi;
    esp_wifi_get_config(ESP_IF_WIFI_STA, &getDataCfgWifi);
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
    if (g_enTest)
    {
        if (isLearningIr || irSending) // led IR được set mức ưu tiên cao nhất
        {
            // led được xử lý trong app_irFuntion
        }
        else if (startLedVoice) // led voice được set mức ưu tiên thứ 2
        {
            Out_ledVoiceFade();
        }
        else Out_ledTestJig();
    }
    else
    {
        Out_setLedColor(COLOR_NONE);
    }
}

/*******************************************************************************
 * App Task Sub Common
 ******************************************************************************/
static void app_taskSubCommon(void *arg_sub)
{
    irRemoteLib_registerFuncHardwareIrSend(IRSender_sendRaw);
    irRemoteLib_initFuncReceive();

    while (1)
    {
        switch (irState)
        {
            case STATE_IR_NONE:
            {
                irState = STATE_IR_TX;
                printf("Change To IR TX\n");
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
                        if (g_enTest && beginTestIr)
                        {
                            if (decode.decode_type == NEC_LIKE)
                            {
                                if (decode.value == dataIrTestJig)
                                {
                                    beginTestIr = false;
                                    printf("IR Test OK\n");
                                    char testBufSend[50] = "";
                                    // sprintf(testBufSend,"[IR_TEST,PASS]$");
                                    Uart_sendRightNow(testBufSend);
                                }
                                else
                                {
                                    beginTestIr = false;
                                    log_error("IR Test Fail");
                                    // Uart_sendRightNow("[IR_TEST,FAIL]$");
                                }
                            }
                            else
                            {
                                beginTestIr = false;
                                log_error("IR Test Fail");
                                // Uart_sendRightNow("[IR_TEST,FAIL]$");
                            }
                        }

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

        if (g_enTest && beginTestIr)
        {
            if (timeCountTestIr == 0) timeCountTestIr = xTaskGetTickCount();
            if ((xTaskGetTickCount() - timeCountTestIr) > TIME_OUT_IR)
            {
                log_error("Time Out IR Test");
                beginTestIr = false;
                // Uart_sendRightNow("[IR_TEST,FAIL]$");
            }
        }

        if (startCalib && (beginTestCalib == 1))
        {
            if ((xTaskGetTickCount() - timePowerCalibTestJig) > TIME_CALIB)
            {
                printf("Time Out Start Calib\n");
                beginTestCalib = 2;
                uartTouch_sendSwitchState(1, 0, true);
                uartTouch_sendLockTouch(0);
            }
        }

        app_processLedIndication(); // Hàm xử lý Led chỉ thị
    }
}

/*******************************************************************************
 * App Task Main Common
 ******************************************************************************/
static void app_taskMainCommon(void *arg_main)
{
    uint16_t countTime = 0;

    while (1)
    {
        if (g_enTest && isWifiCofg)
        {
            if (startScanWifi == 0)
            {
                beginScanWifi = true;
                Wifi_startConfigMode();
                startScanWifi = xTaskGetTickCount();
            }
            if (g_haveWifiList)
            {
                BLE_startConfigMode();
                g_haveWifiList = false;
                beginScanWifi = false;
                isWifiCofg = false;
                char name[35] = "SMT-";
                strcat(name, g_product_Id);
                printf("BLE_NAME: %s\n", name);
                char buf[60] = "";
                sprintf(buf,"[BLE_NAME,%s,PASS]$",name);
                Uart_sendRightNow(buf);
                Uart_sendRightNow("[SCAN_WIFI,PASS]$");
            }
        }

        if (countTime++ >= 1)
        {
            countTime = 0;
            if (!isWifiCofg)
            {
                if (getWifiState() == Wifi_State_Got_IP)
                {
                    // không xử lý
                }
                else
                {
                    if (g_enTest)
                    {
                        if (countRetryConnectTestJig >= 5) 
                        {
                            log_error("Retry Connect Wifi Over");
                            Uart_sendRightNow("[BLE_WIFI,FAIL]$");
                            Uart_handleEndTestNG();
                        }
                    }
                }
            }
        }
        
        vTaskDelay(TIME_TASK_DELAY/portTICK_PERIOD_MS);
    }
}

/*******************************************************************************
 * Application Initialize
 ******************************************************************************/
static void Application_Initialize()
{
    BLE_startControlMode();
    Wifi_start();
    printDataSwitch();
    xTaskCreatePinnedToCore(app_taskMainCommon, "app_taskMainCommon", 4608, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
    xTaskCreatePinnedToCore(app_taskSubCommon, "app_taskSubCommon", 3584, (void *)CPU_CORE_1, 5, NULL, CPU_CORE_1);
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
    Uart_Jig_Initialize();
    Uart_Touch_Initialize();
    Uart_Voice_Initialize();
    Voice_Initialize();
    Wifi_Initialize();
    Application_Initialize();

    while (1)
    {
        // Print data RAM
        log_warning("Timestamp: %ld, Free heap default: %d bytes", time_now, heap_caps_get_free_size(INFO_RAM_DEFAULT));

        printf("Free heap internal: [total - %d] [free - %d] [min free - %d]\n", heap_caps_get_total_size(INFO_RAM_INTERNAL), 
                                                                                heap_caps_get_free_size(INFO_RAM_INTERNAL), 
                                                                                heap_caps_get_minimum_free_size(INFO_RAM_INTERNAL));

        printf("Free heap external: [total - %d] [free - %d] [min free - %d]\n", heap_caps_get_total_size(INFO_RAM_EXTERNAL), 
                                                                                heap_caps_get_free_size(INFO_RAM_EXTERNAL), 
                                                                                heap_caps_get_minimum_free_size(INFO_RAM_EXTERNAL));

        // Print time local
        log_info("Time local: \"day of week: %d\" \"%s%02d-%02d-%02d %02d:%02d:%02d\"", timeLocal.tm_wday+1, 
                                                                                        timeLocal.tm_year >= 100 ? "20" : "19", 
                                                                                        timeLocal.tm_year >= 100 ?  timeLocal.tm_year - 100 : timeLocal.tm_year, 
                                                                                        timeLocal.tm_mon+1, timeLocal.tm_mday,
                                                                                        timeLocal.tm_hour, timeLocal.tm_min, timeLocal.tm_sec);

        vTaskDelay(30000/portTICK_PERIOD_MS);
        printf("\r\n");
    }

    return;
}

/*******************************************************************************
 * End Code
 ******************************************************************************/