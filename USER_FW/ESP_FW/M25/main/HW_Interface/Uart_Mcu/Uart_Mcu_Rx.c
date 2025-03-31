/**
 ******************************************************************************
 * @file    Uart_Mcu_Rx.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Uart_Mcu_Rx.h"
#include "gateway_config.h"
#include "HTG_Utility.h"
#include "BLD_mcuRx.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Uart_Mcu_Rx"

#ifndef DISABLE_LOG_ALL
#define UART_MCU_RX_LOG_INFO_ON
#endif

#ifdef UART_MCU_RX_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define BUF_SIZE_RX             (1050)
#define RD_BUF_SIZE_RX          (BUF_SIZE_RX)

#define RX_RXD_PIN              (GPIO_NUM_12)
#define RX_TXD_PIN              (GPIO_NUM_13)

#define MAX_NUM_CMD_RX          (10)
#define MAX_NUM_STR_RX          (2) //chi tach duoc thanh 2 chuoi ngan cach boi 1 ki tu ','

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern uint16_t rx_mcu_firm;
extern uint16_t rx_mcu_hard;
extern uint16_t rx_mcu_model;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef void (*cmd_ptr_function)(uint8_t *);

typedef struct
{
    const char* cmd_name;
    cmd_ptr_function ptr_fun;
} rx_command_packet_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool g_mcuRxOtaRunning = false;
QueueHandle_t s_uartQueue_rx;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void uartRx_HandleMcuReset(uint8_t* data_in);
void uartRx_handleVersion(uint8_t* data_in);
void uartRx_handleMcuUpdate(uint8_t* data_in);

/*******************************************************************************
 * Command
 ******************************************************************************/
rx_command_packet_t rx_cmd_user[MAX_NUM_CMD_RX] =
{
    {"MCU_RESET", uartRx_HandleMcuReset},
    {"MCU_INFO", uartRx_handleVersion},
    {"UP", uartRx_handleMcuUpdate},
};

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void uartRx_sendMeassage(char* str)
{
    if (g_mcuRxOtaRunning) return;
    uart_write_bytes(UART_NUM_RX, (char*)str, strlen(str));
    log_info("send: %s",str);
}

void uartRx_sendMeassageNow(char* buf)
{
    char buffer[120] = "";
    uint8_t cks = calculateChecksumSendUart((uint8_t*)buf, strlen(buf));
    sprintf((char*)buffer, "%s%02X", buf, cks);
    uartRx_sendMeassage(buffer);
}

void uartRx_handleVersion(uint8_t* data_in)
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
    printf("Uart_Mcu_Rx: hw_ver %d, fw_ver %d, md_ver %d\n", hw_ver, fw_ver, md_ver);

    rx_mcu_firm = fw_ver;
    rx_mcu_hard = hw_ver;
    rx_mcu_model = md_ver;
}

void uartRx_sendGetInfo()
{
	uartRx_sendMeassageNow("[MCU_INFO,0,]");
}

void uartRx_handleMcuUpdate(uint8_t* data_in)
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
}

void uartRx_HandleMcuReset(uint8_t* data_in)
{
	uartRx_sendGetInfo();
}

void uartRx_handleFrameMcuTouch(uint8_t *data_rcv, uint16_t length)
{
    uint8_t *buf_data_in = (uint8_t *)data_rcv;
    uint16_t i = 0;

    uint8_t *ptr_arr[MAX_NUM_STR_RX] = {NULL, NULL};
    uint8_t num_ptr = 0;

    if ((buf_data_in[0] == '[') && (buf_data_in[length - 1] == ']'))
    {
        ptr_arr[num_ptr] = buf_data_in + 1; //bo qua '['
        while (i < length)
        {
            if (buf_data_in[i] == ',')
            {

                num_ptr++;
                if (num_ptr == MAX_NUM_STR_RX) break;

                buf_data_in[i] = '\0'; //','-> '\0'
                ptr_arr[num_ptr] = buf_data_in + i + 1;
            }
            i++;
        }
        buf_data_in[length - 1] = '\0';
        uint8_t num_cmd = 0;

        for (num_cmd = 0; num_cmd < MAX_NUM_CMD_RX; num_cmd++)
        {
            if (strcmp((const char *)ptr_arr[0], rx_cmd_user[num_cmd].cmd_name) == 0)
            {
                rx_cmd_user[num_cmd].ptr_fun(ptr_arr[1]);
                break;
            }
        }
    }
}

static void UartRx_rxTask(void *arg)
{
    uint8_t *dtmp = (uint8_t *)malloc(RD_BUF_SIZE_RX);
    uint16_t dataLen = 0;

    while (1)
    {
        if (g_mcuRxOtaRunning) 
        {
            vTaskDelay(100/portTICK_PERIOD_MS);
            continue;
        }
        int rxBytes_touch = uart_read_bytes(UART_NUM_RX, dtmp + dataLen, 1, 1000/portTICK_PERIOD_MS);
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
                    uartRx_handleFrameMcuTouch(dtmp, dataLen);
                }
            }
            dataLen = 0;
        }
    }
    free(dtmp);
    vTaskDelete(NULL);
}

void Uart_Rx_Initialize()
{
    const uart_config_t uart_config = {
        .baud_rate = 38400,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    uart_driver_install(UART_NUM_RX, BUF_SIZE_RX * 2, RD_BUF_SIZE_RX * 2, 10, &s_uartQueue_rx, 0);
    uart_param_config(UART_NUM_RX, &uart_config);
    uart_set_pin(UART_NUM_RX, RX_TXD_PIN, RX_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    xTaskCreate(UartRx_rxTask, "UartRx_rxTask", 4*1024, NULL, 5, NULL);
}

/***********************************************/
