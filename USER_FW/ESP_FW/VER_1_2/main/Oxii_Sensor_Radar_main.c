/**
 ******************************************************************************
 * @file    Oxii_Sensor_Radar_main.c
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Global.h"
#include "BLE_handler.h"
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "FlashHandler.h"
#include "OutputControl.h"
#include "Wifi_handler.h"
#include "DateTime.h"
#include "myCronJob.h"
#include "MqttHandler.h"
#include "SMT_Protocol.h"
#include "HttpHandler.h"
#include "OTA_http.h"
#include "gateway_config.h"
#include "gateway_flash.h"
#include "HTG_Utility.h"
#include "timeCheck.h"
#include "esp32/rom/rtc.h"
#include "UartRadar.h"
#include "i2cSensor.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Main_App"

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

#define TIME_DELAY_TASK 200
#define TIME_UPDATE_INFO_NORMAL_NODE 30000
#define TIME_WIFI_WAKE_UP 180000

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool isWifiCofg;
extern bool isHardReset;
extern bool g_isMqttConnected;
extern bool g_newInfoWifiPass;
extern bool checkStateOtaEsp;
extern bool endProcessBuffer;
extern bool state_bleWifi;
extern bool check_userId;
extern bool bleMesh_wifiWakeUp;
extern struct tm timeLocal;
extern uint8_t otaPhase;
extern infoFactoryDefault_t infoFactoryDefault;
extern ConfirmEndOta ConfirmEndOta_t;
extern ble_mesh_info_provision info_provision;
extern info_gateway_node gateway_node;
extern info_normal_node normal_node;
extern ble_mesh_info_active info_active;
extern data_radar_t info_radar;
extern data_sensor_t info_sensor;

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
char g_product_Id[PRODUCT_ID_LEN];
char g_password[PASSWORD_LEN] = PASSWORD_DEVICE;
uint8_t g_macDevice[BD_ADDR_LEN];
uint8_t timeoutCnt = 0;
uint8_t stateReportNodeAlive = 0;
uint32_t g_user_ID = 0;
uint32_t timeServerDisconnected = 0;
uint32_t timeCheckNodeAlive = 0; 
uint32_t timeReportNodeAlive = 0; 
uint32_t timeUpdateInfoNormalNode = 0;
uint32_t timeCheckGatewayAlive = 0; 
uint32_t timeCheckWifiWakeUp = 0; 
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
    // tạm thời chưa xử lý
}

void printCommonInfo()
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

void printDataSwitch()
{
    printResetReason();
    printCommonMode();
    printCommonInfo();
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
// void app_processBleMesh()
// {
//     // khi bắt đầu quá trình hòa mạng mesh,quá thời gian time out sẽ reset lại toàn bộ quá trình
//     if (progress_provisioning)
//     {
//         if (timeProgressProvisioning == 0) timeProgressProvisioning = xTaskGetTickCount();
//         if ((xTaskGetTickCount() - timeProgressProvisioning) > TIME_OUT_PROGRESS_PROVISIONING)
//         {
//             log_warning("Time out progress provisioning ble mesh");
//             BLE_Mesh_resetProgressProvisioning();
//         }
//     }
//     // nếu chạy wifi repeater thì không chạy ble mesh
//     if (!infoWifiRepeater.check_wifiRepeater && info_active.checkBleMesh)
//     {
//         // gửi trạng thái mobile connect qua node proxy
//         if ((s_proxy_conect_direct == true) && (count_proxy == 0)) 
//         {
//             BLE_Mesh_notificationStatusProxy(1);
//             count_proxy = 1;
//         }
//         else if ((s_proxy_conect_direct == false) && (count_proxy == 1))
//         {
//             BLE_Mesh_notificationStatusProxy(0);
//             count_proxy = 0;
//         }
//         // nếu node đc xác định là gateway,sẽ gửi check trạng thái alive của các node trong mạng gateway quản lý
//         if (info_provision.state_gateway)
//         {
//             if (gateway_node.stateConnectToServer)
//             {
//                 if (timeCheckNodeAlive == 0) timeCheckNodeAlive = xTaskGetTickCount();
//                 if ((xTaskGetTickCount() - timeCheckNodeAlive) > TIME_CHECK_NODE_ALIVE)
//                 {
//                     // gửi lệnh ping tới các node trong mạng
//                     if (timeReportNodeAlive == 0) 
//                     {
//                         BLE_Mesh_gatewayCheckNodeAlive();
//                         timeReportNodeAlive = xTaskGetTickCount();
//                         if (stateReportNodeAlive == 0) stateReportNodeAlive = 1;
//                     }
//                     // kiểm tra danh sách các node
//                     if (stateReportNodeAlive == 1)
//                     {
//                         if ((xTaskGetTickCount() - timeReportNodeAlive) > TIME_REPORT_NODE_ALIVE)
//                         {
//                             if (BLE_Mesh_checkListNodeGateway()) 
//                             {
//                                 stateReportNodeAlive = 2;
//                                 gateway_node.numberNodeInRoom = 0;
//                                 timeReportNodeAlive = xTaskGetTickCount();
//                             }
//                             else stateReportNodeAlive = 3;
//                         }
//                     }
//                     // nếu trong list node có node là gateway thì sẽ xử lý node gateway
//                     else if (stateReportNodeAlive == 2)
//                     {
//                         if ((xTaskGetTickCount() - timeReportNodeAlive) > TIME_REPORT_NODE_ALIVE)
//                         {
//                             BLE_Mesh_procListNodeGateway();
//                             timeCheckNodeAlive = 0;
//                             timeReportNodeAlive = 0;
//                             stateReportNodeAlive = 0;
//                         }
//                     }
//                     // nếu trong list node không có node gateway thì sẽ check xem có thay đổi không rồi report server
//                     else if (stateReportNodeAlive == 3)
//                     {
//                         BLE_Mesh_reportListNode();
//                         timeCheckNodeAlive = 0;
//                         timeReportNodeAlive = 0;
//                         stateReportNodeAlive = 0;
//                     }
//                 }
//             }
//             // xử lý node gateway
//             // else if (gateway_node.countVoteGateway == 2)
//             // {
//             //     uint8_t set_node = BLE_Mesh_processVoteGateway();
//             //     BLE_Mesh_setGateway(set_node);
//             // }
//         }
//         else
//         {
//             // nếu node đc xác định không phải là gateway,khi có lệnh wifi wake up từ server,nếu node online sẽ báo cáo trạng thái về server
//             if (bleMesh_wifiWakeUp)
//             {
//                 if (needSendStatusWifiWakeUp && g_isMqttConnected)
//                 {
//                     needSendStatusWifiWakeUp = false;
//                     BLE_Mesh_reportStateWakeUp(1, info_provision.element[0]);
//                 }
//                 // khi wifi wake up để OTA,và trạng thái xác nhận từ server chưa kết thúc thì không check điều kiện offline
//                 if ((otaPhase == PHASE_OTA_NONE) && (confirmEndOta_t.state == false))
//                 {
//                     // sau timeout nếu không nhận đc lệnh nào từ server sẽ chuyển sang mode offline
//                     if (timeCheckWifiWakeUp == 0) timeCheckWifiWakeUp = xTaskGetTickCount();
//                     if ((xTaskGetTickCount() - timeCheckWifiWakeUp) > TIME_WIFI_WAKE_UP) 
//                     {
//                         bleMesh_wifiWakeUp = false;
//                         timeCheckWifiWakeUp = 0;
//                         BLE_Mesh_checkConditionStopWifi();
//                         needSendStatusWifiWakeUp = true;
//                     }
//                 }
//             }
//             else if (checkUpdateInfoNormalNode && !needUpdateAllSettingLocal && checkRealTimeLocal())
//             {
//                 // khi wifi wake up để OTA,và trạng thái xác nhận từ server chưa kết thúc thì không check điều kiện offline
//                 if ((otaPhase == PHASE_OTA_NONE) && (confirmEndOta_t.state == false))
//                 {
//                     // sau khi update toàn bộ thông tin cho server, sau timeout node sẽ offline
//                     if (timeUpdateInfoNormalNode == 0) timeUpdateInfoNormalNode = xTaskGetTickCount();
//                     if ((xTaskGetTickCount() - timeUpdateInfoNormalNode) > TIME_UPDATE_INFO_NORMAL_NODE) 
//                     {
//                         checkUpdateInfoNormalNode = false;
//                         BLE_Mesh_checkConditionStopWifi();
//                     }
//                 }
//             }
//             // sau timeout nếu không ping đc đến gateway,node sẽ tự online
//             if (normal_node.stateConnectToGateway) 
//             {
//                 if (timeCheckGatewayAlive == 0) timeCheckGatewayAlive = xTaskGetTickCount();
//                 if ((xTaskGetTickCount() - timeCheckGatewayAlive) > TIME_CHECK_GATEWAY_ALIVE) 
//                 {
//                     normal_node.countPingToGateway++;
//                     timeCheckGatewayAlive = 0;
//                 }
//                 if (normal_node.countPingToGateway == 3) 
//                 {
//                     normal_node.stateConnectToGateway = false;
//                     BLE_Mesh_wifiWakeUp();
//                 }
//             }
//             else 
//             {
//                 // khi wifi wake up để OTA,và trạng thái xác nhận từ server chưa kết thúc thì không set gateway khi time out
//                 if ((otaPhase == PHASE_OTA_NONE) && (confirmEndOta_t.state == false))
//                 {
//                     // sau khi online nếu node kết nối tới server và đã được hòa mạng thì được set làm gateway
//                     if ((getWifiState() == Wifi_State_Got_IP) && g_isMqttConnected && BLE_Mesh_checkNodeProvisioned())
//                     {
//                         info_provision.state_gateway = true;
//                         BLE_Mesh_saveInfoProvision();
//                         log_warning("Set node -> gateway node, when time out connect to gateway");
//                         ESP_resetChip();
//                     }
//                     else timeCheckGatewayAlive = 0;
//                 }
//             }
//         }
//     }
// }

void app_processLedIndication()
{
    if (info_radar.human_detect == true) Out_setLedColor(COLOR_BLUE);
    else Out_setLedColor(COLOR_RED);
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
    uint32_t timeCountHardReset = 0;
    uint32_t timeVoteGateway = 0;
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

        // khi isHardReset = true và checkBleMesh = true thì không chạy config wifi
        if ((isWifiCofg || infoFactoryDefault.checkFactoryDefault) && (!isHardReset && !info_active.checkBleMesh))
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
                retryConnectWhenHaveNewWifi = true;
            }
            // kiểm tra xem mobile có gửi thông tin ssid,password hay không
            if (getInfoWifiMobileToEsp) 
            {
                if (timeOutConfigWifi_20s == 0) timeOutConfigWifi_20s = xTaskGetTickCount();
                if ((xTaskGetTickCount() - timeOutConfigWifi_20s) > TIME_OUT_GET_DATA_WIFI) 
                {
                    log_warning("Timeout Config Wifi 25s, Restart...\n");
                    Wifi_setStateDefault();
                    if (infoFactoryDefault.checkFactoryDefault) GatewayFlash_deleteAllConfig();
                    else if (info_active.bleMesh_bufConfigWifi)
                    {
                        returnConfigWifi = true;
                        GatewayFlash_saveReturnConfigWifi();
                    }
                    // Out_ledFailConnect();
                    ESP_resetChip();
                }
            }
            else if (!infoFactoryDefault.checkFactoryDefault && !returnConfigWifi)
            {
                if((xTaskGetTickCount() - timeOutConfigWifi_2min) > TIME_OUT_CONFIG_WIFI)
                {
                    isWifiCofg = false;
                    log_warning("Timeout Config Wifi 2min, Restart...\n");
                    // sau khi sử dụng bộ đệm để cấu hình lại wifi,nếu không nhận được dữ liệu từ mobile,sau thời gian time out sẽ khôi phục về trạng thái cũ
                    if (info_active.bleMesh_bufConfigWifi)
                    {
                        log_warning("Return Ble Mesh\n");
                        BLE_Mesh_disableBufferConfigWifi();
                    }
                    ESP_resetChip();
                }
            }
        }
        // biến bộ đệm khi chuyển mode để cấu hình wifi
        if (needCheckChangeWifiBuffer && !endProcessBuffer && info_active.bleMesh_bufConfigWifi)
        {
            log_warning("Change Wifi Via Buffer\n");
            GatewayConfig_init();
            needCheckChangeWifiBuffer = false;
        }
        // biến kết thúc bộ đệm khi chuyển mode để cấu hình wifi
        if (endProcessBuffer) 
        {
            endProcessBuffer = false;
            if (info_active.bleMesh_bufConfigWifi)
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
            else if (!isWifiCofg && !returnConfigWifi && !infoFactoryDefault.checkFactoryDefault)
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

        // khi ở mode factory, sau khi thêm thiết bị thành công, set trạng thái mặc định
        if (infoFactoryDefault.checkFactoryDefault && !infoFactoryDefault.checkStateWifiDefault)
        {
            log_warning("Set Mode Default");
            GatewayFlash_setModeDefault();
        }

        // khi có mạng sẽ cập nhật thời gian online,start cron job
        if (countTime_2++ >= 5)
        {
            countTime_2 = 0;
            time(&time_now);
            localtime_r(&time_now, &timeLocal);
            if (timeLocal.tm_year > (2016 - 1900))
            {
                if (cronjobIsStarted == false)
                {
                    myScheduleStart();
                    cronjobIsStarted = true;
                }
            }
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
            // update thông tin version
            MQTT_PublishVersion(HARD_VER, FIRM_VER, COMMON_VER);
            MQTT_PublishInfoModel(1, MODEL_VER_NUMBER);
            // update thông tin wifi
            Wifi_updateInfoWifi();
            // update lại schedule
            myCronJob_reportAllJob();
            // update ble mesh mode
            // BLE_Mesh_reportComMode();
            // update ble mesh gateway
            // BLE_Mesh_reportStateGateway();        
            needUpdateAllSettingLocal = false;
        }

        app_processLedIndication(); // Hàm xử lý Led chỉ thị
        // app_processBleMesh(); // Hàm xử lý BLE Mesh

        vTaskDelay(TIME_DELAY_TASK/portTICK_PERIOD_MS);
    }
}

/*******************************************************************************
 * Application Initialize
 ******************************************************************************/
void Application_Initialize()
{
    if (!begin_active_device || !end_active_device) timerActiveDeviceStart();
    // khi chạy ble mesh thì không chạy ble
    if (info_active.checkBleMesh) BLE_Mesh_startControlMode();
    else BLE_startBleControlMode();
    Wifi_start();
    printDataSwitch();
    xTaskCreatePinnedToCore(app_taskCommon, "app_taskCommon", 6*1024, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
}

/*******************************************************************************
 * Main App
 ******************************************************************************/
void app_main()
{
    Flash_Initialize();
    GPIO_Initialize();
    Radar_Initialize();
    Wifi_Initialize();
    MQTT_Initialize();
    Date_Time_Initialize();
    Schedule_Initialize(); 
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