/**
 ******************************************************************************
 * @file    Uart_Mcu_Ra.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Uart_Mcu_Ra.h"
#include "gateway_config.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Uart_Mcu_Ra"

#ifndef DISABLE_LOG_ALL
#define UART_MCU_RA_LOG_INFO_ON
#endif

#ifdef UART_MCU_RA_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define BUF_SIZE_RA             (1050)
#define RD_BUF_SIZE_RA          (BUF_SIZE_RA)

#define RA_RXD_PIN              (GPIO_NUM_19)
#define RA_TXD_PIN              (GPIO_NUM_18)

#define MAX_NUM_CMD_RA          (10)
#define MAX_NUM_STR_RA          (2) //chi tach duoc thanh 2 chuoi ngan cach boi 1 ki tu ','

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
} ra_command_packet_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool g_mcuRaOtaRunning = false;
uint16_t ra_mcu_firm = 0;

QueueHandle_t s_uartQueue_ra;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void uartRa_HandleMcuReset(uint8_t* data_in);
void uartRa_handleVersion(uint8_t* data_in);
void uartRa_handleMcuUpdate(uint8_t* data_in);
void uartRa_handleHardResetCmd(uint8_t* data_in);

/*******************************************************************************
 * Command
 ******************************************************************************/
ra_command_packet_t ra_cmd_user[MAX_NUM_CMD_RA] =
{
    {"MCU_RESET", uartRa_HandleMcuReset},
    {"MCU_INFO", uartRa_handleVersion},
    {"UP", uartRa_handleMcuUpdate},
    {"HARD_RESET", uartRa_handleHardResetCmd},
};

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void uartRa_sendMeassage(char* str)
{
    if (g_mcuRaOtaRunning) return;
    uart_write_bytes(UART_NUM_RA, (char*)str, strlen(str));
    log_info("send: %s",str);
}

void uartRa_handleVersion(uint8_t* data_in)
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
    printf("Uart_Mcu_Ra: hw_ver %d, fw_ver %d, md_ver %d\n", hw_ver, fw_ver, md_ver);
}

void uartRa_sendGetInfo()
{
	uartRa_sendMeassage("[MCU_INFO,1]");
}

void uartRa_handleMcuUpdate(uint8_t* data_in)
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

void uartRa_handleHardResetCmd(uint8_t* data_in)
{
    GatewayConfig_hardResetInit();
}

void uartRa_HandleMcuReset(uint8_t* data_in)
{
	uartRa_sendGetInfo();
}

void uartRa_handleFrameMcuTouch(uint8_t *data_rcv, uint16_t length)
{
    uint8_t *buf_data_in = (uint8_t *)data_rcv;
    uint16_t i = 0;

    uint8_t *ptr_arr[MAX_NUM_STR_RA] = {NULL, NULL};
    uint8_t num_ptr = 0;

    if ((buf_data_in[0] == '[') && (buf_data_in[length - 1] == ']'))
    {
        ptr_arr[num_ptr] = buf_data_in + 1; //bo qua '['
        while (i < length)
        {
            if (buf_data_in[i] == ',')
            {

                num_ptr++;
                if (num_ptr == MAX_NUM_STR_RA) break;

                buf_data_in[i] = '\0'; //','-> '\0'
                ptr_arr[num_ptr] = buf_data_in + i + 1;
            }
            i++;
        }
        buf_data_in[length - 1] = '\0';
        uint8_t num_cmd = 0;

        for (num_cmd = 0; num_cmd < MAX_NUM_CMD_RA; num_cmd++)
        {
            if (strcmp((const char *)ptr_arr[0], ra_cmd_user[num_cmd].cmd_name) == 0)
            {
                ra_cmd_user[num_cmd].ptr_fun(ptr_arr[1]);
                break;
            }
        }
    }
}

static void UartRa_rxTask(void *arg)
{
    uint8_t *dtmp = (uint8_t *)malloc(RD_BUF_SIZE_RA);
    uint16_t dataLen = 0;

    while (1)
    {
        if (g_mcuRaOtaRunning) 
        {
            vTaskDelay(100/portTICK_PERIOD_MS);
            continue;
        }
        int rxBytes_touch = uart_read_bytes(UART_NUM_RA, dtmp + dataLen, 1, 1000/portTICK_PERIOD_MS);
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
                    uartRa_handleFrameMcuTouch(dtmp, dataLen);
                }
            }
            dataLen = 0;
        }
    }
    free(dtmp);
    vTaskDelete(NULL);
}

void Uart_Ra_Initialize()
{
    const uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    uart_driver_install(UART_NUM_RA, BUF_SIZE_RA * 2, RD_BUF_SIZE_RA * 2, 10, &s_uartQueue_ra, 0);
    uart_param_config(UART_NUM_RA, &uart_config);
    uart_set_pin(UART_NUM_RA, RA_TXD_PIN, RA_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    xTaskCreate(UartRa_rxTask, "UartRa_rxTask", 4*1024, NULL, 5, NULL);
}

/***********************************************/
