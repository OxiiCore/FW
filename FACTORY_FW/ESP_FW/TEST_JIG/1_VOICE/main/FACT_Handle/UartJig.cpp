/**
 ******************************************************************************
 * @file    UartJig.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "UartJig.h"
#include "OutputControl.h"
#include "UartTouch.h"
#include "UartVoice.h"
#include "FlashHandler.h"
#include "Wifi_handler.h"
#include "remoteControl.h"
#include "BLE_handler.h"
#include "BLE_Mesh_handler.h"
#include "Global.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Uart_Jig"

#ifndef DISABLE_LOG_ALL
#define UART_JIG_LOG_INFO_ON
#endif

#ifdef UART_JIG_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define BUF_SIZE            (512)
#define RD_BUF_SIZE         (BUF_SIZE)

#define MAX_LEN_CMD_NAME    (30)
#define MAX_NUM_CMD         (20)
#define MAX_NUM_STR         (2)

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool needSendFirmVer;
extern bool needSendFirmVerMqtt;
extern bool isWifiCofg;
extern char g_product_Id[PRODUCT_ID_LEN];
extern char g_password[PASSWORD_LEN];
extern char irStringMac[30];
extern char g_macDevice[6];
extern uint8_t g_registerStatus;
extern uint16_t mcuFirmVer;
extern uint16_t startScanWifi;
extern uint32_t _power_multiplier;
extern uint32_t ws_calib;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef void (*cmd_ptr_function)(uint8_t *);

typedef struct
{
    const char *cmd_name;
    cmd_ptr_function ptr_fun;
} command_packet_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool g_enTest = false;
bool g_registerOk = false;
bool beginTestIr = false;
bool startCalib = false;
bool beginScanWifi = false;
static bool uartActive = false;
char g_ssid_test[32] = "", g_password_test[32] = "";
uint8_t *dtmpBufferUart = NULL;
uint8_t beginTestCalib = 0;
uint32_t timePowerCalibTestJig = 0;
uint64_t dataIrTestJig = 0;
QueueHandle_t uart2_queue;
TaskHandle_t uartRxTaskHandle = NULL;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void Uart_handleBeginTest(uint8_t* data_in);
void Uart_handleEndTest(uint8_t* data_in);
void Uart_handleEraseFlash(uint8_t* data_in);
void Uart_handleModelInfo(uint8_t* data_in);
void Uart_handleSetId(uint8_t* data_in);
void Uart_handleGetId(uint8_t* data_in);
void Uart_handleBleWifi(uint8_t* data_in);
void Uart_handleIrTest(uint8_t* data_in);
void Uart_handleStartCalib(uint8_t* data_in);
void Uart_handleStopCalib(uint8_t* data_in);
void Uart_handleSetPowerCalib(uint8_t* data_in);
void Uart_handleGetPowerCalib(uint8_t* data_in);
void Uart_handleResetIoMsp(uint8_t* data_in);
void Uart_handleGetIoMsp(uint8_t* data_in);
void Uart_handleScanWifi(uint8_t* data_in);
void Uart_handleTestReset(uint8_t* data_in);
void Uart_handleRstBleMesh(uint8_t* data_in);
void Uart_handleTestBleMesh(uint8_t* data_in);

/*******************************************************************************
 * Command
 ******************************************************************************/
command_packet_t cmd_user[MAX_NUM_CMD] =
{
    {"BEGIN_TEST", Uart_handleBeginTest},
    {"END_TEST", Uart_handleEndTest},
    {"ERASE_FLASH", Uart_handleEraseFlash},
    {"MODEL_INFO", Uart_handleModelInfo},
    {"SET_ID", Uart_handleSetId},
    {"GET_ID", Uart_handleGetId},
    {"BLE_WIFI", Uart_handleBleWifi},
    {"IR_TEST", Uart_handleIrTest},
    {"START_CALIB", Uart_handleStartCalib},
    {"STOP_CALIB", Uart_handleStopCalib},
    {"SET_POWER", Uart_handleSetPowerCalib},
    {"GET_POWER", Uart_handleGetPowerCalib},
    {"RESET_IO_MSP", Uart_handleResetIoMsp},
    {"GET_IO_MSP", Uart_handleGetIoMsp},
    {"SCAN_WIFI", Uart_handleScanWifi},
    {"RQS_RESET", Uart_handleTestReset},
    {"RST_BLE_MESH", Uart_handleRstBleMesh},
    {"TEST_BLE_MESH", Uart_handleTestBleMesh},
};

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void Uart_handleBeginTest(uint8_t* data_in)
{
    g_enTest = true;
    printf("Begin Mode Test Jig\n");
    Uart_sendRightNow("[BEGIN_TEST,PASS]$");
}

void Uart_handleEndTest(uint8_t* data_in)
{
    Uart_handleEndTestOK();
}

void Uart_handleEraseFlash(uint8_t* data_in)
{
    if (g_enTest)
    {
        if (FlashHandler_eraseNvs()) 
        {
            Uart_sendRightNow("[ERASE_FLASH,PASS]$");
        }
        else 
        {
            Uart_sendRightNow("[ERASE_FLASH,FAIL]$");
            Uart_handleEndTestNG();
        }
    }
}

void Uart_handleModelInfo(uint8_t* data_in)
{
    if (g_enTest)
    {
        char buf[100] = "";
        printf("Model: %d, Name: %s, FW_Ver: %d, Hard_Ver: %d\n", MODEL_VER_NUMBER, MODEL_NAME, FIRM_VER, HARD_VER);
        sprintf(buf,"[ESP_INFO,%d,%d,%d,PASS]$", MODEL_VER_NUMBER, FIRM_VER, HARD_VER);
        vTaskDelay(200/portTICK_RATE_MS);
        Uart_sendRightNow(buf);
        vTaskDelay(200/portTICK_RATE_MS);
        uartTouch_sendMeassage("[MCU2_INFO,1]");
        vTaskDelay(200/portTICK_RATE_MS);
        uartVoice_sendMeassage("[MCU_INFO,1]");
    }
}

// [SET_ID,<SN>:<PW>]
void Uart_handleSetId(uint8_t* data_in)
{
    if (g_enTest) 
    {
        char buf[100] = "";
        char* p_id = NULL;
        char* p_pw = NULL;
        p_id = strtok((char*)data_in,":");
        if (p_id == NULL)
        {
            Uart_sendRightNow("[SET_ID,FAIL]$");
            Uart_handleEndTestNG();
            return;
        }
        p_pw = strtok(NULL,",");
        if (p_pw == NULL)
        {
            Uart_sendRightNow("[SET_ID,FAIL]$"); 
            Uart_handleEndTestNG();
            return;
        }

        strcpy(g_password, p_pw);
        strcpy(g_product_Id, p_id);

        if (FlashHandler_saveDeviceInfoInStore() == true)
        {
            printf("SN: %s, PW: %s\n", g_product_Id, g_password);
            sprintf(buf,"[SET_ID,%s:%s,PASS]$", g_product_Id, g_password);
            Uart_sendRightNow(buf);
        }
        else
        {
            Uart_sendRightNow("[SET_ID,FAIL]$"); 
            Uart_handleEndTestNG();
            return;
        }
    }
}

void Uart_handleGetId(uint8_t* data_in)
{
    if (g_enTest)
    {
        char buf[100] = "";
        printf("SN: %s, PW: %s\n", g_product_Id, g_password);
        sprintf(buf,"[GET_ID,%s:%s,PASS]$", g_product_Id, g_password);
        Uart_sendRightNow(buf);
    }
}

// [BLE_WIFI,<SSID>:<PW>]
void Uart_handleBleWifi(uint8_t* data_in)
{
    if (g_enTest)
    {
        char* p_ssid = NULL;
        char* p_pw = NULL;
        p_ssid = strtok((char*)data_in,":");
        if (p_ssid == NULL)
        {
            Uart_sendRightNow("[BLE_WIFI,FAIL]$"); 
            Uart_handleEndTestNG();
            return;
        }
        p_pw = strtok(NULL,",");
        if (p_pw == NULL)
        {
            Uart_sendRightNow("[BLE_WIFI,FAIL]$"); 
            Uart_handleEndTestNG();
            return;
        }

        strcpy(g_ssid_test, p_ssid);
        strcpy(g_password_test, p_pw);
        printf("SSID: %s, PW: %s\n", g_ssid_test, g_password_test);
        Wifi_testJig(g_ssid_test, g_password_test);
    }
}

void Uart_handleIrTest(uint8_t* data_in)
{
    if (g_enTest)
    {
        beginTestIr = true;
        char* ptok = NULL;
        ptok = strtok((char*)data_in,",");
        if (ptok == NULL) 
        {
            beginTestIr = false;
            Uart_sendRightNow("[IR_TEST,FAIL]$");
            Uart_handleEndTestNG();
            return;
        }    
        else if (atoi(ptok) != 1)
        {
            beginTestIr = false;
            Uart_sendRightNow("[IR_TEST,FAIL]$");
            Uart_handleEndTestNG();
            return;
        }
        else 
        {
            sprintf(irStringMac, "0x1A2B3C4D");
            dataIrTestJig = strtoull(irStringMac, NULL, 0);
            printf("Data IR String Mac: 0x%llX\n", dataIrTestJig);
            remoteControl_sendDataForTestIr();
        }
    }
}

void Uart_handleStartCalib(uint8_t* data_in)
{
    startCalib = true;

    if (g_enTest && (startCalib == true) && (beginTestCalib == 0))
    {
        printf("Start Mode Calib\n");
        uartTouch_sendConfirmEnergy(1);
        vTaskDelay(1000/portTICK_RATE_MS);
        uartTouch_sendLockTouch(1);
        uartTouch_sendSwitchState(1, 1, true);
        beginTestCalib = 1;
        if (timePowerCalibTestJig == 0) timePowerCalibTestJig = xTaskGetTickCount();
    }
}

void Uart_handleStopCalib(uint8_t* data_in)
{
    if (g_enTest)
    {
        printf("Stop Mode Calib\n");
        beginTestCalib = 0;
        timePowerCalibTestJig = 0;
        startCalib = false;
        uartTouch_sendSwitchState(1, 0, true);
        Uart_sendRightNow("[STOP_CALIB,PASS]$");
    }
}

// [SET_CALIB,<POWER>,1]
void Uart_handleSetPowerCalib(uint8_t* data_in)
{
    if (g_enTest) 
    {
        char buf[100] = "";
        char* p_power = NULL;
        uint32_t power_calib = 0;
        uint32_t _power_multiplier_calib = 0;
        p_power = strtok((char*)data_in,",");
        if (p_power == NULL || (atoi(p_power) <= 0))
        {
            Uart_sendRightNow("[SET_POWER,FAIL]$");
            return;
        }
        power_calib = (uint32_t)atoi(p_power);
        if (ws_calib <= 0)
        {
            Uart_sendRightNow("[SET_POWER,FAIL]$");
            return;
        }
        else 
        {
            printf("\n\r power_calib: %u, ws_calib: %u, _power_multiplier: %u\n\n", power_calib, ws_calib, _power_multiplier);
            _power_multiplier_calib = (uint32_t)((uint64_t)power_calib * _power_multiplier / ws_calib);
            // if ((_power_multiplier_calib < LOWER_SPEC_CALIB) || (_power_multiplier_calib > UPPER_SPEC_CALIB))
            // {
            //     printf("Power Multiplier Over Spec\n");
            //     Uart_sendRightNow("[SET_POWER,FAIL]$");
            //     return;
            // }
        }

        _power_multiplier = _power_multiplier_calib;
        printf("\n\r New Power Multiplier: %u\n\n", _power_multiplier);
        if (FlashHandler_savePowerMutiplier() == true)
        {
            sprintf(buf,"[SET_POWER,%u,PASS]$", _power_multiplier);
            Uart_sendRightNow(buf);
        }
        else
        {
            Uart_sendRightNow("[SET_POWER,FAIL]$"); 
            return;
        }
    }
}

void Uart_handleGetPowerCalib(uint8_t* data_in)
{
    if (g_enTest)
    {
        char buf[100] = "";
        printf("Power Multiplier: %u\n", _power_multiplier);
        sprintf(buf,"[GET_POWER,%u,PASS]$", _power_multiplier);
        Uart_sendRightNow(buf);
    }
}

void Uart_SendVoiceCmd(int8_t cmdIndex)
{
    if (g_enTest) 
    {
        if (startCalib) 
        {
            printf("Calib Power Is Running,Don't Send Command\n");
            return;
        }
        if ((cmdIndex == -1) || (cmdIndex == 3) || (cmdIndex == 4))
        {
	        char buf_data[50] = "";
	        sprintf(buf_data, "[VOICE_CMD,%s]$", (cmdIndex == -1 ? "O_XIN" : (cmdIndex == 3 ? "BAT_DEN_LEN" : "TAT_DEN_DI")));
	        Uart_sendRightNow(buf_data);   
        }
        else
        {
            char buf_data[30] = "";
	        sprintf(buf_data, "[VOICE_CMD,FAIL]$");
	        Uart_sendRightNow(buf_data);
        }
    }
}

void Uart_handleResetIoMsp(uint8_t* data_in)
{
    if (g_enTest)
    {
        uartTouch_sendAllSwitchState(0, true);
    }
}

void Uart_handleGetIoMsp(uint8_t* data_in)
{
    if (g_enTest)
    {
        uartTouch_needUpdateAllParam();
    }
}

void Uart_handleScanWifi(uint8_t* data_in)
{
    if (beginScanWifi) 
    {
        log_error("Scan Wifi Is Running, Don't Run Scan");
        return;
    }
    if (g_enTest)
    {
        isWifiCofg = true;
        startScanWifi = 0;
    }
}

void Uart_handleTestReset(uint8_t* data_in)
{
    esp_restart();
}

void Uart_handleRstBleMesh(uint8_t* data_in)
{
    if (g_enTest)
    {
        uartTouch_sendMeassage("[RQS_RESET,1]");
    }
}

void Uart_handleTestBleMesh(uint8_t* data_in)
{
    if (g_enTest)
    {
        BLE_stopBleMode();
        vTaskDelay(2000/portTICK_PERIOD_MS);
        BLE_Mesh_startControlMode();
    }
}

void Uart_handleEndTestNG()
{
    g_enTest = false;
    log_error("End Test: Fail");
    Uart_sendRightNow("[END_TEST,FAIL]$");
    Out_setLedColor(COLOR_NONE);
}

void Uart_handleEndTestOK()
{
    g_enTest = false;
    printf("End Test: OK\n");
    Uart_sendRightNow("[END_TEST,PASS]$");
    Out_setLedColor(COLOR_NONE);
}

void Uart_sendRightNow(char* buf)
{
    vTaskDelay(100/portTICK_RATE_MS);
    Uart_SendCmd(buf);
}

void Uart_Jig_Initialize()
{
    const uart_config_t uart_config = {
        .baud_rate = 38400,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE
    };

    uart_param_config(UART_NUM_JIG, &uart_config);
    uart_set_pin(UART_NUM_JIG, JIG_TXD_PIN, JIG_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    uart_driver_install(UART_NUM_JIG, BUF_SIZE * 2, BUF_SIZE * 2, 10, &uart2_queue, 0);

    uartActive = true;
    Uart_SendCmd("[RQS_RESET,PASS]$");
    Uart_CreateReceiveTask();
}

void Uart_SendCmd(char *command)
{
    if (!uartActive)
    {
        return;
    }
    const int len = strlen(command);
    const int txBytes = uart_write_bytes(UART_NUM_JIG, command, len);
    printf("\n\r Wrote %d bytes: %s\n\n", txBytes, command);
}

void Uart_ProcessCmd(uint8_t *data_rcv, uint16_t length)
{
    uint8_t *buf_data_in = (uint8_t *)malloc(length);
    memcpy(buf_data_in, data_rcv, length);

    uint16_t i = 0;
    uint8_t *ptr_arr[MAX_NUM_STR] = {NULL, NULL};
    uint8_t num_ptr = 0;

    if ((buf_data_in[0] == '[') && (buf_data_in[length - 1] == ']'))
    {
        ptr_arr[num_ptr] = buf_data_in + 1;
        while (i < length)
        {
            if (buf_data_in[i] == ',')
            {
                num_ptr++;
                if (num_ptr == MAX_NUM_STR) break;
                buf_data_in[i] = '\0';
                ptr_arr[num_ptr] = buf_data_in + i + 1;
            }
            i++;
        }
        buf_data_in[length - 1] = '\0';
        uint8_t num_cmd = 0;
        if (ptr_arr[1] != NULL) log_info("cmd: %s, value: %s", (const char *)ptr_arr[0], (const char *)ptr_arr[1]);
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
        if (xQueueReceive(uart2_queue, (void *)&event, (portTickType)portMAX_DELAY))
        {
            bzero(dtmpBufferUart, RD_BUF_SIZE);
            switch (event.type)
            {
                case UART_DATA:
                    uart_read_bytes(UART_NUM_JIG, dtmpBufferUart, event.size, portMAX_DELAY);
                    dtmpBufferUart[event.size] = '\0';
                    printf("Receive %d byte: %s\n", event.size, (const char *)dtmpBufferUart);
                    Uart_ProcessCmd(dtmpBufferUart, event.size);
                    break;
                case UART_FIFO_OVF:
                    uart_flush_input(UART_NUM_JIG);
                    xQueueReset(uart2_queue);
                    break;
                case UART_BUFFER_FULL:
                    uart_flush_input(UART_NUM_JIG);
                    xQueueReset(uart2_queue);
                    break;
                default:
                    break;
            }
        }
    }
}

void Uart_CreateReceiveTask()
{
    dtmpBufferUart = (uint8_t*)malloc(RD_BUF_SIZE);
    if (dtmpBufferUart == NULL)
    {
        log_info("dtmpBufferUart malloc fail, so release driver");
        uart_driver_delete(UART_NUM_JIG);
        uartActive = false;
        return;
    }

    xTaskCreatePinnedToCore(rx_task, "uart_rx_task", 6*1024, NULL, 5, &uartRxTaskHandle, tskNO_AFFINITY);
    if (uartRxTaskHandle == NULL)
    {
        log_info("Uart rx task create fail, so release driver");
        free(dtmpBufferUart);
        uart_driver_delete(UART_NUM_JIG);
        uartActive = false;
    }
}

void Uart_Jig_Release()
{
    if (uartActive)
    {
        vTaskDelete(uartRxTaskHandle);
        uart_driver_delete(UART_NUM_JIG);
        free(dtmpBufferUart);
        log_info("Uart rx task release done");
        uartActive = false;
    }
}

/***********************************************/