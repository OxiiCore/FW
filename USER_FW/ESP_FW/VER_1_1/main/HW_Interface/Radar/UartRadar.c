/**
 ******************************************************************************
 * @file    UartRadar.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "UartRadar.h"
#include "i2cSensor.h"
#include "BLE_Mesh_handler.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Uart_Radar"

#ifndef DISABLE_LOG_ALL
#define UART_RADAR_LOG_INFO_ON
#endif

#ifdef UART_RADAR_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define BUF_SIZE_RADAR          (1050)
#define RD_BUF_SIZE_RADAR       (BUF_SIZE_RADAR)

#define RADAR_RXD_PIN           (GPIO_NUM_23)
#define RADAR_TXD_PIN           (GPIO_NUM_21)
#define RADAR_HUMAN_DETECT      (GPIO_NUM_22)

#define MAX_RANGE_CHANGE        10

#define STATE_ON                1
#define STATE_OFF               0

/*******************************************************************************
 * Variables
 ******************************************************************************/
data_radar_t info_radar = {
    .human_detect = false,
    .state_detect = false,
    .range = 0,
};

static data_radar_t info_radar_old = {
    .human_detect = false,
    .state_detect = false,
    .range = 0,
};

static uint8_t count_human_detect[2] = {0};

static QueueHandle_t s_uartQueue_radar;

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
static void uartRadar_sendMeassage(char* str)
{
    uart_write_bytes(UART_NUM_RADAR, (char*)str, strlen(str));
    log_info("send: %s", str);
}

static void uartRadar_processData(bool state, uint16_t value)
{
    bool human_detect_temp = (bool)gpio_get_level(RADAR_HUMAN_DETECT);

    if (human_detect_temp == true) count_human_detect[STATE_ON]++;
    else count_human_detect[STATE_OFF]++;

    if (count_human_detect[STATE_ON] > 5) {
        info_radar.human_detect = true;
        // log_error("Human_Detect: [%d]", info_radar.human_detect);
        count_human_detect[STATE_ON] = 0;
        count_human_detect[STATE_OFF] = 0;
    }
    else if (count_human_detect[STATE_OFF] > 5) {
        info_radar.human_detect = false;
        // log_error("Human_Detect: [%d]", info_radar.human_detect);
        count_human_detect[STATE_ON] = 0;
        count_human_detect[STATE_OFF] = 0;
    }

    if (info_radar.human_detect != info_radar_old.human_detect) 
    {
        info_radar_old.human_detect = info_radar.human_detect;
        BLE_Mesh_srv_send_level_status_to_mobile(TID_CP_SENSOR_DETECT, (uint8_t)info_radar.human_detect, 1);
        BLE_Mesh_srv_send_level_set_to_node(TID_UP_SENSOR_DETECT, (uint8_t)info_radar.human_detect, ADR_GATEWAY_EW3, 1);
    }

    // info_radar.state_detect = state;
    // info_radar.range = value;
    // log_info("State %d -> Range %d", info_radar.state_detect, info_radar.range);
}

static void uartRadar_handleFrameMcuRadar(char *data_rcv, uint16_t length)
{
    // log_info("receive %d byte : %s", length, data_rcv);
    // if (length < 7)
    // {
    //     char *state_on = NULL, *state_off = NULL;
    //     state_on = strstr(data_rcv, "ON");
    //     state_off = strstr(data_rcv, "OFF");

    //     if (state_on != NULL) {
    //         info_radar_old.state_detect = true;
    //     }
    //     else if (state_off != NULL) {
    //         info_radar_old.state_detect = false;
    //     }
    // }
    // else
    // {
    //     char *range = NULL, *ptok_1 = NULL, *ptok_2 = NULL;
    //     range = strstr(data_rcv, "Range");

    //     if (range != NULL) {
    //         ptok_1 = strtok(range, " ");
    //         ptok_2 = strtok(NULL, " ");
    //         info_radar_old.range = atoi(ptok_2);
    //     }
    // }
    uartRadar_processData(info_radar_old.state_detect, info_radar_old.range);
}

/*******************************************************************************
 * Task Process Radar
 ******************************************************************************/
static void UartRadar_rxTask(void *arg)
{
    uint8_t *dtmp_radar = (uint8_t *)malloc(RD_BUF_SIZE_RADAR);
    uint16_t dataLen_radar = 0;

    while (1)
    {
        int rxBytes_radar = uart_read_bytes(UART_NUM_RADAR, dtmp_radar + dataLen_radar, 1, 1000/portTICK_RATE_MS);
        if (rxBytes_radar <= 0)
        {
            continue;
        }
        dataLen_radar += rxBytes_radar;
        // printf("%c", dtmp_radar[dataLen_radar - 1]);
        if (dtmp_radar[dataLen_radar - 1] == '\n')
        {
            if (dataLen_radar > 1)
            {
                dtmp_radar[dataLen_radar] = '\0';
                uartRadar_handleFrameMcuRadar((char*)dtmp_radar, dataLen_radar);
            }
            dataLen_radar = 0;
        }
    }
    free(dtmp_radar);
    vTaskDelete(NULL);
}

/*******************************************************************************
 * Initialize Functions
 ******************************************************************************/
static void Uart_Radar_Initialize()
{
    const uart_config_t uart_config_radar = {
        .baud_rate = 256000,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    uart_driver_install(UART_NUM_RADAR, RD_BUF_SIZE_RADAR * 2, RD_BUF_SIZE_RADAR * 2, 10, &s_uartQueue_radar, 0);
    uart_param_config(UART_NUM_RADAR, &uart_config_radar);
    uart_set_pin(UART_NUM_RADAR, RADAR_TXD_PIN, RADAR_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    xTaskCreatePinnedToCore(UartRadar_rxTask, "UartRadar_rxTask", 4*1024, (void *)CPU_CORE_1, 5, NULL, CPU_CORE_1);
}

static void Gpio_Radar_Initialize()
{
    gpio_config_t io_conf;
    // Disable interrupt
    io_conf.intr_type = GPIO_INTR_DISABLE;
    // Set as input mode
    io_conf.mode = GPIO_MODE_INPUT;
    // Bit mask of the pin to configure
    io_conf.pin_bit_mask = (1ULL << RADAR_HUMAN_DETECT);
    // Disable pull-down mode
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    // Enable pull-up mode
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&io_conf);
}

void Radar_Initialize()
{
    Uart_Radar_Initialize();
    Gpio_Radar_Initialize();
    // I2C_Sensor_Initialize();
}

/***********************************************/
