/**
 ******************************************************************************
 * @file    BLD_mcuRa.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "BLD_mcuRa.h"
#include "Uart_Mcu_Ra.h"
#include "OTA_http.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "BLD_RA"

#ifndef DISABLE_LOG_ALL
#define BLD_MCU_RA_LOG_INFO_ON
#endif

#ifdef BLD_MCU_RA_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define OK (1)
#define NG (0)

#define NUM_OF_AREA                 4               // Có thể nhận lại trong command signature
#define FLASH_ADDR_START            0x00000000      // Address begin main code memory R7FA4E10D2

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool checkStateOtaRa;
extern bool g_mcuRaOtaRunning;
extern const esp_partition_t *partition;
extern QueueHandle_t s_uartQueue_ra;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef struct 
{
    uint8_t koa;            /* Kind of the area */
    uint32_t sad;           /* Start address */
    uint32_t ead;           /* End address */
    uint32_t eau;           /* Erase access unit */
    uint32_t wau;           /* Write access unit */
    uint32_t rau;           /* Read access unit */
    uint32_t cau;           /* CRC access unit */
} areas_info_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
uint16_t ra_mcu_firm = 0;
uint16_t ra_mcu_hard = 0;
uint16_t ra_mcu_model = 0;

areas_info_t area_info[NUM_OF_AREA];

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void bldMcuRa_updateInfoMcu(uint16_t hard, uint16_t firm, uint16_t model)
{
    ra_mcu_firm = firm;
    ra_mcu_hard = hard;
    ra_mcu_model = model;
}

void bldMcuRa_pinInit()
{
    /* Config for MD_PIN */
    esp_rom_gpio_pad_select_gpio(RA_MD_PIN);
    gpio_set_direction(RA_MD_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(RA_MD_PIN, 1);
    /* Config for RES_PIN */
    esp_rom_gpio_pad_select_gpio(RA_RES_PIN);
    gpio_set_direction(RA_RES_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(RA_RES_PIN, 1);
    log_warning("Pin Init!");
}

void bldMcuRa_pinDeinit()
{
    /* Deinit for MD_PIN, RES_PIN */
    gpio_set_direction(RA_MD_PIN, GPIO_MODE_DISABLE);
    gpio_set_direction(RA_RES_PIN, GPIO_MODE_DISABLE);
    log_warning("Pin Deinit!");
}

void bldMcuRa_bootModeEntry()
{
    log_warning("Entry Boot Mode");
    gpio_set_level(RA_MD_PIN, 0);
    gpio_set_level(RA_RES_PIN, 0);
    vTaskDelay(10/portTICK_PERIOD_MS); 
    gpio_set_level(RA_RES_PIN, 1);              /* RES# = 1 */
    vTaskDelay(10/portTICK_PERIOD_MS);
}

void bldMcuRa_bootModeRelease()
{
    log_warning("Release Boot Mode");
    gpio_set_level(RA_MD_PIN, 1);               /* MD = high : single chip mode */
    gpio_set_level(RA_RES_PIN, 0);              /* RES# = 0 */
    vTaskDelay(10/portTICK_PERIOD_MS);          /* Wait for 10ms over */
    gpio_set_level(RA_RES_PIN, 1);              /* RES# = 1 */
}

static void SCIVoice_changeTo(uint32_t baud, bool isNoQueue)
{
    vTaskDelay(52/portTICK_PERIOD_MS);          /* Wait for 52ms over */
    uart_set_baudrate(UART_NUM_RA, baud);
}

static void BootModeRelease(uint8_t mode)
{
    xQueueReset(s_uartQueue_ra);
    uart_flush_input(UART_NUM_RA);
    g_mcuRaOtaRunning = false;

    SCIVoice_changeTo(115200, false);
    
    log_warning("Release Boot Mode: %s", mode == OK ? "BLD OK": "BLD_FAIL");
    bldMcuRa_bootModeRelease();
    bldMcuRa_pinDeinit();
}

static void log_buf_mcuRsp(uint8_t* buf, uint16_t len)
{
    printf("Respond Mcu: \n");
    for (int i = 0; i < len; i++)
    {
        printf("%02X ", buf[i]);
    }
    printf("\n");
}

uint8_t bldMcuRa_checksum(uint8_t* buf, uint16_t length)
{
    uint8_t cks = 0;
    for (uint16_t i = 0; i < length; i++)
    {
        cks += buf[i];
    }
    return (uint8_t)cks;
}

void bldMcuRa_sendMcuFrame(uint8_t* buf, uint16_t length)
{
    uart_write_bytes(UART_NUM_RA, (char *)buf, length);
    uart_wait_tx_done(UART_NUM_RA, 10/portTICK_PERIOD_MS);
} 

void bldMcuRa_swapBytes(uint8_t *buf, int start, int step) 
{
    for (int i = start; i < start + step; i += 2) 
    {
        uint8_t temp = buf[i];
        buf[i] = buf[i + 1];
        buf[i + 1] = temp;
    }
}

bool bldMcuRa_receiveOk(uint8_t* bufout, uint16_t bufsize, uint16_t* lenCoreBslOut, uint16_t lenExpect)
{
    uint16_t timeOutCount = 1000;
    bool ret;
    ret = true;
    uint16_t len = 0;

    while (len < lenExpect)
    {
        uart_get_buffered_data_len(UART_NUM_RA, (size_t*)&len);
        vTaskDelay(3/portTICK_PERIOD_MS);
        timeOutCount--;

        if (timeOutCount == 0)
        {
            len = uart_read_bytes(UART_NUM_RA, bufout, bufsize, 0);
            log_buf_mcuRsp(bufout, len);
            log_error("Timeout Recsize: len %d, time %d\n", len, timeOutCount);
            return false;
        }
    }
    
    len = uart_read_bytes(UART_NUM_RA, bufout, bufsize, 0);
    // log_buf_mcuRsp(bufout, len);

    if (len != lenExpect) return false;

    if (bufout[0] != 0x81 || bufout[len - 1] != 0x03) return false;

    uint8_t cks = bldMcuRa_checksum(bufout + 1, len - 3);
    cks = cks + bufout[len - 2];
    if (cks != 0) return false;

    *lenCoreBslOut = ((uint16_t)bufout[1] << 8) + bufout[2];
    return (ret);
}

bool bldMcuRa_synchonous()
{
    uint8_t byteSyn = 0x00;
    uint16_t timeout = 10;
    bldMcuRa_sendMcuFrame(&byteSyn, 1);

    while (timeout--)
    {
        uint8_t byteRev;
        bldMcuRa_sendMcuFrame(&byteSyn, 1);

        int rxBytes = uart_read_bytes(UART_NUM_RA, &byteRev, 1, 100/portTICK_PERIOD_MS);
        if (rxBytes < 0) continue;

        if (rxBytes == 1)
        {
            if (byteRev == 0x00)
            {
                byteSyn = 0x55;
                bldMcuRa_sendMcuFrame(&byteSyn, 1);

                rxBytes = uart_read_bytes(UART_NUM_RA, &byteRev, 1, 100/portTICK_PERIOD_MS);
                if (rxBytes < 0) return false;

                if (byteRev == 0xC6) return true;
                else return false;
            }
        }
    }
    return false;
}

bool bldMcuRa_inquiry()
{
    uint8_t fr[6] = {0x01, 0x00, 0x01, 0x00, 0xFF, 0x03};
    bldMcuRa_sendMcuFrame((uint8_t*)fr, 6);
    
    uint8_t buf[15] = {0xFF};
    uint16_t lenCore;
    if (bldMcuRa_receiveOk((uint8_t*)buf, 15, &lenCore, 15) == false) return false;

    if (buf[3] == 0x00 && buf[4] == 0x00) return true;
    else return false;
}

bool bldMcuRa_changeBaud(uint32_t baud)
{
    uint8_t fr[10] = {0x01, 0x00, 0x05, 0x34, 0x00, 0x00, 0x25, 0x80, 0x22, 0x03};
    fr[4] = baud >> 24;
    fr[5] = baud >> 16;
    fr[6] = baud >> 8;
    fr[7] = baud;
    fr[8] = 0 - bldMcuRa_checksum(&fr[1], 7);
    bldMcuRa_sendMcuFrame((uint8_t*)fr, 10);

    uint8_t buf[15] = {0xFF};
    uint16_t lenCore;
    if (bldMcuRa_receiveOk((uint8_t*)buf, 15, &lenCore, 15) == false) return false;

    if (buf[3] == 0x34 && buf[4] == 0x00) return true;
    else return false;
}

bool bldMcuRa_getSignature()
{
    uint8_t fr[6] = {0x01, 0x00, 0x01, 0x3A, 0xC5, 0x03};
    bldMcuRa_sendMcuFrame((uint8_t*)fr, 6);

    uint8_t buf[47] = {0xFF};
    uint16_t lenCore;
    if (bldMcuRa_receiveOk((uint8_t*)buf, 47, &lenCore, 47) == false) return false;

    if (buf[3] == 0x3A) 
    {
        log_buf_mcuRsp(buf, 47);
        return true;
    }
    else return false;
}

bool bldMcuRa_getAreaInfo()
{
    uint8_t fr[7] = {0x01, 0x00, 0x02, 0x3B, 0x00, 0xC3, 0x03};
    uint8_t buf[31] = {0xFF};
    uint16_t lenCore;

    for (uint8_t i = 0; i < NUM_OF_AREA; i++)
    {
        fr[4] = i; fr[5] = 0 - bldMcuRa_checksum(&fr[1], 4);
        bldMcuRa_sendMcuFrame((uint8_t*)fr, 7);

        if (bldMcuRa_receiveOk((uint8_t*)buf, 31, &lenCore, 31) == false) return false;
        if (buf[3] != 0x3B) return false;
        area_info[i].koa = buf[4];

        bldMcuRa_swapBytes(buf, 5, 4);
        bldMcuRa_swapBytes(buf, 9, 4);
        bldMcuRa_swapBytes(buf, 13, 4);
        bldMcuRa_swapBytes(buf, 17, 4);
        bldMcuRa_swapBytes(buf, 21, 4);
        bldMcuRa_swapBytes(buf, 25, 4);

        area_info[i].sad = *((uint32_t*)&buf[5]);
        area_info[i].ead = *((uint32_t*)&buf[9]);
        area_info[i].eau = *((uint32_t*)&buf[13]);
        area_info[i].wau = *((uint32_t*)&buf[17]);
        area_info[i].rau = *((uint32_t*)&buf[21]);
        area_info[i].cau = *((uint32_t*)&buf[25]);
    }

    for (uint8_t j = 0; j < NUM_OF_AREA; j++)
    {
        printf(" koa: %d, sad: %08lX, ead: %08lX, eau: %08lX, wau: %08lX, rau: %08lX, cau: %08lX\n", area_info[j].koa, 
                                                                                                    area_info[j].sad, 
                                                                                                    area_info[j].ead, 
                                                                                                    area_info[j].eau, 
                                                                                                    area_info[j].wau, 
                                                                                                    area_info[j].rau, 
                                                                                                    area_info[j].cau);
    }
    return true;
}

bool bldMcuRa_eraseCommand()
{
    uint8_t fr[14] = {0x01, 0x00, 0x09, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0xFF, 0xFF, 0xE0, 0x03};
    bldMcuRa_sendMcuFrame((uint8_t*)fr, 14);

    uint8_t buf[15] = {0xFF};
    uint16_t lenCore;
    if (bldMcuRa_receiveOk((uint8_t*)buf, 15, &lenCore, 15) == false) return false;

    if (buf[3] == 0x12 && buf[4] == 0x00) return true;
    else return false;
}

bool bldMcuRa_writeCommand()
{
    uint8_t fr[14] = {0x01, 0x00, 0x09, 0x13, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0xFF, 0xFF, 0xDF, 0x03};
    bldMcuRa_sendMcuFrame((uint8_t*)fr, 14);

    uint8_t buf[15] = {0xFF};
    uint16_t lenCore;
    if (bldMcuRa_receiveOk((uint8_t*)buf, 15, &lenCore, 15) == false) return false;

    if (buf[3] == 0x13 && buf[4] == 0x00) return true;
    else return false;
}

bool bldMcuRa_commandSendDataBlock(uint8_t* data, uint16_t len, uint32_t addr)
{
    if (len > 1024 || len == 0) return false;

    uint8_t* fr = (uint8_t*)calloc(len + 6, 1);
    fr[0] = 0x81; 
    fr[1] = (len + 1) >> 8;
    fr[2] = (len + 1) & 0xFF;
    fr[3] = 0x13;
    memcpy(fr + 4, data, len);

    uint8_t cks = 0 - bldMcuRa_checksum(&fr[1], len + 3);
    fr[len + 6 - 2] = cks;
    fr[len + 6 - 1] = 0x03;
    bldMcuRa_sendMcuFrame((uint8_t*)fr, len + 6);
    free(fr);

    uint8_t buf[15] = {0xFF};
    uint16_t lenCore;
    if (bldMcuRa_receiveOk((uint8_t*)buf, 15, &lenCore, 15) == false) return false;

    if (buf[3] == 0x13 && buf[4] == 0x00) return true;
    else return false;
}

bool bldMcuRa_commandSendData()
{
    uint32_t writeIndex;
    uint32_t writeAddress = 0;
    uint8_t bufData[1024] = {0};

    if (bldMcuRa_writeCommand() == false)
    {
        return false;
    }

    printf(" write command ok, start program...\n");
    for (uint8_t i = 0; i < NUM_OF_AREA; i++)
    {
        if (area_info[i].koa == 0x00)
        {
            if (area_info[i].wau > 1024) return false;

            uint32_t numOfUnit = area_info[i].ead - area_info[i].sad + 1;
            numOfUnit /= area_info[i].wau;
            printf("  num unit idx kind %d: %ld\n", i, numOfUnit);

            for (writeIndex = 0; writeIndex < numOfUnit; writeIndex++)
            {
                if (writeAddress % 10240 == 0)
                {
                    printf("   %ld.addr: %08lX\n", writeIndex, writeAddress);
                }
                if (OTA_binDataReadFromPartition(writeAddress, bufData, area_info[i].wau) == false)
                {
                    log_error("read fail %lX", writeAddress);
                    log_buf_mcuRsp(bufData, area_info[i].wau);
                }
                if (bldMcuRa_commandSendDataBlock(bufData, area_info[i].wau, (writeAddress+ FLASH_ADDR_START)) == false)
                {
                    return false;
                }
                writeAddress += area_info[i].wau;
            }
        }
    }

    return true;
}

bool bldMcuRa_checkData()
{
    uint8_t fr[14] = {0x01, 0x00, 0x09, 0x15, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0xFF, 0xFF, 0xDD, 0x03};
    uint8_t fr_ok[15] = {0x81, 0x00, 0x0A, 0x15, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFE, 0x03};

    bldMcuRa_sendMcuFrame((uint8_t*)fr, 14);

    uint32_t writeIndex;
    uint32_t writeAddress = 0;
    uint32_t numOfUnit = 512;
    uint8_t bufSend[1024] = {0xFF};
    uint8_t buf[1024 + 6] = {0xFF};

    for (writeIndex = 0; writeIndex < numOfUnit; writeIndex++)
    {
        uint16_t lenCore;
        if (writeAddress % 10240 == 0)
        {
            printf(" idx read: %ld\n", writeIndex);
        }
        if (bldMcuRa_receiveOk((uint8_t*)buf, 1030, &lenCore, 1030) == false) return false;

        if (buf[3] != 0x15) return false;
        if (lenCore == 1025)
        {
            OTA_binDataReadFromPartition(writeAddress, bufSend, 1024);
            if (memcmp(&buf[4], bufSend, 1024) != 0) return false;
            writeAddress += 1024;
        }
        else return false;

        if (writeIndex < 511)
        {
            bldMcuRa_sendMcuFrame((uint8_t*)fr_ok, 15);
        }
    }
    return true;
}

static void bldMcuRa_task(void *prg)
{
    vTaskDelay(500/portTICK_PERIOD_MS);
    g_mcuRaOtaRunning = true;
    vTaskDelay(500/portTICK_PERIOD_MS);

    bldMcuRa_pinInit();
    SCIVoice_changeTo(9600, true);

    while(1)
    {       
        bldMcuRa_bootModeEntry();
        uart_flush_input(UART_NUM_RA);
        log_warning("Synchonous Prepare...");
        vTaskDelay(100/portTICK_PERIOD_MS);

        if (bldMcuRa_synchonous() == true)
        {
            log_warning("Synchonous Ok");
        }
        else
        {
            log_error("Synchonous Fail");
            BootModeRelease(NG);
            goto ota_done1;
        }

        if (bldMcuRa_inquiry() == true)
        {
            log_warning("Inquiry Ok");
        }
        else
        {
            log_error("Inquiry Fail");
            BootModeRelease(NG);
            goto ota_done1;
        }

        if (bldMcuRa_changeBaud(115200) == true)
        {
            vTaskDelay(3/portTICK_PERIOD_MS);
            SCIVoice_changeTo(115200, true);
            log_warning("Change Baud Ok");
        }
        else 
        {
            log_error("Change Baud Fail");
            BootModeRelease(NG);
            goto ota_done1;
        }

        if (bldMcuRa_getSignature() == true)
        {
            log_warning("Get Signature Ok");
        }
        else 
        {
            log_error("Get Signature Fail");
            BootModeRelease(NG);
            goto ota_done1;
        }

        if (bldMcuRa_getAreaInfo() == true)
        {
            log_warning("Get Info Areas Ok");
        }
        else 
        {
            log_error("Get Info Areas Fail");
            BootModeRelease(NG);
            goto ota_done1;
        }

        if (bldMcuRa_eraseCommand() == true)
        {
            log_warning("Erase Ok");
        }
        else 
        {
            log_error("Erase Fail");
            BootModeRelease(NG);
            goto ota_done1;
        }

        if (bldMcuRa_commandSendData() == true)
        {
            log_warning("Program Ok");
        }
        else 
        {
            log_error("Program Fail");
            BootModeRelease(NG);
            goto ota_done1;
        }

        if (bldMcuRa_checkData() == true)
        {
            log_warning("Check Data Ok");
        }
        else 
        {
            log_error("Check Data Fail");
            BootModeRelease(NG);
            goto ota_done1;
        }
       
        BootModeRelease(OK);

    ota_done1:
        log_warning("Done");
        checkStateOtaRa = false;
        vTaskDelay(100/portTICK_PERIOD_MS);
        vTaskDelete(NULL);  
    }
}

void bldMcuRa_taskUpdate()
{
    if (g_mcuRaOtaRunning) 
    {
        log_error("Task OTA for mcu ra is running");
        return;
    }
    xTaskCreate(bldMcuRa_task, "bldMcuRa_task", 4096, NULL, 5, NULL);
}

/***********************************************/
