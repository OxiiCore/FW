/**
 ******************************************************************************
 * @file    i2cSensor.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "i2cSensor.h"
#include "BLE_Mesh_handler.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "I2C_Sensor"

#ifndef DISABLE_LOG_ALL
#define I2C_SENSOR_LOG_INFO_ON
#endif

#ifdef I2C_SENSOR_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define I2C_MASTER_TX_BUF_DISABLE   0                       /*!< I2C master doesn't need buffer */
#define I2C_MASTER_RX_BUF_DISABLE   0                       /*!< I2C master doesn't need buffer */

#define I2C_MASTER_FREQ_HZ          (100000)                /*!< I2C master clock frequency */
#define SENSOR_SLAVE_ADDR           (0x44)                  /*!< slave address for SHT31 sensor */

#define WRITE_BIT                   I2C_MASTER_WRITE        /*!< I2C master write */
#define READ_BIT                    I2C_MASTER_READ         /*!< I2C master read */

#define ACK_CHECK_EN                0x1                     /*!< I2C master will check ack from slave*/
#define ACK_CHECK_DIS               0x0                     /*!< I2C master will not check ack from slave */
#define ACK_VAL                     0x0                     /*!< I2C ack value */
#define NACK_VAL                    0x1                     /*!< I2C nack value */

#define MAX_BYTE_DATA               6
#define BYTE_CRC_TEMP               3
#define BYTE_CRC_HUMI               6                     

/*******************************************************************************
 * Variables
 ******************************************************************************/
data_sensor_t info_sensor = {
    .temperature = 30.00,
    .humidity = 50.00,
};

/*******************************************************************************
 * I2C Functions
 ******************************************************************************/
static esp_err_t I2C_Sensor_read(uint8_t *data_rd, size_t size)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (SENSOR_SLAVE_ADDR << 1) | READ_BIT, ACK_CHECK_EN);
    if (size > 1) 
    {
        i2c_master_read(cmd, data_rd, size - 1, ACK_VAL);
    }
    i2c_master_read_byte(cmd, data_rd + size - 1, NACK_VAL);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_NUM_SENSOR, cmd, 1000 / portTICK_RATE_MS);
    i2c_cmd_link_delete(cmd);
    return ret;
}

static esp_err_t I2C_Sensor_write(uint8_t *data_wr, size_t size)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (SENSOR_SLAVE_ADDR << 1) | WRITE_BIT, ACK_CHECK_EN);
    i2c_master_write(cmd, data_wr, size, ACK_CHECK_EN);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_NUM_SENSOR, cmd, 1000 / portTICK_RATE_MS);
    i2c_cmd_link_delete(cmd);
    return ret;
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
static uint8_t I2C_Sensor_check_crc8(uint8_t *data, size_t length) 
{
    uint8_t crc = 0xFF;
    uint8_t polynomial = 0x31;

    for (size_t i = 0; i < length; i++) 
    {
        crc ^= data[i];
        
        for (uint8_t bit = 0; bit < 8; bit++) 
        {
            if (crc & 0x80) {
                crc = (crc << 1) ^ polynomial;
            } 
            else {
                crc <<= 1;
            }
        }
    }

    return crc;
}

static uint16_t I2C_Sensor_combine_bytes(uint8_t msb, uint8_t lsb) 
{
    uint16_t result = ((uint16_t)msb << 8) | (uint16_t)lsb;
    return result;
}

static float I2C_Sensor_calculate_temperature(uint16_t value) 
{
    float result = ((((float)value/65535)*175) - 45);
    return result;
}

static float I2C_Sensor_calculate_humidity(uint16_t value) 
{
    float result = (((float)value/65535)*100);
    return result;
}

/*******************************************************************************
 * Task Process Sensor
 ******************************************************************************/
static void I2C_Sensor_task(void *arg)
{
    uint8_t cmd_write[2] = {0x2C, 0x06};
    uint8_t byte_crc_temp, byte_crc_humi;
    uint8_t data_rev[MAX_BYTE_DATA] = {0};

    while (1) 
    {
        I2C_Sensor_write(cmd_write, 2);
        I2C_Sensor_read(data_rev, MAX_BYTE_DATA);
        vTaskDelay(5000/portTICK_PERIOD_MS);

        byte_crc_temp = I2C_Sensor_check_crc8(data_rev, 2);
        byte_crc_humi = I2C_Sensor_check_crc8(data_rev+3, 2);

        if ((byte_crc_temp != data_rev[BYTE_CRC_TEMP-1]) || (byte_crc_humi != data_rev[BYTE_CRC_HUMI-1]))
        {
            log_error("sensor check crc error");
        }
        else
        {
            info_sensor.temperature = I2C_Sensor_calculate_temperature(I2C_Sensor_combine_bytes(data_rev[0], data_rev[1]));
            info_sensor.humidity = I2C_Sensor_calculate_humidity(I2C_Sensor_combine_bytes(data_rev[3], data_rev[4]));
            log_info("Temperature %2.2f, Humidity %2.2f", info_sensor.temperature, info_sensor.humidity);
        }
    }

    vTaskDelete(NULL);
}

/*******************************************************************************
 * Initialize Functions
 ******************************************************************************/
void I2C_Sensor_Initialize()
{
    esp_err_t err = ESP_OK;

    i2c_config_t conf;
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = SENSOR_SDA_PIN;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_io_num = SENSOR_SCL_PIN;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = I2C_MASTER_FREQ_HZ;

    err = i2c_param_config(I2C_NUM_SENSOR, &conf);
    if (err != ESP_OK) {
        log_error("I2C param config failed: %s", esp_err_to_name(err));
        return;
    }
    
    err = i2c_driver_install(I2C_NUM_SENSOR, conf.mode, I2C_MASTER_RX_BUF_DISABLE, I2C_MASTER_TX_BUF_DISABLE, 0);
    if (err != ESP_OK) {
        log_error("I2C driver install failed: %s", esp_err_to_name(err));
        return;
    }

    xTaskCreatePinnedToCore(I2C_Sensor_task, "I2C_Sensor_task", 4*1024, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
}

/***********************************************/
