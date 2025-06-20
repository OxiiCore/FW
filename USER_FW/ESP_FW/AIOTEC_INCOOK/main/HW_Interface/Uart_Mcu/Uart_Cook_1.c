/**
 ******************************************************************************
 * @file    Uart_Cook_1.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Uart_Cook_1.h"
#include "Uart_Cook_2.h"
#include "gateway_config.h"
#include "MqttHandler.h"
#include "FlashHandler.h"
#include "myCronJob.h"
#include "timeCheck.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Uart_Cook_1"

#ifndef DISABLE_LOG_ALL
#define UART_COOK_1_LOG_INFO_ON
#endif

#ifdef UART_COOK_1_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define BUF_SIZE_COOK_1      (1050)
#define RD_BUF_SIZE_COOK_1   (BUF_SIZE_COOK_1)

#define COOK_1_RXD_PIN       (GPIO_NUM_13)
#define COOK_1_TXD_PIN       (GPIO_NUM_14)

#define MAX_NUM_CMD_COOK_1   (10)
#define MAX_NUM_STR_COOK_1   (2) //chi tach duoc thanh 2 chuoi ngan cach boi 1 ki tu ','

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern uint8_t g_cook2LockState;
extern uint16_t g_cook2Error;
extern cook2_state_t g_cook2State;
extern schCountDown_t myJobCountDown;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef void (*cmd_ptr_function)(uint8_t *);

typedef struct
{
    const char* cmd_name;
    cmd_ptr_function ptr_fun;
} cook1_command_packet_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool g_mcuCook1OtaRunning = false;
uint8_t g_cook1LockState = 0;
uint16_t g_cook1Error = 0;
uint16_t cook1_mcu_hard = 0;
uint16_t cook1_mcu_firm = 0;
uint16_t cook1_mcu_model = 0;
cook1_state_t g_cook1State = {0};
QueueHandle_t s_uartQueue_cook1;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void uartCook1_HandleMcuReset(uint8_t* data_in);
void uartCook1_handleVersion(uint8_t* data_in);
void uartCook1_handleMcuUpdate(uint8_t* data_in);
void uartCook1_handleHardResetCmd(uint8_t* data_in);
void uartCook1_handleError(uint8_t* data_in);

/*******************************************************************************
 * Command
 ******************************************************************************/
cook1_command_packet_t cook1_cmd_user[MAX_NUM_CMD_COOK_1] =
{
    {"MCU_RESET", uartCook1_HandleMcuReset},
    {"MCU_INFO", uartCook1_handleVersion},
    {"UP", uartCook1_handleMcuUpdate},
    {"HARD_RESET", uartCook1_handleHardResetCmd},
    {"ERROR", uartCook1_handleError},
};

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void uartCook1_sendMeassage(char* str)
{
    if (g_mcuCook1OtaRunning) return;
    uart_write_bytes(UART_NUM_COOK_1, (char*)str, strlen(str));
    log_info("send: %s", str);
}

void uartCook1_handleVersion(uint8_t* data_in)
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
    
    uint16_t hw_ver = 0, fw_ver = 0, md_ver = 0;
    if (strncmp(p_hwMcu,"HW-",3) == 0)
    {
        hw_ver = atoi(p_hwMcu+3);
    }
    if (strncmp(p_fwMcu,"FW-",3) == 0)
    {
        fw_ver = atoi(p_fwMcu+3);
    }
    if (strncmp(p_modelMcu,"MD-",3) == 0)
    {
        md_ver = atoi(p_modelMcu+3);
    }
    printf("Uart_Cook_1: hw_ver %d, fw_ver %d, md_ver %d\n", hw_ver, fw_ver, md_ver);
    
    cook1_mcu_hard = hw_ver;
    cook1_mcu_firm = fw_ver;
    cook1_mcu_model = md_ver;
}

void uartCook1_sendGetInfo()
{
	uartCook1_sendMeassage("[MCU_INFO,1]");
}

void uartCook1_sendCook1Level(int8_t val, bool ack)
{
    char buf[100];
    sprintf(buf,"[CP,LEVEL,%d:%d]", val, ack);
    uartCook1_sendMeassage(buf);
}

void uartCook1_sendCook1Power(uint16_t val, bool ack)
{
    char buf[100];
    sprintf(buf,"[CP,POWER,%d:%d]", val, ack);
    uartCook1_sendMeassage(buf);
}

void uartCook1_sendCook1Temp(uint16_t val, bool ack)
{
    char buf[100];
    sprintf(buf,"[CP,TEMP,%d:%d]", val, ack);
    uartCook1_sendMeassage(buf);
}

void uartCook1_sendLockTouch(bool state)
{
    char buf[100];
    sprintf(buf,"[CP,LOCK_TOUCH,%d]", state);
    uartCook1_sendMeassage(buf);
}

void uartCook1_sendCountDown(uint32_t val)
{
    char buf[100];
    sprintf(buf,"[CP,COUNT_DOWN,%lu]", val);
    uartCook1_sendMeassage(buf);
}

void uartCook1_resetCountDown(bool state)
{
    char buf[100];
    sprintf(buf,"[CP,RST_COUNT_DOWN,%d]", state);
    uartCook1_sendMeassage(buf);
}

void uartCook1_sendGetData()
{
    char buf[100];
    sprintf(buf,"[CP,GET_DATA,1]");
    uartCook1_sendMeassage(buf);
}

void uartCook1_sendGetError()
{
    char buf[100];
    sprintf(buf,"[CP,GET_ERR,1]");
    uartCook1_sendMeassage(buf);
}

void uartCook1_handleMcuUpdate(uint8_t* data_in)
{
    char* property = NULL;
    char* data = NULL;
    char* ptok = strtok((char*)data_in, ",");

    if (ptok == NULL)
    {
        return;
    }
    property = ptok;
    ptok = strtok(NULL, ",");
    if (ptok == NULL)
    {
        return;
    }
    data = ptok;

    if (strcmp(property, "LEVEL") == 0)
    {
        g_cook1State.cook1_level = atoi(data);
        MQTT_PublishInCookLevel(g_cook1State.cook1_level, g_cook2State.cook2_level);
    }
    else if (strcmp(property, "POWER") == 0)
    {
        g_cook1State.cook1_power = atoi(data);
        MQTT_PublishInCookPower(g_cook1State.cook1_power, g_cook2State.cook2_power);
    }
    else if (strcmp(property, "TEMP") == 0)
    {
        g_cook1State.cook1_temp = atoi(data);
        MQTT_PublishInCookTemp(g_cook1State.cook1_temp, g_cook2State.cook2_temp);
    }
    else if (strcmp(property, "COUNT_DOWN") == 0)
    {
        myJobCountDown.job_countDown[0].state = 1;
        myJobCountDown.job_countDown[0].time_run = atoi(data);
        FlashHandler_saveJobCountDownInStore();
        myCronJob_logJobCountDown();
        myCronJob_reportAllJobCountDown();
    }
    else if (strcmp(property, "RST_COUNT_DOWN") == 0)
    {
        myJobCountDown.job_countDown[0].state = 0;
        myJobCountDown.job_countDown[0].time_run = 0;
        FlashHandler_saveJobCountDownInStore();
        myCronJob_logJobCountDown();
        myCronJob_reportAllJobCountDown();
    }
    else if (strcmp(property, "LOCK_TOUCH") == 0)
    {
        g_cook1LockState = atoi(data);
        MQTT_PublishStateLockTouch(g_cook1LockState, g_cook2LockState);
    }
    else if (strcmp(property, "GET_ERR") == 0)
    {
        g_cook1State.cook1_error = atoi(data);
        MQTT_PublishInCookError(g_cook1State.cook1_error, g_cook2State.cook2_error);
    }
}

void uartCook1_handleHardResetCmd(uint8_t* data_in)
{
    GatewayConfig_hardResetInit();
}

void uartCook1_HandleMcuReset(uint8_t* data_in)
{
	uartCook1_sendGetInfo();
}

void uartCook1_handleError(uint8_t* data_in)
{
    char* property = NULL;
    char* data = NULL;
    char* ptok = strtok((char*)data_in, ",");

    if (ptok == NULL)
    {
        return;
    }
    property = ptok;
    ptok = strtok(NULL, ",");
    if (ptok == NULL)
    {
        return;
    }
    data = ptok;

    g_cook1State.cook1_error = atoi(data);
    MQTT_PublishInCookError(g_cook1State.cook1_error, g_cook2State.cook2_error);
}

void uartCook1_handleFrameMcuTouch(uint8_t *data_rcv, uint16_t length)
{
    uint8_t *buf_data_in = (uint8_t *)data_rcv;
    uint16_t i = 0;

    uint8_t *ptr_arr[MAX_NUM_STR_COOK_1] = {NULL, NULL};
    uint8_t num_ptr = 0;

    if ((buf_data_in[0] == '[') && (buf_data_in[length - 1] == ']'))
    {
        ptr_arr[num_ptr] = buf_data_in + 1; //bo qua '['
        while (i < length)
        {
            if (buf_data_in[i] == ',')
            {

                num_ptr++;
                if (num_ptr == MAX_NUM_STR_COOK_1) break;

                buf_data_in[i] = '\0'; //','-> '\0'
                ptr_arr[num_ptr] = buf_data_in + i + 1;
            }
            i++;
        }
        buf_data_in[length - 1] = '\0';
        uint8_t num_cmd = 0;

        for (num_cmd = 0; num_cmd < MAX_NUM_CMD_COOK_1; num_cmd++)
        {
            if (strcmp((const char *)ptr_arr[0], cook1_cmd_user[num_cmd].cmd_name) == 0)
            {
                cook1_cmd_user[num_cmd].ptr_fun(ptr_arr[1]);
                break;
            }
        }
    }
}

static void UartCook1_rxTask(void *arg)
{
    uint8_t *dtmp = (uint8_t *)malloc(RD_BUF_SIZE_COOK_1);
    uint16_t dataLen = 0;

    while (1)
    {
        if (g_mcuCook1OtaRunning) 
        {
            vTaskDelay(100/portTICK_PERIOD_MS);
            continue;
        }
        int rxBytes_touch = uart_read_bytes(UART_NUM_COOK_1, dtmp + dataLen, 1, 1000/portTICK_PERIOD_MS);
        if (rxBytes_touch <= 0)
        {
            continue;
        }
        dataLen += rxBytes_touch;
        // printf("%c", dtmp[dataLen - 1]);
        if (dtmp[dataLen - 1] == '\r' || dtmp[dataLen - 1] == '\n' || dtmp[dataLen - 1] == ']')
        {
            if (dataLen > 3)
            {
                dtmp[dataLen] = '\0';
                log_info("receive %d byte : %s", dataLen, dtmp);
                if (dtmp[dataLen - 1] == ']')
                {
                    uartCook1_handleFrameMcuTouch(dtmp, dataLen);
                }
            }
            dataLen = 0;
        }
    }
    free(dtmp);
    vTaskDelete(NULL);
}

void Uart_Cook_1_Initialize()
{
    const uart_config_t uart_config_cook_1 = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    uart_driver_install(UART_NUM_COOK_1, BUF_SIZE_COOK_1 * 2, RD_BUF_SIZE_COOK_1 * 2, 10, &s_uartQueue_cook1, 0);
    uart_param_config(UART_NUM_COOK_1, &uart_config_cook_1);
    uart_set_pin(UART_NUM_COOK_1, COOK_1_TXD_PIN, COOK_1_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    xTaskCreate(UartCook1_rxTask, "UartCook1_rxTask", 4*1024, NULL, 5, NULL);
    uartCook1_sendGetInfo();

    g_cook1State.cook1_error = -1;
    g_cook2State.cook2_error = -1;
}

/***********************************************/
