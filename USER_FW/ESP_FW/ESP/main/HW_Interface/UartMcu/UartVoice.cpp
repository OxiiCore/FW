/**
 ******************************************************************************
 * @file    UartVoice.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "UartVoice.h"
#include "UartTouch.h"
#include "HTG_Utility.h"
#include "driver/gpio.h"
#include "MqttHandler.h"
#include "BLD_mcuTouch.h"
#include "BLD_mcuVoice.h"
#include "gateway_config.h"
#include "SMT_Protocol.h"
#include "voiceAuto.h"
#include "FlashHandler.h"
#include "OutputControl.h"
#include "ics43434.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Uart_Voice"

#ifndef DISABLE_LOG_ALL
#define UART_VOICE_LOG_INFO_ON
#endif

#ifdef UART_VOICE_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define BUF_SIZE_VOICE      (1050)
#define RD_BUF_SIZE_VOICE   (BUF_SIZE_VOICE)

// Updated GPIO mapping according to schematic: GPIO0 = RX1, GPIO1 = TX1
#define VOICE_RXD_PIN       (GPIO_NUM_0)  // ESP RX1 according to schematic
#define VOICE_TXD_PIN       (GPIO_NUM_1)  // ESP TX1 according to schematic

#define MAX_NUM_CMD_VOICE   (10)
#define MAX_NUM_STR_VOICE   (2) //chi tach duoc thanh 2 chuoi ngan cach boi 1 ki tu ','

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool needSendFirmVerMqtt;
extern bool checkVoiceAutoLocalSend;
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint16_t ra_mcu_firm;
extern activeVoice_t active_voice;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef void (*cmd_ptr_function)(uint8_t *);

typedef struct
{
    const char* cmd_name;
    cmd_ptr_function ptr_fun;
} voice_command_packet_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool s_group1IsActive = false;
bool g_mcuVoiceOtaRunning = false;
bool startLedVoice = false;
QueueHandle_t s_uartQueue_voice;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void uartVoice_handleVersion(uint8_t *data_in);
void uartVoice_HandleMcuReset(uint8_t *data_in);

/*******************************************************************************
 * Command
 ******************************************************************************/
voice_command_packet_t voice_cmd_user[MAX_NUM_CMD_VOICE] =
{
    {"MCU_INFO", uartVoice_handleVersion},
    {"MCU_RESET", uartVoice_HandleMcuReset},
};

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void UartVoice_logVoiceCommand(char* cmdStr, int cmdId)
{
    char pData[150] = "";
    char pubTopicName[100] = "";
    sprintf((char*)pData,"{\"d\":{\"mapId\":%d,\"str\":\"%s\",\"type\":%d}}",cmdId,cmdStr,MODEL_VER_NUMBER);

    pubTopicFromProductId(g_product_Id,"UP","1","f_voiceSwitch",pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void UartVoice_getRaInfo()
{
    if (g_mcuVoiceOtaRunning) return;
    uint8_t byteInfo = 0xAB;
    uart_write_bytes(UART_NUM_VOICE, (char*)&byteInfo, 1);
    log_info("get info ra mcu");
}

void uartVoice_sendMeassage(char* str)
{
    if (g_mcuVoiceOtaRunning) return;
    uart_write_bytes(UART_NUM_VOICE, (char*)str, strlen(str));
    log_info("send: %s",str);
}

void uartVoice_handleVersion(uint8_t* data_in)
{
    char* p_hwMcu = NULL;
    char* p_fwMcu = NULL; 
    char* p_modelMcu = NULL; 
    char* ptr_tok = NULL;

    ptr_tok = strtok((char*)data_in,",");
    if (ptr_tok == NULL)
    {
        return;
    }
    p_hwMcu = ptr_tok;
    ptr_tok = strtok(NULL,",");
    if (ptr_tok == NULL)
    {
        return;
    }
    p_fwMcu = ptr_tok;
    ptr_tok = strtok(NULL,",");
    if (ptr_tok == NULL)
    {
        return;
    }
    p_modelMcu = ptr_tok;
    
    uint16_t hw_voice = 0, fw_voice = 0, md_voice = 0;
    if (strncmp(p_hwMcu,"HW-",3) == 0)
    {
        hw_voice = atoi(p_hwMcu+3);
    }
    if (strncmp(p_fwMcu,"FW-",3) == 0)
    {
        fw_voice = atoi(p_fwMcu+3);
    }
    if (strncmp(p_modelMcu,"MD-",3) == 0)
    {
        md_voice = atoi(p_modelMcu+3);
    }
    log_info("=============>info mcu voice: hw_voice %d, fw_voice %d, md_voice %d\n", hw_voice, fw_voice, md_voice);

    bldMcuVoice_updateInfoMcu(hw_voice, fw_voice, md_voice);

    vTaskDelay(10/portTICK_PERIOD_MS);
    needSendFirmVerMqtt = true;
}

void uartVoice_sendRaInfo()
{
    uartVoice_sendMeassage("[MCU_INFO,0,]");
}

void uartVoice_HandleMcuReset(uint8_t* data_in)
{
    uartVoice_sendMeassage("[MCU_INFO,0,]");
}

void uartVoice_handleFrameMcuVoice(uint8_t *data_rcv, uint16_t length)
{
    uint8_t *buf_data_in_voice = (uint8_t *)data_rcv;
    uint16_t i_voice = 0;

    uint8_t *ptr_arr_voice[MAX_NUM_STR_VOICE] = {NULL, NULL};
    uint8_t num_ptr_voice = 0;

    if ((buf_data_in_voice[0] == '[') && (buf_data_in_voice[length - 1] == ']'))
    {
        ptr_arr_voice[num_ptr_voice] = buf_data_in_voice + 1; //bo qua '['
        while (i_voice < length)
        {
            if (buf_data_in_voice[i_voice] == ',')
            {

                num_ptr_voice++;
                if (num_ptr_voice == MAX_NUM_STR_VOICE) break;

                buf_data_in_voice[i_voice] = '\0'; //','-> '\0'
                ptr_arr_voice[num_ptr_voice] = buf_data_in_voice + i_voice + 1;
            }
            i_voice++;
        }
        buf_data_in_voice[length - 1] = '\0';
        uint8_t num_cmd_voice = 0;

        for (num_cmd_voice = 0; num_cmd_voice < MAX_NUM_CMD_VOICE; num_cmd_voice++)
        {
            if (strcmp((const char *)ptr_arr_voice[0], voice_cmd_user[num_cmd_voice].cmd_name) == 0)
            {
                voice_cmd_user[num_cmd_voice].ptr_fun(ptr_arr_voice[1]);
                break;
            }
        }
    }
}

void UartVoice_dataHandle(char *data, uint16_t len)
{
    int cmdIndex_voice = -1;
    if (strstr(data, "group index 1 active") != NULL)
    {
        startLedVoice = true;
        s_group1IsActive = true;
        // Voice recording task disabled - ICS_creatTaskReadDataVoice() disabled to save memory
        // if (active_voice.is_active) ICS_creatTaskReadDataVoice();
    }
    else if (strstr(data, "group index 0 active") != NULL)
    {
        s_group1IsActive = false;
    }
    else
    {
        char *mapIdStr_voice = strstr(data, "MapID");
        if (mapIdStr_voice != NULL)
        {
            char commandStr_voice[5] = "";
            char *startCmd_voice;
            startCmd_voice = strstr(mapIdStr_voice, "=") + 1;
            if (startCmd_voice != NULL)
            {
                strcpy(commandStr_voice, startCmd_voice);
                cmdIndex_voice = atoi(commandStr_voice);
                // if (s_group1IsActive) log_info("cmd index [%d]", cmdIndex_voice);
            }
            s_group1IsActive = false;
        }
    }

    //check cmd mcu ok, thi moi dung data de strtok cmdStr
    char bufCmdStr_voice[80] = "";
    char* cmdStr_start_voice = NULL;
    char* cmdStr_end_voice  = NULL;
    if (strstr(data, "Get command") != NULL)
    {
        cmdStr_start_voice = strstr(data, ": ") + 2;
        cmdStr_end_voice = strstr(cmdStr_start_voice, ",");
        strncpy(bufCmdStr_voice, cmdStr_start_voice, cmdStr_end_voice - cmdStr_start_voice);
        log_info("VOICE_CMD_STRING: \"%s\"\n", bufCmdStr_voice);

        if (cmdIndex_voice == -1) {
            // log_info("Command wakeup, don't check rule");
            return;
        }
        else if (active_voice.is_active) {
            log_error("Mode Active Voice Is Running, Don't Check Rule");
            return;
        }
        
        voiceAuto_checkRule(cmdIndex_voice);
        if (!checkVoiceAutoLocalSend) UartVoice_logVoiceCommand(bufCmdStr_voice, cmdIndex_voice);
        checkVoiceAutoLocalSend = false;
    }
}

static void UartVoice_rxTask(void *arg)
{
    uint8_t *dtmp_voice = (uint8_t *)malloc(RD_BUF_SIZE_VOICE);
    uint16_t dataLen_voice = 0;

    while (1)
    {
        if (g_mcuVoiceOtaRunning) 
        {
            vTaskDelay(100/portTICK_PERIOD_MS);
            continue;
        }
        int rxBytes_voice = uart_read_bytes(UART_NUM_VOICE, dtmp_voice + dataLen_voice, 1, 1000/portTICK_PERIOD_MS);
        if (rxBytes_voice <= 0)
        {
            continue;
        }
        dataLen_voice += rxBytes_voice;
        // log_info("%c", dtmp_voice[dataLen_voice - 1]);
        if (dtmp_voice[dataLen_voice - 1] == '\r' || dtmp_voice[dataLen_voice - 1] == '\n' || dtmp_voice[dataLen_voice - 1] == ']' )
        {
            if (dataLen_voice > 3)
            {
                dtmp_voice[dataLen_voice] = '\0';
                log_info("receive %d byte : %s", dataLen_voice, dtmp_voice);
                if (dtmp_voice[dataLen_voice - 1] == ']')
                {
                    uartVoice_handleFrameMcuVoice(dtmp_voice, dataLen_voice);
                }
                else 
                {
                    UartVoice_dataHandle((char *)dtmp_voice, dataLen_voice);
                }
            }
            dataLen_voice = 0;
        }
    }
    free(dtmp_voice);
    vTaskDelete(NULL);
}

void Uart_Voice_Initialize()
{
    const uart_config_t uart_config_voice = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    if (!uart_is_driver_installed(UART_NUM_VOICE)) {
        uart_driver_install(UART_NUM_VOICE, BUF_SIZE_VOICE * 2, RD_BUF_SIZE_VOICE * 2, 10, &s_uartQueue_voice, 0);
    }
    uart_param_config(UART_NUM_VOICE, &uart_config_voice);
    uart_set_pin(UART_NUM_VOICE, VOICE_TXD_PIN, VOICE_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    // Task disabled to save memory (4KB stack) - Voice feature not used
    log_warning("UartVoice_rxTask is disabled to save memory. Voice UART communication not available.");
    // xTaskCreatePinnedToCore(UartVoice_rxTask, "UartVoice_rxTask", 4*1024, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
}

/***********************************************/
