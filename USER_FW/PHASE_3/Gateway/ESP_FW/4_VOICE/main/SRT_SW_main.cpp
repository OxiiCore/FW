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
#include "scenario.h"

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
#define TIME_OUT_BLINK_LED 15000
#define TIME_OUT_PROGRESS_PROVISIONING 25000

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
extern bool state_bleWifi;
extern bool check_userId;
extern bool startLedVoice;
extern bool checkApConnect;
extern bool stateSmartRepeater;
extern bool s_bleConnectBlinkLedSwitch;
extern bool lockVoice_sensorDetect;
extern bool progress_provisioning;
extern uint8_t connect_count;
extern uint8_t otaPhase;
extern uint16_t mcuFirmVer;
extern struct tm timeLocal;
extern icon_enale_t iconEnable;
extern dataInfoWifiRepeater_t infoWifiRepeater;
extern ConfirmEndOta ConfirmEndOta_t;
extern dataTimeoutDisconnect infoTimeoutDisconnect;
extern ble_mesh_info_provision info_provision;
extern ble_mesh_info_active info_active;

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
bool needCheckVersionEspOTA = true;
bool getInfoWifiMobileToEsp = false;
bool returnConfigWifi = false;
bool time_waitConnect = false;
bool waitScanWifiComplete = true;
bool needUpdateAllSettingLocal = true;
bool checkUpdateInfoNormalNode = true;
char g_product_Id[PRODUCT_ID_LEN];
char g_password[PASSWORD_LEN] = HTTP_PWD;
uint8_t g_macDevice[BD_ADDR_LEN];
uint8_t g_registerStatus = NOT_REGISTER;
uint8_t beacon_stateServer = 0; 
uint8_t timeoutCnt = 0;
uint8_t stateReportNodeAlive = 0;
uint8_t check_stateAliveSensorDetect = 0;
uint32_t g_user_ID = 0;
uint32_t timeOutIrSendCmd = 0;
uint32_t timeTurnOffBlinkLed = 0;
uint32_t timeServerDisconnected = 0;
uint32_t timeCheckStateSensorDetect = 0;
uint32_t timeProgressProvisioning = 0;
ir_state_t irState = STATE_IR_NONE;
RingbufHandle_t rb = NULL;
time_t time_now;

/*******************************************************************************
 * Print Data Switch
 ******************************************************************************/
static void printResetReason()
{
    log_error("Reset reason is: [%d]\n", rtc_get_reset_reason(0));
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
 * Application Functions
 ******************************************************************************/
static void app_processIr()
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
                    vTaskDelay(TIME_TASK_IR/portTICK_PERIOD_MS);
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
            vTaskDelay(TIME_TASK_IR/portTICK_PERIOD_MS);
            break;
        }
        default:
            break;
    }
}

static void app_processBleMesh()
{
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

    if (!infoWifiRepeater.check_wifiRepeater && info_active.checkBleMesh)
    {
        // cứ 1 phút gửi check radar
        if (timeCheckStateSensorDetect == 0) timeCheckStateSensorDetect = xTaskGetTickCount();
        if ((xTaskGetTickCount() - timeCheckStateSensorDetect) > 60000)
        {
            Scenario_checkStateSensorDetect();
            timeCheckStateSensorDetect = xTaskGetTickCount();
            check_stateAliveSensorDetect++;
        }
        // sau 2p nếu không nhận đc trạng thái báo về từ radar thì lock voice
        if ((lockVoice_sensorDetect == false) && (check_stateAliveSensorDetect >= 2))
        {
            lockVoice_sensorDetect = true;
            log_warning("lock voice when timeout disconnect to sensor detect");
        } 
    }
}

void app_processLedIndication()
{
    if (startLedVoice)
    {
        Out_ledVoiceWakeup();
    }
    else if (isLearningIr || irSending)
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
    else
    {
        if (lockVoice_sensorDetect) Out_setLedColor(COLOR_YELLOW);
        else Out_setLedColor(COLOR_GREEN);
    }
}

void app_taskCommon(void *arg)
{
    bool cronjobIsStarted = false;
    bool retryConnectWhenHaveNewWifi = false;
    bool needUpdateDataActived = true;
    bool needCheckChangeWifiBuffer = true;
    bool needCheckStateEndOta = true;
    bool needCheckHardResetBuffer = true;
    uint8_t countTime_1 = 0;
    uint32_t timeOutConfigWifi_2min = 0;
    uint32_t timeOutConfigWifi_20s = 0;
    uint32_t timeWifiDisconnected = 0;
    uint32_t timeCountRetryConnect = 0;
    uint32_t timeCountWaitConnect = 0;
    uint32_t timeCountHardReset = 0;
    uint32_t timeApConnectWifiRepeater = 0;   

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
                if (((xTaskGetTickCount() - timeWifiDisconnected) > WIFI_RECONNECT_INTERVAL) && (waitScanWifiComplete))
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
            needUpdateAllSettingLocal = false;
        }

        app_processLedIndication(); // Hàm xử lý Led chỉ thị
        app_processIr(); // Hàm xử lý IR
        app_processBleMesh(); // Hàm xử lý BLE Mesh
    }
}

void app_start()
{
    if (!begin_active_device || !end_active_device) timerActiveDeviceStart();
    // khi chạy mode wifi repeater thì không chạy BLE và BLE Mesh
    if (infoWifiRepeater.check_wifiRepeater) Wifi_repeaterStart();
    else
    {
        // khi chạy ble mesh thì không chạy ble
        if (info_active.checkBleMesh) BLE_Mesh_startControlMode();
        else BLE_startBleControlMode();
        Wifi_start();
    }
    printDataSwitch();
    xTaskCreatePinnedToCore(app_taskCommon,"appTask", 6*1024, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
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
    FlashHandler_init();
    Out_initializeLed();
    UartVoice_Init();
    voiceAuto_init();
    if (infoWifiRepeater.check_wifiRepeater) Wifi_repeaterInit();
    else Wifi_init();
    MQTT_Init();
    initDateTime();
    myCronJob_init(); 
    app_start();

    while (1)
    {
        // Print data RAM
        log_warning("Free heap default: %d bytes", heap_caps_get_free_size(INFO_RAM_DEFAULT));

        printf("Free heap internal: [total - %d] [free - %d] [min free - %d]\n", heap_caps_get_total_size(INFO_RAM_INTERNAL), 
                                                                                heap_caps_get_free_size(INFO_RAM_INTERNAL), 
                                                                                heap_caps_get_minimum_free_size(INFO_RAM_INTERNAL));

        printf("Free heap external: [total - %d] [free - %d] [min free - %d]\n", heap_caps_get_total_size(INFO_RAM_EXTERNAL), 
                                                                                heap_caps_get_free_size(INFO_RAM_EXTERNAL), 
                                                                                heap_caps_get_minimum_free_size(INFO_RAM_EXTERNAL));

        // Print time local
        log_info("Timestamp: %ld, Time local: \"day of week: %d\" \"%s%02d-%02d-%02d %02d:%02d:%02d\"\n", time_now, timeLocal.tm_wday+1, 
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