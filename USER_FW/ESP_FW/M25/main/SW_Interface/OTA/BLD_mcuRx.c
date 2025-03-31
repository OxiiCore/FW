/**
 ******************************************************************************
 * @file    BLD_mcuRx.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "BLD_mcuRx.h"
#include "Uart_Mcu_Rx.h"
#include "OTA_http.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "BLD_RX"

#ifndef DISABLE_LOG_ALL
#define BLD_MCU_RX_LOG_INFO_ON
#endif

#ifdef BLD_MCU_RX_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define ROMVOL_64KB     (64*1024)
#define ROMVOL_128KB    (128*1024)
#define ROMVOL_256KB    (256*1024)

#define TARGET_ROMVOL   ROMVOL_256KB

#if (TARGET_ROMVOL == ROMVOL_64KB)
#define WRITING_HEAD_ADD    ((uint32_t)0xFFFF0000)
#elif (TARGET_ROMVOL == ROMVOL_128KB)
#define WRITING_HEAD_ADD    ((uint32_t)0xFFFE0000)
#elif (TARGET_ROMVOL == ROMVOL_256KB)
#define WRITING_HEAD_ADD    ((uint32_t)0xFFFC0000)
#endif

#define READING_HEAD_ADD    WRITING_HEAD_ADD

#define MDES_ADD            ((uint32_t)0xFFFFFF80)      /* MDE value xem la big (0xfffffff8) hay little (0xffffffff) endian */

#define REV(n)  ((n<<24) | (((n>>16)<<24)>>16) | (((n<<16)>>24)<<16) | (n>>24))

#define WRITING_TIME    ((uint32_t)(TARGET_ROMVOL/256))
#define READING_TIME    WRITING_TIME
#define RES_BUF_SIZE    (262)

#define OK              (1)
#define NG              (0)
#define ERRLOOP_ON      (1)
#define ERRLOOP_OFF     (0)
#define INTERVAL_ON     (1)
#define INTERVAL_OFF    (0)

#define RES_ACK_NORMAL      (0x06)      /* ACK: Normal */
#define RES_ACK_ID          (0x16)      /* ACK: ID code check request */
#define RES_ACK_BERS_EXSPC  (0x46)      /* ACK: Block Erase (extended specifications) */
#define RES_ACK_MERSMD      (0x56)      /* ACK: Transition to erase ready */

#define ARRAY_SIZE_OF(a)    (sizeof(a)/sizeof(a[0]))

#define BUF_SIZE            1024        /* Buffer size */
#define BAURATE_MAX_BLD     230400      /* Baud rate max of BLD */

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool checkStateOtaRx;
extern bool g_mcuRxOtaRunning;
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint8_t otaPhase;
extern const esp_partition_t *partition;
extern QueueHandle_t s_uartQueue_rx;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef struct BOOT_CMD_s
{
    uint32_t TrnSize; /* expected value of the transmit size of command */
    uint32_t RecSize; /* expected value of the receive size of response */
    uint8_t ACKRes;   /* ACK value of response */
    uint8_t *Command; /* boot command sequence data pointer */
} BOOT_CMD_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
static uint8_t ResponseBuffer[RES_BUF_SIZE];        /* Buffer of Command Response */
static uint8_t TransferMode;                        /* Transfer Mode */
static uint8_t ReceiveMode;                         /* Receive Mode */
static uint8_t IDProtectMode;                       /* ID Protect Mode */
static uint32_t BufferIndex;                        /* Index of Receive Buffer */
static uint32_t DeviceCode;                         /* Device Code */
static uint32_t BlockInfoData[6];                   /* Block Information Data */

uint16_t rx_mcu_firm = 0;
uint16_t rx_mcu_hard = 0;
uint16_t rx_mcu_model = 0;

uint32_t TARGET_ID1_ADD = 0x52261252;
uint32_t TARGET_ID2_ADD = 0x18039319;
uint32_t TARGET_ID3_ADD = 0x26026E93;
uint32_t TARGET_ID4_ADD = 0xAB717561;

/* =============== Command Definition =============== */
/* ---- Automatic Bit Rate Adjustment ---- */
static uint8_t CMD_BitRateAdjustment_1st[] = {
    0x00, 0x45, 0x00, 0x00, 0x00,
    0x00, 0x45, 0x00, 0x00, 0x00,
    0x00, 0x65, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00
};

static uint8_t CMD_BitRateAdjustment_2nd[] = {
    0x55
};

/* ---- Support Device Inquiry ---- */
static uint8_t CMD_InquiryDevice[] = {
    0x20
};

/* ---- Device Selection ---- */
static uint8_t CMD_SelectDevice[] = {
    0x10,
    4,
    0x00, 0x00, 0x00, 0x00,
    0x00
};

/* ---- Block Information Inquiry ---- */
static uint8_t CMD_BlockInfo[] = {
    0x26,
};

/* ---- Operating Frequency Selection ---- */
static uint8_t CMD_OperatingFreqSel_1st[] = {
    0x3F,
    7,
    BAURATE_MAX_BLD/100/256, BAURATE_MAX_BLD/100%256,
    0x00, 0x00,
    0x02,
    0x01,
    0x01,
    0x39
};

static uint8_t CMD_OperatingFreqSel_2nd[] = {
    RES_ACK_NORMAL
};

/* ---- Program/Erase Status Transition ---- */
static uint8_t CMD_PEstatusTransition[] = {
    0x40
};

/* ---- ID Code Check ---- */
static uint8_t CMD_IDCodeCheck[] = {
    0x60,
    16,
    /* ---- Set the data to be written to the address FFFFFFAF~FFFFFFA0 of the microcomputer to write the data ---- */
    0x00, 0x00, 0x00, 0x00, /* FFFFFFA3~FFFFFFA0 Control code, ID code 1 ~ ID code 3*/
    0x00, 0x00, 0x00, 0x00, /* FFFFFFA7~FFFFFFA4 ID code 4 ~ ID code 7 */
    0x00, 0x00, 0x00, 0x00, /* FFFFFFAB~FFFFFFA8 ID code 8 ~ ID code 11 */
    0x00, 0x00, 0x00, 0x00, /* FFFFFFAF~FFFFFFAC ID code 12 ~ ID code 15 */
    0x00
};

/* ---- Erase Preparation ---- */
static uint8_t CMD_ErasePreparation[] = {
    0x48
};

/* ---- Block Erase ---- */
static uint8_t CMD_BlockErase[] = {
    0x59,
    4,
    0x00, 0x00, 0x00, 0x00,
    0x00
};

/* ---- Boot Mode Status Inquiry ---- */
static uint8_t CMD_BootModeStatusInquiry[] = {
    0x4F,
};

/* ---- User/Data Area Program Preparation ---- */
static uint8_t CMD_ProgramPreparation[] = {
    0x43
};

/* ---- Program ---- */
static uint8_t CMD_Program[] = {
    0x50,
    0xFF, 0xFF, 0xFF, 0x00,
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F,
    0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F,
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F,
    0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F,
    0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x5F,
    0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x6B, 0x6C, 0x6D, 0x6E, 0x6F,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B, 0x7C, 0x7D, 0x7E, 0x7F,
    0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F,
    0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F,
    0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF,
    0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF,
    0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF,
    0xD0, 0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xDB, 0xDC, 0xDD, 0xDE, 0xDF,
    0xE0, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF,
    0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF,
    0x33
};

/* ---- Program Termination ---- */
static uint8_t CMD_ProgramTermination[] = {
    0x50,
    0xFF, 0xFF, 0xFF, 0xFF,
    0xB4
};

/* ---- Memory Read ---- */
static uint8_t CMD_MemoryRead[] = {
    0x52,
    9,
    0x01,
    0xFF, 0xFA, 0x00, 0x00,
    0x00, 0x00, 0x01, 0x00,
    0xA6
};

/* =============== Command Structure =============== */
/* ---- Automatic Bit Rate Adjustment ---- */
static BOOT_CMD_t BitRateAdjustment_1st = {
    // ARRAY_SIZE_OF(CMD_BitRateAdjustment_1st),
    1,
    1,
    0x00,
    CMD_BitRateAdjustment_1st
};
        
static BOOT_CMD_t BitRateAdjustment_2nd = {
    ARRAY_SIZE_OF(CMD_BitRateAdjustment_2nd),
    1,
    0xE6,
    CMD_BitRateAdjustment_2nd
};

/* ---- Support Device Inquiry ---- */
static BOOT_CMD_t InquiryDevice = {
    ARRAY_SIZE_OF(CMD_InquiryDevice),
    0x3E + 3,
    0x30,
    CMD_InquiryDevice
};

/* ---- Device Selection ---- */
static BOOT_CMD_t SelectDevice = {
    ARRAY_SIZE_OF(CMD_SelectDevice),
    1,
    RES_ACK_BERS_EXSPC,
    CMD_SelectDevice
};

/* ---- Block Information Inquiry ---- */
static BOOT_CMD_t BlockInfo = {
    ARRAY_SIZE_OF(CMD_BlockInfo),
    29,
    0x36,
    CMD_BlockInfo
};

/* ---- Operating Frequency Selection ---- */
static BOOT_CMD_t OperatingFreqSel_1st = {
    ARRAY_SIZE_OF(CMD_OperatingFreqSel_1st),
    1,
    RES_ACK_NORMAL,
    CMD_OperatingFreqSel_1st
};

static BOOT_CMD_t OperatingFreqSel_2nd = {
    ARRAY_SIZE_OF(CMD_OperatingFreqSel_2nd),
    1,
    RES_ACK_NORMAL,
    CMD_OperatingFreqSel_2nd
};

/* ---- Program/Erase Status Transition ---- */
static BOOT_CMD_t PEstatusTransition = {
    ARRAY_SIZE_OF(CMD_PEstatusTransition),
    1,
    RES_ACK_NORMAL,
    CMD_PEstatusTransition
};

/* ---- ID Code Check ---- */
static BOOT_CMD_t IDCodeCheck = {
    ARRAY_SIZE_OF(CMD_IDCodeCheck),
    1,
    RES_ACK_NORMAL,
    CMD_IDCodeCheck
};

/* ---- Erase Preparation ---- */
static BOOT_CMD_t ErasePreparation = {
    ARRAY_SIZE_OF(CMD_ErasePreparation),
    1,
    RES_ACK_NORMAL,
    CMD_ErasePreparation
};

/* ---- Block Erase ---- */
static BOOT_CMD_t BlockErase = {
    ARRAY_SIZE_OF(CMD_BlockErase),
    1,
    RES_ACK_NORMAL,
    CMD_BlockErase
};

/* ---- Boot Mode Status Inquiry ---- */
static BOOT_CMD_t BootModeStatusInquiry = {
    ARRAY_SIZE_OF(CMD_BootModeStatusInquiry),
    5,
    0x5F,
    CMD_BootModeStatusInquiry
};

/* ---- User/Data Area Program Preparation ---- */
static BOOT_CMD_t ProgramPreparation = {
    ARRAY_SIZE_OF(CMD_ProgramPreparation),
    1,
    RES_ACK_NORMAL,
    CMD_ProgramPreparation
};

/* ---- Program ---- */
static BOOT_CMD_t Program = {
    ARRAY_SIZE_OF(CMD_Program),
    1,
    RES_ACK_NORMAL,
    CMD_Program
};

/* ---- Program Termination ---- */
static BOOT_CMD_t ProgramTermination = {
    ARRAY_SIZE_OF(CMD_ProgramTermination),
    1,
    RES_ACK_NORMAL,
    CMD_ProgramTermination
};

/* ---- Memory Read ---- */
static BOOT_CMD_t MemoryRead = {
    ARRAY_SIZE_OF(CMD_MemoryRead),
    262,
    0x52,
    CMD_MemoryRead
};
        
/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void bldMcuRx_updateInfoMcu(uint16_t hard, uint16_t firm, uint16_t model)
{
    rx_mcu_firm = firm;
    rx_mcu_hard = hard;
    rx_mcu_model = model;
}

void bldMcuRx_pinInit()
{
    /* Config for MD_PIN */
    gpio_reset_pin(RX_MD_PIN);
    gpio_set_direction(RX_MD_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(RX_MD_PIN, 1);
    /* Config for RES_PIN */
    gpio_reset_pin(RX_RES_PIN);
    gpio_set_direction(RX_RES_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(RX_RES_PIN, 1);
    log_warning("Pin Init!");
}

void bldMcuRx_pinDeinit()
{
    gpio_set_direction(RX_MD_PIN, GPIO_MODE_DISABLE);
    gpio_set_direction(RX_RES_PIN, GPIO_MODE_DISABLE);
    log_warning("Pin Deinit!");
}

void bldMcuRx_bootModeEntry()
{
    log_warning("Entry Boot Mode");
    gpio_set_level(RX_MD_PIN, 0);
    gpio_set_level(RX_RES_PIN, 0);
    vTaskDelay(10/portTICK_PERIOD_MS); 
    gpio_set_level(RX_RES_PIN, 1);              /* RES# = 1 */
    vTaskDelay(10/portTICK_PERIOD_MS);
}

void bldMcuRx_bootModeRelease()
{
    log_warning("Release Boot Mode");
    gpio_set_level(RX_MD_PIN, 1);               /* MD = high : single chip mode */
    gpio_set_level(RX_RES_PIN, 0);              /* RES# = 0 */
    vTaskDelay(10/portTICK_PERIOD_MS);          /* Wait for 10ms over */
    gpio_set_level(RX_RES_PIN, 1);              /* RES# = 1 */
}

static void SCI_rx_changeTo(uint32_t baud, bool isNoQueue)
{
    vTaskDelay(52/portTICK_PERIOD_MS);          /* Wait for 52ms over */
    uart_set_baudrate(UART_NUM_RX, baud);
}

static void bootModeRelease(uint8_t mode)
{
    xQueueReset(s_uartQueue_rx);
    uart_flush_input(UART_NUM_RX);
    g_mcuRxOtaRunning = false;

    SCI_rx_changeTo(115200, false);
    
    log_warning("Release Boot Mode: %s", mode == OK ? "BLD OK": "BLD_FAIL");
    bldMcuRx_bootModeRelease();
    bldMcuRx_pinDeinit();
}

static uint32_t mdeValue_get()
{
    uint32_t mdeValue = 0;
    OTA_binDataReadFromPartition(0x3FF80, &mdeValue, 4);
    // log_warning("mdeValue: %08lX", mdeValue);
    return mdeValue;
}

static uint8_t calculateSumData(uint8_t *pData, uint32_t len)
{
    uint8_t check_sum;
    uint32_t loop;
    
    for (loop = 0, check_sum = 0; loop < len; loop++)
    {
        check_sum += *pData;
        pData++;
    }
    check_sum = (uint8_t)(0 - check_sum);

    return (check_sum);
}

/*
 * ID               : -
 * Outline          : Copies unsigned long (4 characters) data
 * Header           : None
 * Function Name    : u4memcpy
 * Description      : The copied to the storage area corresponding to the size of the copy destination specified
 * Arguments        : void *pS1, const void *pS2
 * Return Value     : *pS1
 */
static void *u4memcpy(void *pS1, const void *pS2)
{
    memcpy(pS1, pS2, 4ul);
    if (mdeValue_get() == 0xFFFFFFFF)   /* dang default la little endian (copy byte thap cua pS2 thanh byte cao cua pS1) */
    {
        *(uint32_t*)pS1 = REV(*(uint32_t*)pS1);
    }

    return (pS1);
}

static void transferCommand(BOOT_CMD_t *pCmd)
{
    if ((*pCmd->Command != 0x59) && (*pCmd->Command != 0x50) && (*pCmd->Command != 0x52)) printf(" >> Cmd Header: %02X \n", *pCmd->Command);
    uart_write_bytes(UART_NUM_RX, (char*)pCmd->Command, pCmd->TrnSize);
    uart_wait_tx_done(UART_NUM_RX, 10/portTICK_PERIOD_MS);
}

static void log_buf_mcuRsp(uint8_t* buf, uint16_t len)
{
    printf(" << Respond Mcu: \n");
    for (int i = 0; i < len; i++)
    {
        printf("%02X ", buf[i]);
    }
    printf("\n");
}

static uint8_t receiveResponse(BOOT_CMD_t *pCmd)
{
    uint8_t timeOutCount;
    uint8_t ret;
    memset((void *)ResponseBuffer, 0xFF, sizeof(ResponseBuffer));

    if (pCmd == &BitRateAdjustment_1st) timeOutCount = 10;
    else timeOutCount = 100;

    /* 1s : 10ms * 100time */
    BufferIndex = 0;
    ret = OK;

    size_t len = 0;
    if (OK == ret)
    {
        /* ---- Store The Received Data ---- */
        while (len < pCmd->RecSize)
        {
            uart_get_buffered_data_len(UART_NUM_RX, &len);
            vTaskDelay(10/portTICK_PERIOD_MS);
            timeOutCount--;
            if (timeOutCount == 0) {
                printf("time out recsize\n");
                break;
            }
        }

        len = uart_read_bytes(UART_NUM_RX, ResponseBuffer, RES_BUF_SIZE, 0);
        if ((len == 0) || (ResponseBuffer[0] != pCmd->ACKRes)) {
            ret = NG;
        }
    }

    return (ret);
}

static void bldMcuRx_task(void *prg)
{
    vTaskDelay(500/portTICK_PERIOD_MS);
    g_mcuRxOtaRunning = true;
    vTaskDelay(500/portTICK_PERIOD_MS);

    bldMcuRx_pinInit();
    SCI_rx_changeTo(19200, true);

    while (1)
    {
        /* ==== Automatic Bit Rate Adjustment ==== */
        {
            uint8_t cnt = 0;
            uint8_t bit_adjust;

            /* ---- Initialize Transfer Mode, Receive Mode ---- */
            TransferMode = INTERVAL_ON;
            ReceiveMode = ERRLOOP_OFF;

            bit_adjust = NG;
            do
            {
                /* ---- Boot Mode Entry ---- */
                log_warning("retry boot mode\n");
                bldMcuRx_bootModeEntry();
                uart_flush_input(UART_NUM_RX);

                for (cnt = 0; cnt < 10; cnt++)
                {
                    /* ---- 1st ---- */
                    printf("transfer adj bitrate cnt %d\n", cnt);
                    transferCommand(&BitRateAdjustment_1st);
                    bit_adjust = receiveResponse(&BitRateAdjustment_1st);
                    if (bit_adjust == OK) break;
                }
                if (cnt >= 9 && bit_adjust == NG)
                {
                    /* go to fail report */
                    log_error("bit adjust 1st fail\n");
                    bootModeRelease(NG);
goto ota_done;
                }
            } 
            while (NG == bit_adjust);

            log_warning("receive 1st ok\n");

            /* ---- 2nd ---- */
            TransferMode = INTERVAL_OFF;
            ReceiveMode = ERRLOOP_ON;
            transferCommand(&BitRateAdjustment_2nd);
            printf("transfer 2nd\n");
            if (receiveResponse(&BitRateAdjustment_2nd) == NG)
            {
                log_error("bit adjust 2nd fail\n");
                bootModeRelease(NG);
goto ota_done;
            }

            log_warning("receive 2nd ok\n");
        }

        /* ==== Support Device Inquiry ==== */
        {
            uint32_t dataIndex;

            /* device code pointer setting of little-endian */
            dataIndex = 4;
            transferCommand(&InquiryDevice);
            printf("transfer inquiry device\n");
            if (receiveResponse(&InquiryDevice) == NG)
            {
                log_error("device inquiry fail\n");
                bootModeRelease(NG);
goto ota_done;
            }
            
            log_warning("receive inquiry device ok\n");
            if (mdeValue_get() != 0xFFFFFFFF)
            {
                /* device code pointer setting of big-endian */
                dataIndex = dataIndex + ResponseBuffer[3] + 1;
            }
            /* removal of the device code */
            u4memcpy((void*)(&DeviceCode), (void*)(&ResponseBuffer[dataIndex]));
        }
        
        /* ==== Device Selection ==== */
        {
            u4memcpy((void*)(&CMD_SelectDevice[2]), (void*)(&DeviceCode));
            /* ---- SUM Data Set ---- */
            CMD_SelectDevice[6] = calculateSumData(&CMD_SelectDevice[0], 6ul);
            /* ---- Communication Of Device Selection ---- */
            transferCommand(&SelectDevice);
            printf("transfer select device\n");
            if (receiveResponse(&SelectDevice) == NG)
            {
                log_error("select device fail\n");
                bootModeRelease(NG);
goto ota_done;
            }
            
            log_warning("receive select device ok\n");
        }
        
        /* ==== Block Information Inquiry ==== */
        {
            uint32_t dataIndex;
            uint32_t blockInfoIndex;
            
            /* "information block 1" data pointer setting */
            dataIndex = 4;
            transferCommand(&BlockInfo);
            printf("transfer block info\n");
            if (receiveResponse(&BlockInfo) == NG)
            {
                log_error("block info fail\n");
                bootModeRelease(NG);
goto ota_done;
            }

            log_warning("receive block info ok\n");
            /* data retrieval of "block information 1-5" */
            for (blockInfoIndex = 0; blockInfoIndex < 6; blockInfoIndex++)
            {
                u4memcpy((void*)(&BlockInfoData[blockInfoIndex]), (void*)(&ResponseBuffer[dataIndex]));
                /* data pointer update of "block information n" */
                dataIndex += 4ul;
                printf("block info %ld: %08lX\n", blockInfoIndex, BlockInfoData[blockInfoIndex]);
            }
            printf("\n");
        }
        
        /* ==== Operating Frequency Selection ==== */
        {
            /* ---- 1st ---- */
            CMD_OperatingFreqSel_1st[9] = calculateSumData(&CMD_OperatingFreqSel_1st[0], 9ul);
            transferCommand(&OperatingFreqSel_1st);
            printf("transfer operating freqsel_1st\n");
            if (receiveResponse(&OperatingFreqSel_1st) == NG)
            {
                log_error("operating freqsel_1st fail\n");
                bootModeRelease(NG);
goto ota_done;
            }
            
            log_warning("receive operating freqsel_1st ok\n");
            /* ---- Communication Speed Change (1Mbps) ---- */
            SCI_rx_changeTo(BAURATE_MAX_BLD, true);
            /* ---- 2nd ---- */
            transferCommand(&OperatingFreqSel_2nd);
            printf("operating freqsel_2nd\n");
            if (receiveResponse(&OperatingFreqSel_2nd) == NG)
            {
                log_error("operating freqsel_2nd fail\n");
                bootModeRelease(NG);
goto ota_done;
            }

            log_warning("receive operating freqsel_2nd ok\n");
        }
        
        /* ==== Program/Erase Status Transition ==== */
        {
            ReceiveMode = ERRLOOP_OFF;
            transferCommand(&PEstatusTransition);
            printf("transfer PE status transition\n");
            if (receiveResponse(&PEstatusTransition) == OK)
            {
                IDProtectMode = 0;
                log_warning("receive PE status transition ok\n");
            }
            else
            {
                if (ResponseBuffer[0] == RES_ACK_ID)
                {
                    IDProtectMode = 1;
                    log_warning("receive PE status transition RES_ACK_ID\n");
                }
                else if (ResponseBuffer[0] == RES_ACK_MERSMD)
                {
                    IDProtectMode = 2;
                    log_warning("receive PE status transition RES_ACK_MERSMD\n");
                }
                else
                {
                    log_error("receive PE status transition boot mode release\n");
                    bootModeRelease(NG);
goto ota_done;
                }
            }
        }

        /* ==== ID Code Check ==== */
        {
            if (IDProtectMode == 1)
            {
                /* ---- Obtain The Data To Be Written To The Address FFFFFFAF~FFFFFFA0 Of The Microcomputer To Write The Data ---- */
                u4memcpy((void*)(&CMD_IDCodeCheck[2]), (void*)&TARGET_ID1_ADD);
                u4memcpy((void*)(&CMD_IDCodeCheck[6]), (void*)&TARGET_ID2_ADD);
                u4memcpy((void*)(&CMD_IDCodeCheck[10]), (void*)&TARGET_ID3_ADD);
                u4memcpy((void*)(&CMD_IDCodeCheck[14]), (void*)&TARGET_ID4_ADD);
                /* ---- SUM Data Set ---- */
                CMD_IDCodeCheck[18] = calculateSumData(&CMD_IDCodeCheck[0], 18ul);
                /* ---- Communication Of ID Code Check ---- */
                transferCommand(&IDCodeCheck);
                printf("transfer ID code check\n");
                if (receiveResponse(&IDCodeCheck) == OK)
                {
                    IDProtectMode = 0;
                    log_warning("receive ID code check ok\n");
                }
                else
                {
                    if (ResponseBuffer[0] == RES_ACK_MERSMD)
                    {
                        IDProtectMode = 2;
                        log_warning("receive ID code check RES_ACK_MERSMD\n");
                    }
                    else
                    {
                        log_error("receive ID code check boot mode release\n");
                        bootModeRelease(NG);
goto ota_done;
                    }
                }
            }
        }

        /* ==== Erase Preparation ==== */
        {
            ReceiveMode = ERRLOOP_ON;
            transferCommand(&ErasePreparation);
            printf("transfer erase preparation\n");
            if (receiveResponse(&ErasePreparation) == NG)
            {
                log_error("erase preparation fail\n");
                bootModeRelease(NG);
goto ota_done;
            }

            log_warning("receive erase preparation ok\n");
        }

        /* ==== Erases All Blocks ==== */
        {
            uint32_t eraseIndex;
            uint32_t eraseIndexMax;
            uint32_t eraseAddress;
            uint32_t addrInterval;
            uint32_t blockInfoMax;
            uint32_t blockInfo;

            eraseIndexMax = 1;
            if (IDProtectMode == 2)
            {
                eraseIndexMax = 2;
            }

            for (eraseIndex = 0ul; eraseIndex < eraseIndexMax; eraseIndex++)
            {
                if (eraseIndex == 0)
                {
                    eraseAddress = BlockInfoData[0];
                    addrInterval = BlockInfoData[1 + (3 * eraseIndex)];
                    blockInfoMax = BlockInfoData[2];
                }
                else 
                {
                    eraseAddress = BlockInfoData[0 + (3 * eraseIndex)];
                    addrInterval = BlockInfoData[1 + (3 * eraseIndex)];
                    blockInfoMax = BlockInfoData[2 + (3 * eraseIndex)];
                }
                
                printf("erase block index %ld, start %08lX, size %ld, num block %ld\n", eraseIndex, eraseAddress, addrInterval, blockInfoMax);
                for (blockInfo = 0ul; blockInfo < blockInfoMax; blockInfo++)
                {
                    u4memcpy((void*)(&CMD_BlockErase[2]), (void*)(&eraseAddress));
                    /* ---- SUM Data Set ---- */
                    CMD_BlockErase[6] = calculateSumData(&CMD_BlockErase[0], 6ul);
                    /* ---- Communication Of Erase ---- */
                    transferCommand(&BlockErase);
                    printf("transfer block erase num %ld, add %08lX\n", blockInfoMax-blockInfo-1, eraseAddress);
                    if (receiveResponse(&BlockErase) == NG)
                    {
                        log_error("block erase fail\n");
                        bootModeRelease(NG);
goto ota_done;
                    }

                    // log_warning("receive block erase ok\n");
                    eraseAddress += addrInterval;
                }
            }
        }
        
        /* ==== Erase Termination ==== */
        {
            memset((void*)(&CMD_BlockErase[2]), 0xFF, 4ul);
            /* ---- SUM Data Set ---- */
            CMD_BlockErase[6] = calculateSumData(&CMD_BlockErase[0], 6ul);
            /* ---- Communication Of Erase ---- */
            transferCommand(&BlockErase);
            printf("transfer erase termination\n");
            if (receiveResponse(&BlockErase) == NG)
            {
                log_error("erase termination fail\n");
                bootModeRelease(NG);
goto ota_done;
            }
    
            log_warning("receive erase termination ok\n");
        }
        
        /* ==== Boot Mode Status Inquiry ==== */
        {
            transferCommand(&BootModeStatusInquiry);
            printf("transfer boot mode status inquiry\n");
            if (receiveResponse(&BootModeStatusInquiry) == NG)
            {
                log_error("boot mode status inquiry fail\n");
                bootModeRelease(NG);
goto ota_done;
            }
            
            log_warning("receive boot mode status inquiry ok\n");
        }
        
        /* ==== User/Data Area Program Preparation ==== */
        {
            transferCommand(&ProgramPreparation);
            printf("transfer program preparation\n");
            if (receiveResponse(&ProgramPreparation) == NG)
            {
                log_error("program preparation fail\n");
                bootModeRelease(NG);
goto ota_done;
            }
            
            log_warning("receive program preparation ok\n");
        }
        
        /* ==== Write The Data Of 256 Bytes (To Write The Target Data) ==== */
        {
            uint32_t writeIndex;
            uint32_t addressIndex;
            uint32_t writeAddress;

            for (writeIndex = 0; writeIndex < WRITING_TIME; writeIndex++)
            {
                /* writeIndex * 0x100  <=> writeIndex * 256 */
                addressIndex = (writeIndex << 8);
                /* ---- Program Destination Address Setting ---- */
                writeAddress = WRITING_HEAD_ADD + addressIndex;
                u4memcpy((void*)(&CMD_Program[1]), (void*)(&writeAddress));
                /* ---- Sets Data To Be Written ---- */
                if (OTA_binDataReadFromPartition(addressIndex, &CMD_Program[5], 256) == false)
                {
                    log_error("read fail %08lX\n", addressIndex);
                    log_buf_mcuRsp(&CMD_Program[5], 256);
                }
                /* ---- SUM Data Set ---- */
                CMD_Program[261] = calculateSumData(&CMD_Program[0], 261ul);
                /* ---- Communication Of Program ---- */
                transferCommand(&Program);
                printf("transfer block %ld program address %08lX\n", writeIndex, writeAddress);
                if (receiveResponse(&Program) == NG)
                {
                    log_error("block %ld program address %08lX fail\n", writeIndex, writeAddress);
                    bootModeRelease(NG);
goto ota_done;
                }
                
                // log_warning("receive program ok\n");
            }
        }
        
        /* ==== Program Termination ==== */
        {
            transferCommand(&ProgramTermination);
            printf("transfer program termination\n");
            if (receiveResponse(&ProgramTermination) == NG)
            {
                log_error("program termination fail\n");
                bootModeRelease(NG);
goto ota_done;
            }
        
            log_warning("receive program termination ok\n");
        }
        
        /* ==== Memory Read ==== */
        {
            char buf_readback[256];
            uint32_t readIndex;
            uint32_t addressIndex;
            uint32_t readAddress;

            for (readIndex = 0; readIndex < READING_TIME; readIndex++)
            {
                /* readIndex * 0x100 <=> readIndex * 256 */
                addressIndex = (readIndex << 8);
                /* ---- Memory Read Destination Address Setting ---- */
                readAddress = READING_HEAD_ADD + addressIndex;
                u4memcpy((void*)(&CMD_MemoryRead[3]), (void*)(&readAddress));
                /* ---- SUM Data Set ---- */
                CMD_MemoryRead[11] = calculateSumData(&CMD_MemoryRead[0], 11ul);
                /* ---- Communication Of Memory Read ---- */
                transferCommand(&MemoryRead);
                printf("transfer memory read block %ld\n", readIndex);
                if (receiveResponse(&MemoryRead) == NG)
                {
                    log_error("memory read fail\n");
                    bootModeRelease(NG);
goto ota_done;
                }
                
                // log_warning("receive memory read ok\n");

                /* ---- Verify (256 Byte Units) ---- */
                OTA_binDataReadFromPartition(addressIndex, buf_readback, 256);
                if (strncmp((void*)&ResponseBuffer[5], (void*)buf_readback, 256ul) != 0)
                {
                    log_error("cmp fail, boot mode release %ld\n", readIndex);
                    log_buf_mcuRsp((uint8_t*)&ResponseBuffer[0], 262);
                    uint8_t cks = calculateSumData(&CMD_MemoryRead[5], 261);
                    printf("cks : %02X\n", cks);
                    log_buf_mcuRsp((uint8_t*)buf_readback, 256);

                    log_error("verify memory read fail\n");
                    bootModeRelease(NG);
goto ota_done;
                }
            }
        }

        bootModeRelease(OK);
ota_done:
        log_warning("done\n");
        checkStateOtaRx = false;
        vTaskDelay(100/portTICK_PERIOD_MS);
        vTaskDelete(NULL);  
    }
}

void bldMcuRx_taskUpdate()
{
    if (g_mcuRxOtaRunning) 
    {
        log_error("Task OTA for mcu rx is running");
        return;
    }
    xTaskCreate(bldMcuRx_task, "bldMcuRx_task", 4096, NULL, 5, NULL);
}

/***********************************************/
