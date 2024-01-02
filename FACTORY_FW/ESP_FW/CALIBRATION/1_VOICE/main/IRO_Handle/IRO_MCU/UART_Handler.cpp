#include "MqttHandler.h"
#include "OutputControl.h"
#include "UART_Handler.h"
#include <stdlib.h>
#include "freertos/queue.h"
#include "driver/uart.h"
#include "MKP_W_Protocol.h"
#include "Gateway_config.h"
#include "BleControl.h"
#include "freertos/queue.h"
#include "HTG_Utility.h"
#include "Wifi_handler.h"
#include "WatchDog.h"
#include "FlashHandler.h"
#include "BLD_mcu.h"
#include "HttpHandler.h"
#include "IroControl.h"
#include "BLE_handler.h"
#include "UartVoice.h"
#include "BLD_mcuVoice.h"
#include "hlw8012.h"
#include "remoteControl.h"
#include "FlashHandler.h"
#ifndef DISABLE_LOG_ALL
#define UART_LOG_ON
#endif

#ifdef UART_LOG_ON
#define log_info(format, ...) ESP_LOGI("UART Handler", format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#endif
#define PATTERN_CHR_NUM (3) /*!< Set the number of consecutive and identical characters received by receiver which defines a UART pattern*/
#define BUF_SIZE (512)
#define RD_BUF_SIZE (BUF_SIZE)

#define MAX_LEN_CMD_NAME (30)
#define MAX_NUM_CMD (20)
#define MAX_NUM_STR (2) //chi tach duoc thanh 2 chuoi ngan cach boi 1 ki tu ','
QueueHandle_t uart2_queue;
uint8_t *dtmpBufferUart = NULL;
TaskHandle_t uartRxTaskHandle = NULL;
static bool uartActive = false;
typedef void (*cmd_ptr_function)(uint8_t *);
/*****************************************************************************************************************************************/
bool g_enTest = false;
bool g_registerOk = false;
bool state_bleWifi = false;
extern bool needSendFirmVer;
extern bool needSendFirmVerMqtt;
extern char g_product_Id[PRODUCT_ID_LEN];
extern char g_password[PASSWORD_LEN];
extern uint8_t g_registerStatus;
extern uint16_t mcuFirmVer;
uint32_t timeCheckBldPin = 0;

typedef struct
{
    const char *cmd_name;
    cmd_ptr_function ptr_fun;
} command_packet_t;

void UART_handleBeginTest(uint8_t* data_in);
void UART_handleEndTest(uint8_t* data_in);
void UART_handleEraseFlash(uint8_t* data_in);
void UART_handleModelInfo(uint8_t* data_in);
void UART_handleSetId(uint8_t* data_in);
void UART_handleGetId(uint8_t* data_in);
void UART_handleBleWifi(uint8_t* data_in);
void UART_handleIrTest(uint8_t* data_in);
void UART_handleStartCalib(uint8_t* data_in);
void UART_handleStopCalib(uint8_t* data_in);
void UART_handleSetPowerCalib(uint8_t* data_in);
void UART_handleGetPowerCalib(uint8_t* data_in);
void UART_handleGetMeansure(uint8_t* data_in);
void UART_handleResetIoMsp(uint8_t* data_in);
void UART_handleGetIoMsp(uint8_t* data_in);
void UART_handleScanWifi(uint8_t* data_in);
void UART_handleSetTimeCalib(uint8_t* data_in);
void UART_handleTestReset(uint8_t* data_in);

command_packet_t cmd_user[MAX_NUM_CMD] =
{
    //for test jig, no need respone, retry
    {"BEGIN_TEST", UART_handleBeginTest},
    {"END_TEST", UART_handleEndTest},
    {"ERASE_FLASH", UART_handleEraseFlash},
    {"MODEL_INFO", UART_handleModelInfo},
    {"SET_ID",UART_handleSetId},
    {"GET_ID",UART_handleGetId},
    {"BLE_WIFI",UART_handleBleWifi},
    {"IR_TEST",UART_handleIrTest},
    {"START_CALIB",UART_handleStartCalib},
    {"STOP_CALIB",UART_handleStopCalib},
    {"SET_POWER",UART_handleSetPowerCalib},
    {"GET_POWER",UART_handleGetPowerCalib},
    {"GET_MS",UART_handleGetMeansure},
    {"RESET_IO_MSP", UART_handleResetIoMsp},
    {"GET_IO_MSP", UART_handleGetIoMsp},
    {"SCAN_WIFI", UART_handleScanWifi},
    {"SET_TIME_CALIB", UART_handleSetTimeCalib},
    {"RQS_RESET",UART_handleTestReset},
};

void UART_handleBeginTest(uint8_t* data_in)
{
    // g_enTest = true;
    // printf("Begin Mode Test Jig\n");
    // UART_sendRightNow("[BEGIN_TEST,PASS]$");
}

void UART_handleEndTest(uint8_t* data_in)
{
    // UART_handleEndTestOK();
}

void UART_handleEraseFlash(uint8_t* data_in)
{
    // if (g_enTest)
    // {
    //     if (FlashHandler_eraseNvs()) UART_sendRightNow("[ERASE_FLASH,PASS]$");
    //     else 
    //     {
    //         UART_sendRightNow("[ERASE_FLASH,FAIL]$");
    //         UART_handleEndTestNG();
    //     }
    // }
}

void UART_handleModelInfo(uint8_t* data_in)
{
//     if (g_enTest)
//     {
//         char buf[100] = "";
//         printf("Model: %d,Name: %s,FW_Ver: %d,Hard_Ver: %d\n", MODEL_VER_NUMBER, MODEL_NAME, FIRM_VER, HARD_VER);
//         sprintf(buf,"[ESP_INFO,%d,%d,%d,PASS]$", MODEL_VER_NUMBER, FIRM_VER, HARD_VER);
//         vTaskDelay(200/ portTICK_RATE_MS);
//         UART_sendRightNow(buf);
//         vTaskDelay(200/ portTICK_RATE_MS);
//         uartVoice_sendMeassage("[MCU2_INFO,1]");
//         vTaskDelay(200/ portTICK_RATE_MS);
// #if ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_4_NUT_VER2) || (MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_1_NUT_VER2))
//         uartVoice_sendMeassage("[MCU_INFO,1]");
// #endif
//     }
}

// [SET_ID,<SN>:<PW>]
void UART_handleSetId(uint8_t* data_in)
{
    // if (g_enTest) 
    // {
    //     char buf[100] = "";
    //     char* p_id = NULL;char* p_pw = NULL;
    //     p_id = strtok((char*)data_in,":");
    //     if(p_id == NULL)
    //     {
    //         UART_sendRightNow("[SET_ID,FAIL]$");
    //         UART_handleEndTestNG();
    //         return;
    //     }
    //     p_pw = strtok(NULL,",");
    //     if(p_pw == NULL)
    //     {
    //         UART_sendRightNow("[SET_ID,FAIL]$"); 
    //         UART_handleEndTestNG();
    //         return;
    //     }

    //     strcpy(g_password,p_pw);
    //     strcpy(g_product_Id,p_id);

    //     if (FlashHandler_saveDeviceInfoInStore() == true)
    //     {
    //         printf("SN: %s,PW: %s\n", g_product_Id, g_password);
    //         sprintf(buf,"[SET_ID,%s:%s,PASS]$", g_product_Id, g_password);
    //         UART_sendRightNow(buf);
    //     }
    //     else
    //     {
    //         UART_sendRightNow("[SET_ID,FAIL]$"); 
    //         UART_handleEndTestNG();
    //         return;
    //     }
    // }
}

void UART_handleGetId(uint8_t* data_in)
{
    // if (g_enTest)
    // {
    //     char buf[100] = "";
    //     printf("SN: %s,PW: %s\n", g_product_Id, g_password);
    //     sprintf(buf,"[GET_ID,%s:%s,PASS]$", g_product_Id, g_password);
    //     UART_sendRightNow(buf);
    // }
}

// [BLE_WIFI,<SSID>:<PW>]
char g_ssid_test[32] = "", g_password_test[32] = "";
void UART_handleBleWifi(uint8_t* data_in)
{
    // if (g_enTest)
    // {
    //     char* p_ssid = NULL;char* p_pw = NULL;
    //     p_ssid = strtok((char*)data_in,":");
    //     if(p_ssid == NULL)
    //     {
    //         UART_sendRightNow("[BLE_WIFI,FAIL]$"); 
    //         UART_handleEndTestNG();
    //         return;
    //     }
    //     p_pw = strtok(NULL,",");
    //     if(p_pw == NULL)
    //     {
    //         UART_sendRightNow("[BLE_WIFI,FAIL]$"); 
    //         UART_handleEndTestNG();
    //         return;
    //     }

    //     strcpy(g_ssid_test,p_ssid);
    //     strcpy(g_password_test,p_pw);
    //     printf("SSID: %s,PW: %s\n",g_ssid_test, g_password_test);
    //     Wifi_testJig(g_ssid_test, g_password_test);
    // }
}

extern char irStringMac[30];
extern char g_macDevice[6];
uint64_t dataIrTestJig = 0;
bool beginTestIr = false;
void UART_handleIrTest(uint8_t* data_in)
{
    // if (g_enTest)
    // {
    //     beginTestIr = true;
    //     char* ptok = NULL;
    //     ptok = strtok((char*)data_in,",");
    //     if(ptok == NULL) 
    //     {
    //         beginTestIr = false;
    //         UART_sendRightNow("[IR_TEST,FAIL]$");
    //         UART_handleEndTestNG();
    //         return;
    //     }    
    //     else if(atoi(ptok) != 1)
    //     {
    //         beginTestIr = false;
    //         UART_sendRightNow("[IR_TEST,FAIL]$");
    //         UART_handleEndTestNG();
    //         return;
    //     }
    //     else 
    //     {
    //         sprintf(irStringMac, "0x%X%X%X%X", g_macDevice[1], g_macDevice[2], g_macDevice[3], g_macDevice[4]);
    //         dataIrTestJig = strtoull(irStringMac, NULL, 0);
    //         printf("Data IR String Mac: 0x%llX\n", dataIrTestJig);
    //         //test send IR, receive later and check it is same sent one
    //         remoteControl_sendDataForTestIr();
    //     }
    // }
}

uint32_t timePowerCalibTestJig = 0;
uint8_t beginTestCalib = 0;
bool startCalib = false;
void UART_handleStartCalib(uint8_t* data_in)
{
    startCalib = true;

    if ((startCalib == true) && (beginTestCalib == 0))
    {
        printf("Start Mode Calib\n");
        uartVoice_sendConfirmEnergy(1);
        vTaskDelay(1000/ portTICK_RATE_MS);
        uartVoice_sendSwitchState(1, 1);
        beginTestCalib = 1;
        if (timePowerCalibTestJig == 0) timePowerCalibTestJig = xTaskGetTickCount();
    }
}

void UART_handleStopCalib(uint8_t* data_in)
{
    printf("Stop Mode Calib\n");
    beginTestCalib = 0;
    timePowerCalibTestJig = 0;
    startCalib = false;
    uartVoice_sendSwitchState(1, 0);
    UART_sendRightNow("[STOP_CALIB,PASS]$");
}

// [SET_CALIB,<POWER>,1]
extern uint32_t _power_multiplier;
extern uint32_t wh_calib;
void UART_handleSetPowerCalib(uint8_t* data_in)
{
    if (!startCalib) 
    {
        char buf[100] = "";
        char* p_power = NULL;
        uint32_t power_calib = 0;
        uint32_t _power_multiplier_calib = 0;
        p_power = strtok((char*)data_in,",");
        if(p_power == NULL || (atoi(p_power) <= 0))
        {
            UART_sendRightNow("[SET_POWER,FAIL]$");
            return;
        }
        power_calib = (uint32_t)atoi(p_power);
        if (wh_calib <= 0)
        {
            UART_sendRightNow("[SET_POWER,FAIL]$");
            return;
        }
        else {
            printf("\n\r power_calib: %u, wh_calib: %u, _power_multiplier: %u\n\n", power_calib, wh_calib, _power_multiplier);
            _power_multiplier_calib = (uint32_t)((uint64_t)power_calib * _power_multiplier / wh_calib);
            if ((_power_multiplier_calib < LOWER_SPEC_CALIB) || (_power_multiplier_calib > UPPER_SPEC_CALIB))
            {
                printf("Power Multiplier Over Spec\n");
                UART_sendRightNow("[SET_POWER,FAIL]$");
                return;
            }
        }

        _power_multiplier = _power_multiplier_calib;
        printf("\n\r New Power Multiplier: %u\n\n", _power_multiplier);
        if (FlashHandler_savePowerMutiplier() == true)
        {
            sprintf(buf,"[SET_POWER,%u,PASS]$", _power_multiplier);
            UART_sendRightNow(buf);
        }
        else
        {
            UART_sendRightNow("[SET_POWER,FAIL]$"); 
            return;
        }
    }
    else 
    {
        printf("Calib Is Running\n");
        UART_sendRightNow("[SET_POWER,FAIL]$");
    }
}

void UART_handleGetPowerCalib(uint8_t* data_in)
{
    if (!startCalib)
    {
        char buf[100] = "";
        printf("Power Multiplier: %u\n", _power_multiplier);
        sprintf(buf,"[GET_POWER,%u,PASS]$", _power_multiplier);
        UART_sendRightNow(buf);
    }
    else 
    {
        printf("Calib Is Running\n");
        UART_sendRightNow("[GET_POWER,FAIL]$");
    }
}

void UART_handleGetMeansure(uint8_t* data_in)
{
    if (!startCalib)
    {
        char buf[100] = "";
        printf("wh_calib: %u\n", wh_calib);
        sprintf(buf,"[GET_MS,%u,PASS]$", wh_calib);
        UART_sendRightNow(buf);
    }
    else 
    {
        printf("Calib Is Running\n");
        UART_sendRightNow("[GET_MS,FAIL]$");
    }
}

void UART_SendVoiceCmd(uint16_t cmdIndex)
{
    // if (g_enTest) 
    // {
    //     if (startCalib) 
    //     {
    //         printf("Calib Power Is Running,Don't Send Command\n");
    //         return;
    //     }
    //     if ((cmdIndex == 0) ||(cmdIndex == 3) || (cmdIndex == 4))
    //     {
	//         char buf_data[50] = "";
	//         sprintf(buf_data, "[VOICE_CMD,%s]$", (cmdIndex == 0 ? "O_XIN" : (cmdIndex == 3 ? "BAT_DEN_LEN" : "TAT_DEN_DI")));
	//         UART_sendRightNow(buf_data);   
    //     }
    //     else
    //     {
    //         char buf_data[30] = "";
	//         sprintf(buf_data, "[VOICE_CMD,FAIL]$");
	//         UART_sendRightNow(buf_data);
    //     }
    // }
}

void UART_handleResetIoMsp(uint8_t* data_in)
{
    // if (g_enTest)
    // {
    //     uartVoice_sendSwitchState(1, 0);
    // }
}

void UART_handleGetIoMsp(uint8_t* data_in)
{
    // if (g_enTest)
    // {
    //     uartVoice_needUpdateAllParam();
    // }
}

extern bool isWifiCofg;
extern uint16_t startScanWifi;
bool beginScanWifi = false;
void UART_handleScanWifi(uint8_t* data_in)
{
    // if (beginScanWifi) 
    // {
    //     printf("Scan Wifi Is Running,Don't Run Scan\n");
    //     return;
    // }
    // if (g_enTest)
    // {
    //     isWifiCofg = true;
    //     startScanWifi = 0;
    // }
}

extern uint32_t time_calib;
void UART_handleSetTimeCalib(uint8_t* data_in)
{
    if (!startCalib) 
    {
        char buf[100] = "";
        char* p_timeCalib = NULL;
        p_timeCalib = strtok((char*)data_in,",");
        if(p_timeCalib == NULL || (atoi(p_timeCalib) <= 0))
        {
            UART_sendRightNow("[SET_TIME_CALIB,FAIL]$");
            return;
        }
        else 
        {
            time_calib = (uint32_t)atoi(p_timeCalib);
            printf("\n\r time_calib: %u minutes\n\n", (time_calib * 10));
            sprintf(buf,"[SET_TIME_CALIB,%u,PASS]$", (time_calib * 10));
            UART_sendRightNow(buf);
        }
    }
    else
    {
        printf("Calib Is Running\n");
        UART_sendRightNow("[SET_TIME_CALIB,FAIL]$");
    }
}

void UART_handleTestReset(uint8_t* data_in)
{
    // esp_restart();
}

void UART_handleEndTestNG()
{
    // g_enTest = false;
    // printf("End Test: Fail\n");
    // UART_sendRightNow("[END_TEST,FAIL]$");
    // Out_setLedColor(COLOR_NONE);
}

void UART_handleEndTestOK()
{
    // g_enTest = false;
    // printf("End Test: OK\n");
    // UART_sendRightNow("[END_TEST,PASS]$");
    // Out_setLedColor(COLOR_NONE);
}

void UART_sendToQueueToSend(char* buf)
{
    UART_SendCmd(buf);
}

void UART_sendRightNow(char* buf)
{
    UART_SendCmd(buf);
}

void UART_Init()
{
    const uart_config_t uart_config = {
        .baud_rate = 56000,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE};
    uart_param_config(UART_NUM_2, &uart_config);
    uart_set_pin(UART_NUM_2, TXD_PIN, RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    // We won't use a buffer for sending data.
    uart_driver_install(UART_NUM_2, BUF_SIZE * 2, BUF_SIZE * 2, 10, &uart2_queue, 0);
    //uart_driver_install(EX_UART_NUM, BUF_SIZE * 2, BUF_SIZE * 2, 20, &uart0_queue, 0);
    //Set uart pattern detect function.
    //uart_enable_pattern_det_intr(UART_NUM_2, '+', PATTERN_CHR_NUM, 10000, 10, 10);
    //Reset the pattern queue length to record at most 20 pattern positions.
    //uart_pattern_queue_reset(UART_NUM_2, 20);

    uartActive = true;

    UART_SendCmd("[RQS_RESET,PASS]$");
    UART_CreateReceiveTask();
}

void UART_SendCmd(char *command)
{
    if(!uartActive)
    {
        return;
    }
    const int len = strlen(command);
    //Out_setDTE(1); //enable send mode 485
    const int txBytes = uart_write_bytes(UART_NUM_2, command, len);
    //vTaskDelay(15/portTICK_RATE_MS);

    //Out_setDTE(0); //enable receive mode 485
    printf("\n\r Wrote %d bytes: %s\n\n", txBytes, command);
}

void UART_ProcessCmd(uint8_t *data_rcv, uint16_t length)
{
    uint8_t *buf_data_in = (uint8_t *)malloc(length);
    memcpy(buf_data_in, data_rcv, length);
    uint16_t i = 0;

    uint8_t *ptr_arr[MAX_NUM_STR] = {NULL, NULL};
    uint8_t num_ptr = 0;

    if ((buf_data_in[0] == '[') && (buf_data_in[length - 1] == ']'))
    {
        ptr_arr[num_ptr] = buf_data_in + 1; //bo qua '['
        while (i < length)
        {
            if (buf_data_in[i] == ',')
            {

                num_ptr++;
                if (num_ptr == MAX_NUM_STR)
                    break;
                buf_data_in[i] = '\0'; //','-> '\0'
                ptr_arr[num_ptr] = buf_data_in + i + 1;
            }
            i++;
        }
        buf_data_in[length - 1] = '\0';
        uint8_t num_cmd = 0;
        if (ptr_arr[1] != NULL)
            log_info("cmd: %s   value: %s", (const char *)ptr_arr[0], (const char *)ptr_arr[1]);
        for (num_cmd = 0; num_cmd < MAX_NUM_CMD; num_cmd++)
        {
            if (strcmp((const char *)ptr_arr[0], cmd_user[num_cmd].cmd_name) == 0)
            {
                cmd_user[num_cmd].ptr_fun(ptr_arr[1]);
                break;
            }
        }
    }
    free(buf_data_in);
}

static void rx_task(void *pvParameter)
{
    uart_event_t event;
    for (;;)
    {
        //Waiting for UART event.
        if (xQueueReceive(uart2_queue, (void *)&event, (portTickType)portMAX_DELAY))
        { //portMAX_DELAY: block den khi nhan dc thi thoi
            bzero(dtmpBufferUart, RD_BUF_SIZE);
            //ESP_LOGI(TAG, "uart[%d] event:", EX_UART_NUM);
            switch (event.type)
            {
            //Event of UART receving data
            case UART_DATA:
                uart_read_bytes(UART_NUM_2, dtmpBufferUart, event.size, portMAX_DELAY);
                dtmpBufferUart[event.size] = '\0';
                printf("Receive %d byte: %s\n", event.size, (const char *)dtmpBufferUart);
                //uart_write_bytes(UART_NUM_2, (const char*) dtmp, event.size);
                UART_ProcessCmd(dtmpBufferUart, event.size);
                break;
            //Event of HW FIFO overflow detected
            case UART_FIFO_OVF:
                uart_flush_input(UART_NUM_2);
                xQueueReset(uart2_queue);
                break;
            //Event of UART ring buffer full
            case UART_BUFFER_FULL:
                uart_flush_input(UART_NUM_2);
                xQueueReset(uart2_queue);
                break;
            //Others
            default:
                //ESP_LOGI(TAG, "uart event type: %d", event.type);
                break;
            }
        }
    }
}

void UART_CreateReceiveTask()
{
    dtmpBufferUart = (uint8_t*)malloc(RD_BUF_SIZE);
    if(dtmpBufferUart == NULL)
    {
        log_info("dtmpBufferUart malloc fail, so release driver");
        uart_driver_delete(UART_NUM_2);
        uartActive = false;
        return;
    }
    xTaskCreate(rx_task, "uart_rx_task", 6 * 1024, NULL, 5, &uartRxTaskHandle);
    if(uartRxTaskHandle == NULL)
    {
        log_info("UART rx task create fail, so release driver");
        free(dtmpBufferUart);
        uart_driver_delete(UART_NUM_2);
        uartActive = false;
    }
}

void UART_releaseUart()
{
    if(uartActive)
    {
        vTaskDelete(uartRxTaskHandle);
        uart_driver_delete(UART_NUM_2);
        free(dtmpBufferUart);
        log_info("UART rx task release done");
        uartActive = false;
    }
}