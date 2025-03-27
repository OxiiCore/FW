/**
 ******************************************************************************
 * @file    Uart_Cook_2.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Uart_Cook_2.h"
#include "gateway_config.h"
#include "MqttHandler.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Uart_Cook_2"

#ifndef DISABLE_LOG_ALL
#define UART_COOK_2_LOG_INFO_ON
#endif

#ifdef UART_COOK_2_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define BUF_SIZE_COOK_2      (1050)
#define RD_BUF_SIZE_COOK_2   (BUF_SIZE_COOK_2)

#define COOK_2_RXD_PIN       (GPIO_NUM_4)
#define COOK_2_TXD_PIN       (GPIO_NUM_17)

#define MAX_NUM_CMD_COOK_2   (10)
#define MAX_NUM_STR_COOK_2   (2) //chi tach duoc thanh 2 chuoi ngan cach boi 1 ki tu ','

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef void (*cmd_ptr_function)(uint8_t *);

typedef struct
{
    const char* cmd_name;
    cmd_ptr_function ptr_fun;
} cook2_command_packet_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool g_mcuCook2OtaRunning = false;
uint8_t g_cook2State = 0;
uint8_t g_cook2LockState = 0;
uint16_t cook2_mcu_hard = 0;
uint16_t cook2_mcu_firm = 0;
uint16_t cook2_mcu_model = 0;
QueueHandle_t s_uartQueue_cook2;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void uartCook2_HandleMcuReset(uint8_t* data_in);
void uartCook2_handleVersion(uint8_t* data_in);
void uartCook2_handleMcuUpdate(uint8_t* data_in);
void uartCook2_handleHardResetCmd(uint8_t* data_in);

/*******************************************************************************
 * Command
 ******************************************************************************/
cook2_command_packet_t cook2_cmd_user[MAX_NUM_CMD_COOK_2] =
{
    {"MCU_RESET", uartCook2_HandleMcuReset},
    {"MCU_INFO", uartCook2_handleVersion},
    {"UP", uartCook2_handleMcuUpdate},
    {"HARD_RESET", uartCook2_handleHardResetCmd},
};

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void uartCook2_sendMeassage(char* str)
{
    if (g_mcuCook2OtaRunning) return;
    uart_write_bytes(UART_NUM_COOK_2, (char*)str, strlen(str));
    log_info("send: %s", str);
}

void uartCook2_handleVersion(uint8_t* data_in)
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
    printf("Uart_Cook_2: hw_ver %d, fw_ver %d, md_ver %d\n", hw_ver, fw_ver, md_ver);

    cook2_mcu_hard = hw_ver;
    cook2_mcu_firm = fw_ver;
    cook2_mcu_model = md_ver;
}

void uartCook2_sendGetInfo()
{
	uartCook2_sendMeassage("[MCU_INFO,1]");
}

void uartCook2_sendCook2State(uint8_t state, bool ack)
{
    char buf[100];
    sprintf(buf,"[CP,POWER,%d:%d]", state, ack);
    uartCook2_sendMeassage(buf);
}

void uartCook2_sendLockTouch(bool state)
{
    char buf[100];
    sprintf(buf,"[CP,LOCK_TOUCH,%d]", state);
    uartCook2_sendMeassage(buf);
}

void uartCook2_sendGetData()
{
    char buf[100];
    sprintf(buf,"[CP,GET_DATA,1]");
    uartCook2_sendMeassage(buf);
}

void uartCook2_handleMcuUpdate(uint8_t* data_in)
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

    if (strcmp(property, "POWER") == 0)
    {
        g_cook2State = atoi(data);
        MQTT_PublishInCookState(INCOOK_2, g_cook2State);
    }
    else if (strcmp(property, "LOCK_TOUCH") == 0)
    {
        g_cook2LockState = atoi(data);
        MQTT_PublishLockTouch(g_cook2LockState);
    }
}

void uartCook2_handleHardResetCmd(uint8_t* data_in)
{
    GatewayConfig_hardResetInit();
}

void uartCook2_HandleMcuReset(uint8_t* data_in)
{
	uartCook2_sendGetInfo();
}

void uartCook2_handleFrameMcuTouch(uint8_t *data_rcv, uint16_t length)
{
    uint8_t *buf_data_in = (uint8_t *)data_rcv;
    uint16_t i = 0;

    uint8_t *ptr_arr[MAX_NUM_STR_COOK_2] = {NULL, NULL};
    uint8_t num_ptr = 0;

    if ((buf_data_in[0] == '[') && (buf_data_in[length - 1] == ']'))
    {
        ptr_arr[num_ptr] = buf_data_in + 1; //bo qua '['
        while (i < length)
        {
            if (buf_data_in[i] == ',')
            {

                num_ptr++;
                if (num_ptr == MAX_NUM_STR_COOK_2) break;

                buf_data_in[i] = '\0'; //','-> '\0'
                ptr_arr[num_ptr] = buf_data_in + i + 1;
            }
            i++;
        }
        buf_data_in[length - 1] = '\0';
        uint8_t num_cmd = 0;

        for (num_cmd = 0; num_cmd < MAX_NUM_CMD_COOK_2; num_cmd++)
        {
            if (strcmp((const char *)ptr_arr[0], cook2_cmd_user[num_cmd].cmd_name) == 0)
            {
                cook2_cmd_user[num_cmd].ptr_fun(ptr_arr[1]);
                break;
            }
        }
    }
}

static void UartCook2_rxTask(void *arg)
{
    uint8_t *dtmp = (uint8_t *)malloc(RD_BUF_SIZE_COOK_2);
    uint16_t dataLen = 0;

    while (1)
    {
        if (g_mcuCook2OtaRunning) 
        {
            vTaskDelay(100/portTICK_PERIOD_MS);
            continue;
        }
        int rxBytes_touch = uart_read_bytes(UART_NUM_COOK_2, dtmp + dataLen, 1, 1000/portTICK_PERIOD_MS);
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
                    uartCook2_handleFrameMcuTouch(dtmp, dataLen);
                }
            }
            dataLen = 0;
        }
    }
    free(dtmp);
    vTaskDelete(NULL);
}

void Uart_Cook_2_Initialize()
{
    const uart_config_t uart_config_cook_2 = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    uart_driver_install(UART_NUM_COOK_2, BUF_SIZE_COOK_2 * 2, RD_BUF_SIZE_COOK_2 * 2, 10, &s_uartQueue_cook2, 0);
    uart_param_config(UART_NUM_COOK_2, &uart_config_cook_2);
    uart_set_pin(UART_NUM_COOK_2, COOK_2_TXD_PIN, COOK_2_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    xTaskCreate(UartCook2_rxTask, "UartCook2_rxTask", 4*1024, NULL, 5, NULL);
    uartCook2_sendGetInfo();
}

/***********************************************/
