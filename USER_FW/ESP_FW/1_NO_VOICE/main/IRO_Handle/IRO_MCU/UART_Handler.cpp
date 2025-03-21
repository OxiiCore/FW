/**
 ******************************************************************************
 * @file    UART_Handler.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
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
#include "BLE_handler.h"
#include "UartVoice.h"
#include "BLD_mcuVoice.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "UART_Handler"

#ifndef DISABLE_LOG_ALL
#define UART_LOG_ON
#endif

#ifdef UART_LOG_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#endif

#define PATTERN_CHR_NUM (3) /*!< Set the number of consecutive and identical characters received by receiver which defines a UART pattern*/
#define BUF_SIZE (512)
#define RD_BUF_SIZE (BUF_SIZE)

#define MAX_LEN_CMD_NAME (30)
#define MAX_NUM_CMD (14)
#define MAX_NUM_STR (2) //chi tach duoc thanh 2 chuoi ngan cach boi 1 ki tu ','

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool needSendFirmVer;
extern bool needSendFirmVerMqtt;
extern bool g_mqttHaveNewCertificate;
extern char g_product_Id[PRODUCT_ID_LEN];
extern char g_password[PASSWORD_LEN];
extern uint8_t g_registerStatus;
extern uint16_t mcuFirmVer;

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
bool state_bleWifi = false;
static bool uartActive = false;
uint8_t *dtmpBufferUart = NULL;
uint32_t timeCheckBldPin = 0;
QueueHandle_t uart2_queue;
TaskHandle_t uartRxTaskHandle = NULL;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void UART_handleBleWifi(uint8_t* data_in);
void UART_handleSetId(uint8_t* data_in);
void UART_handleGetId(uint8_t* data_in);
void UART_handleGetPassword(uint8_t* data_in);
void UART_handleGetHwFw(uint8_t* data_in);
void UART_handleTestReset(uint8_t* data_in);
void UART_handleRegStore(uint8_t* data_in);
void UART_handleRegStt(uint8_t* data_in);
void UART_handleTestBootLoader(uint8_t* data_in);
void UART_handleRequestCertificate(uint8_t* data_in);
void UART_HandleIoTestEn(uint8_t* data_in);
void UART_handleVersionMcuVoice(uint8_t* data_in);
void UART_HandleOutSet(uint8_t* data_in);
void UART_HandleInCheck(uint8_t* data_in);

/*******************************************************************************
 * Command
 ******************************************************************************/
command_packet_t cmd_user[MAX_NUM_CMD] =
{
    //for test jig, no need respone, retry
    {"IOTEST_EN", UART_HandleIoTestEn},
    {"MCU_INFO", UART_handleVersionMcuVoice},
    {"BLE_WIFI",UART_handleBleWifi},
    {"SET_ID",UART_handleSetId},
    {"GET_ID",UART_handleGetId},
    {"REG_STORE",UART_handleRegStore},
    {"REG_STT",UART_handleRegStt},
    {"GET_PW",UART_handleGetPassword},
    {"GET_HW_FW",UART_handleGetHwFw},
    {"RQS_RESET",UART_handleTestReset},
    {"RQS_BLD", UART_handleTestBootLoader},
    {"RQS_CERTIFI",UART_handleRequestCertificate},
    {"OUT_SET",UART_HandleOutSet},
    {"IN_CHECK",UART_HandleInCheck},
};

void UART_HandleIoTestEn(uint8_t *data_in)
{
    // g_enTest = true;
    // uartVoice_sendTestEn();
}

void UART_HandleOutSet(uint8_t* data_in)
{
    // char buf[50] = "";
    // sprintf(buf,"[OUT_SET,%s]",data_in);
    // uartVoice_sendMeassage(buf);
}

void UART_HandleInCheck(uint8_t* data_in)
{
    // char buf[50] = "";
    // sprintf(buf,"[IN_CHECK,%s]",data_in);
    // uartVoice_sendMeassage(buf);
}

void UART_handleVersionMcuVoice(uint8_t *data_in)
{
    // uartVoice_sendRaInfo();
}

void UART_handleTestReset(uint8_t* data_in)
{
    // // EWD_hardRestart();
    // uartVoice_sendMeassage("[RQS_RESET,1]");
}

void UART_handleBleWifi(uint8_t* data_in)
{
    // char buf[50] = "";
    // sprintf(buf,"[BLE_WIFI,%d,]",!state_bleWifi);
    // UART_sendRightNow((char*)buf);
}

// [SET_ID,<maCode>:<pw>]
void UART_handleSetId(uint8_t* data_in)
{
    // g_enTest = true;
    // char buf[100] = "";
    // char* p_id = NULL;char* p_pw = NULL;char* ptr_tok = NULL;
    // ptr_tok = strtok((char*)data_in,":");
    // if(ptr_tok == NULL)
    // {
    //     UART_sendRightNow("[SET_ID,1,]"); return;
    // }
    // p_id = ptr_tok;
    // ptr_tok = strtok(NULL,",");
    // if(ptr_tok == NULL)
    // {
    //     UART_sendRightNow("[SET_ID,1,]"); return;
    // }
    // p_pw = ptr_tok;
    // strcpy(g_password,p_pw);
    // strcpy(g_product_Id,p_id);
    // if(FlashHandler_saveDeviceInfoInStore() == true)
    // {
    //     g_registerStatus =NOT_REGISTER;
    //     if(FlashHandler_saveRegisterStt() == true)  //id moi thi coi nhu dang ki lai
    //     {
    //         sprintf(buf,"[SET_ID,0,%s,%s,%s,%d,]",g_product_Id,DEVICE_TYPE_ID,g_password,DEVICE_TYPE_ID_AWS);
    //     }
    //     else{
    //         sprintf(buf,"[SET_ID,1,]");
    //     }
    // }
    // else{
    //     sprintf(buf,"[SET_ID,1,]");
    // }
    // UART_sendRightNow(buf);
}

void UART_handleGetId(uint8_t* data_in)
{
    // g_enTest = true;
    // char buf[50] = "";
    // sprintf(buf,"[GET_ID,0,%s,]",g_product_Id);
    // UART_sendRightNow((char*)buf);
    // GatewayConfig_init();
}

void UART_handleGetPassword(uint8_t* data_in)  
{
    // char buf[50] = "";
    // sprintf(buf,"[GET_PW,%s,]",g_password);
    // UART_sendRightNow((char*)buf);
}

void UART_handleGetHwFw(uint8_t* data_in)
{
    // char buf[50] = "";
    // sprintf(buf,"[GET_HW_FW,%d,%d,]",MODEL_VER_NUMBER,FIRM_VER);
    // UART_sendRightNow((char*)buf);
}

void UART_handleRegStore(uint8_t* data_in)
{
    // g_registerStatus = HAD_REGISTER;
    // if(FlashHandler_saveRegisterStt() == true)
    // {
    //     UART_sendRightNow("[REG_STORE,0,]");
    // }
    // else{
    //     UART_sendRightNow("[REG_STORE,1,]");
    // }
}

void UART_handleRegStt(uint8_t* data_in)
{
    // if(Http_sendFirmWareVer() == true)
    // {
    //     g_registerStatus = HAD_REGISTER;
    //     if(FlashHandler_saveRegisterStt() == true)
    //     {
    //         UART_sendRightNow("[REG_STT,0,]");
    //     }
    //     else 
    //     {
    //         UART_sendRightNow("[REG_STT,1,]");
    //     }
    // }
    // else{
    //     UART_sendRightNow("[REG_STT,1,]");
    // }
}

void UART_handleRequestCertificate(uint8_t* data_in)
{
    // if(g_mqttHaveNewCertificate)
    // {
    //     UART_sendRightNow("[RQS_CERTIFI,0,]");   //ok
    //     return;
    // }
    // //close ble to increase heap size
    // // BLE_releaseBle();
    // if(MQTT_PublishRequestGetCeritificate(g_product_Id) == -1)
    // {
    //     UART_sendRightNow("[RQS_CERTIFI,1,]");   //fail
    // }
    // //else wait device check then respond later
}

void UART_handleTestBootLoader(uint8_t* data_in)
{
//     if(timeCheckBldPin == 0)
//     {
//         UART_SendCmd("[RQS_BLD,0,]");
//         vTaskDelay(500/portTICK_PERIOD_MS); //wait for jig receive
// #if ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_1_NUT))
//         bldMcuVoice_pinInit();
//         bldMcuVoice_bootModeEntry();
// #elif  ((MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_1_NUT))
//         bldMcu_pinInit();
//         bldMcu_bootModeEntry();
// #else
// #endif

//         timeCheckBldPin = esp_log_timestamp();
//     }
//     // vTaskDelay(2000/portTICK_PERIOD_MS); //do jig giao tiep voi esp, neu delay o day k chay tiep de nhan tu mcu
//     // thay the bang gui RQS_BLD 2 lan.
//     else 
//     {
//         if((uint32_t)(esp_log_timestamp() - timeCheckBldPin) > 8000)        //khoang thoi gian tu luc reset den khi gui ban tin reset
//         {
// #if ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_1_NUT))
//         bldMcuVoice_bootModeRelease();
//         bldMcuVoice_pinDeinit();
// #elif  ((MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_1_NUT))
//         bldMcu_bootModeRelease();
//         bldMcu_pinDeinit();
// #else
// #endif
//         }
//     }
}

void UART_needUpdateAllParam()
{
    // char buf_data[30] = "[GET_IO,1]";
    // //send to mcu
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
        .baud_rate = 38400, //115200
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

    UART_SendCmd("[RQS_RESET,0,]");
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
    log_info("Wrote %d bytes: %s", txBytes, command);
}

void UART_SendVoiceCmd(uint16_t cmdIndex)
{
		char buf_data[30] = "";
		sprintf((char *)buf_data, "[VOICE_CMD,%d]", cmdIndex);
		UART_sendToQueueToSend((char *)buf_data); //gui sang cho IRO    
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
            //log_info("uart[%d] event:", EX_UART_NUM);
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
                //log_info("uart event type: %d", event.type);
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
    xTaskCreate(rx_task, "uart_rx_task", 4 * 1024, NULL, 5, &uartRxTaskHandle);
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

/***********************************************/