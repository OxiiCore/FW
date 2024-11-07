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
#include "UART_Handler.h"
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
#include "MKP_W_Protocol.h"
// #include "BLE_Mesh_handler.h"
#define TAG "Main App"
#ifndef DISABLE_LOG_I
#define MAIN_LOG_INFO_ON
#endif
#ifdef MAIN_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#endif
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
extern SemaphoreHandle_t smpRmt;
extern EventGroupHandle_t wifi_event_group;
uint8_t g_registerStatus = NOT_REGISTER;
char g_macDevice[6];
char g_product_Id[PRODUCT_ID_LEN];
char g_password[PASSWORD_LEN] = HTTP_PWD;
extern bool g_enTest;
extern bool isWifiCofg;
extern bool needSendFirmVer;
extern bool needSendFirmVerMqtt; 
extern bool g_isMqttConnected;
extern bool g_newInfoWifiPass;
extern uint16_t mcuFirmVer;
extern bool irRecording;
extern bool irSending;
extern bool isRmtInRx;;
extern bool isLearningIr;
extern uint8_t isIrIdSetting;
extern bool needStopRecordToSend; 
extern icon_enale_t iconEnable;
uint16_t beaconMajor_WifiState = 1000;
uint16_t beaconMinor_DataWifiState = 0;
extern uint32_t _power_multiplier;
extern dataInfoWifiRepeater_t infoWifiRepeater;
extern ConfirmEndOta ConfirmEndOta_t;
extern bool checkStateOtaEsp;
extern bool endProcessBuffer;
extern bool checkEndCmdIR;
extern bool confirmBleStart;
extern bool state_bleWifi;
extern dataInfoWifiDisconnect infoWifiDisconnect;
extern uint8_t beginTestCalib;
extern uint32_t timePowerCalibTestJig;
extern bool startCalib;
bool begin_active_device = false, end_active_device = false;
bool needUpdateWifiInfo = true;
bool needUpdateDataActived = true;
bool needUpdateCronJobSetting = true;
bool needUpdateIrLocalSetting = true;
bool needCheckVersionEspOTA = true;
bool needCheckChangeWifiBuffer = true;
bool needCheckStateEndOta = true;
bool needCheckTimeOutWifDisconnect = true;
bool getInfoWifiMobileToEsp = false;
bool returnConfigWifi = false;
bool isIrTestFactory = true;
bool time_waitConnect = false;
bool waitScanWifiComplete = true;
wifi_config_t getDataCfgWifi;

typedef enum 
{
    STATE_IR_NONE = 0,
    STATE_IR_RX,
    STATE_IR_TX,
    STATE_IX_MAX
} ir_state_t;
ir_state_t irState = STATE_IR_NONE;
RingbufHandle_t rb = NULL;
uint16_t timeoutCnt = 0;
#define TIME_TASK_IR 200

void checkDataSwitch()
{
    esp_wifi_get_config(ESP_IF_WIFI_STA, &getDataCfgWifi);
    printf("Model: %d,Name: %s,ID: %s,PW: %s,Power_Calib: %d\n", MODEL_VER_NUMBER, MODEL_NAME, g_product_Id, g_password, _power_multiplier);
    printf("Version_String: %s,Common_Ver: %d,Firmware_Ver: %d,Hardware_Ver: %d\n", VER_STRING, COMMON_VER, FIRM_VER, HARD_VER);
    printf("Wifi_Station_Name: %s,Wifi_Station_Password: %s\n", getDataCfgWifi.sta.ssid, getDataCfgWifi.sta.password);
}

void app_irTask()
{
    switch (irState)
    {
        case STATE_IR_NONE:
        {
            //get RMT RX ringbuffer
            if(rmt_get_ringbuf_handle(RMT_RX_CHANNEL, &rb) == ESP_OK) //rb tro den ringbuf da creat o rmt_driver_install
            {
                irState = STATE_IR_RX;
                printf("change to IR RX\n");
                rmt_rx_start(RMT_RX_CHANNEL, 1);
                irRecording = true;
            }
            vTaskDelay(TIME_TASK_IR/portTICK_PERIOD_MS);
            break;
        }
        case STATE_IR_RX:
        {
            size_t rx_size = 0;
            //try to receive data from ringbuffer.
            //RMT driver will push all the data it receives to its ringbuffer.
            //We just need to parse the value and return the spaces of ringbuffer.
            rmt_item32_t* item = (rmt_item32_t*) xRingbufferReceive(rb, &rx_size, TIME_TASK_IR/portTICK_PERIOD_MS); //ringbuffer luu theo byte
            raw_pul_t raw_test = {NULL, 0};
            if(item) 
            {
                printf("RMT RX: size %d\n",rx_size/2);
                if(rx_size/2 <= 10)
                {
                    printf("ignore for noise\n");
                    vRingbufferReturnItem(rb, (void*) item);
                    break;
                }
                raw_test.len = 0;    
                raw_test.buf = (uint16_t*)malloc(sizeof(uint16_t)*MAX_PULSE_U16_LEN_BUFFER); 
                if(raw_test.buf == NULL)    
                {
                    log_error("pulse ir malloc fail");
                    vRingbufferReturnItem(rb, (void*) item);
                    break;
                }

                for(int i = 0; i< rx_size/4; i++)
                {
                    uint16_t mark_us = 0, space_us = 0;
                    mark_us = (uint32_t)(item[i].duration0) * 10 / RMT_TICK_10_US;
                    space_us = (uint32_t)(item[i].duration1) * 10 / RMT_TICK_10_US;

                    if(isLearningIr || isIrIdSetting)
                    {
                        printf("item %4d: +%5d, -%5d\n",i,mark_us, space_us);
                    }
                    if(rx_size/2 > MAX_PULSE_U16_LEN_BUFFER)
                    {
                        
                        continue;
                    }
                    raw_test.buf[raw_test.len] = mark_us;
                    raw_test.buf[raw_test.len +1] = space_us;
                    raw_test.len += 2; 
                }
                //after parsing the data, return spaces to ringbuffer.
                vRingbufferReturnItem(rb, (void*) item);
                if(raw_test.len > 10)
                {
                    irDecodeData_t decode = irRemoteLib_decodeTest((uint16_t*)raw_test.buf, raw_test.len);
                    // mode test IR,dùng để test cho jig,không chạy mode này khi hoạt động bình thường
                    // remoteControl_testFactory((uint16_t*)raw_test.buf, raw_test.len);
                    if (decode.decode_type == NEC_LIKE)
                    {
                        if (decode.value == 0x1A2B3C4D)
                        {
                            printf("IR Test OK\n");
                            char testBufSend[50] = "";
                            sprintf(testBufSend,"[IR_TEST,PASS]$");
                            UART_sendRightNow(testBufSend);
                        }
                        else
                        {
                            log_error("IR Test Fail");
                            UART_sendRightNow("[IR_TEST,FAIL]$");
                        }
                    }
                    else
                    {
                        log_error("IR Test Fail");
                        UART_sendRightNow("[IR_TEST,FAIL]$");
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
                if(needStopRecordToSend)
                {
                    IRrecord_stop();
                    irRecording = false;
                    irState = STATE_IR_TX;
                    needStopRecordToSend = false;
                    break;
                }
            }
            break;
        }
        case STATE_IR_TX:
        {
            if(irSending)
            {
                for(int i = 0; i < 5; i++)
                {
                    Out_setLedIdx(LED_STATUS_IR, 1);
                    vTaskDelay(50/portTICK_PERIOD_MS);
                    Out_setLedIdx(LED_STATUS_IR, 0);
                    vTaskDelay(50/portTICK_PERIOD_MS);
                }
                irSending = false;
            }
            //get RMT RX ringbuffer
            if(rmt_get_ringbuf_handle(RMT_RX_CHANNEL, &rb) == ESP_OK) //rb tro den ringbuf da creat o rmt_driver_install
            {
                printf("change to IR RX\n");
                irState = STATE_IR_RX;
                rmt_rx_start(RMT_RX_CHANNEL, 1);
                irRecording = true;
                checkEndCmdIR = true;
            }
            vTaskDelay(TIME_TASK_IR/portTICK_PERIOD_MS);
            break;
        }
        default:
            break;
    }
}

void printResetReason()
{
    printf("Reset reason is: [%d] \n", rtc_get_reset_reason(0));
}

void app_taskCommon(void *arg)
{
    irRemoteLib_registerFuncHardwareIrSend(IRSender_sendRaw);
    irRemoteLib_initReveive();
    uartVoice_sendLockTouch(1);
    vTaskDelay(200/ portTICK_RATE_MS);
    uartVoice_sendSwitchState(1, 0);
    while(1)
    {
        Out_ledTestJig();

        if(startCalib && (beginTestCalib == 1))
        {
            if ((xTaskGetTickCount() - timePowerCalibTestJig) > TIME_CALIB)
            {
                printf("Time Out Start Calib\n");
                beginTestCalib = 2;
                uartVoice_sendSwitchState(1, 0);
            }
        }
                
        app_irTask(); // Hàm xử lý IR
    }
}

void app_start()
{
    // if ((!begin_active_device) || (!end_active_device)) timerActiveDeviceStart();
    // if (!infoWifiRepeater.check_wifiRepeater) 
    // {
        // BLE_startBleControlMode(); // khi chạy mode wifi repeater thì không chạy BLE
        // Wifi_start();
    // }
    // else Wifi_startWifiRepeaterMode();
    IRrecord_start();
    timerIrTestFactoryStart();
    checkDataSwitch();
    xTaskCreate(app_taskCommon,"appTask", 5*1024, NULL, 3, NULL);
}

extern "C" {
    void app_main();
}


void app_main()
{
    FlashHandler_init();
    // printResetReason();
    Out_initAllOutput();
    UART_Init();
    UartVoice_Init();
    // if (!infoWifiRepeater.check_wifiRepeater) 
    // {
        // Wifi_init();
        // setProductId_defaultMac(); // set ProductId theo SN mạch ở nhà máy
    // }
    FlashHandle_initInfoPwd();
    // myCronJob_init();
    // voiceAuto_init();
    // MQTT_Init();
    // initDateTime();  
    rmtDriver_receive();
    // irDecode_Init();
    app_start();

    while (1)
    {
        printf("Free heap: %d bytes\n", xPortGetFreeHeapSize());
        vTaskDelay(5000/ portTICK_RATE_MS);
    }
    /*******************************End_Code*******************************/

    return;
}

