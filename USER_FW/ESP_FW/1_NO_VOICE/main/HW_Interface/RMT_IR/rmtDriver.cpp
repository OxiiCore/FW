/**
 ******************************************************************************
 * @file    rmtDriver.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "rmtDriver.h"
#include "driver/rmt.h"
#include "driver/periph_ctrl.h"
#include "soc/rmt_reg.h"
#include "freertos/semphr.h"
#include "IRSender.h"
#include "remoteControl.h"
#include "IRrecord.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
/*CHOOSE SELF TEST OR NORMAL TEST*/
#define RMT_RX_SELF_TEST   0

/******************************************************/
/*****                SELF TEST:                  *****/
/*Connect RMT_TX_GPIO_NUM with RMT_RX_GPIO_NUM        */
/*TX task will send NEC data with carrier disabled    */
/*RX task will print NEC data it receives.            */
/******************************************************/

#if RMT_RX_SELF_TEST
#define RMT_RX_ACTIVE_LEVEL  1   /*!< Data bit is active high for self test mode */
#define RMT_TX_CARRIER_EN    0   /*!< Disable carrier for self test mode  */
#else
//Test with infrared LED, we have to enable carrier for transmitter
//When testing via IR led, the receiver waveform is usually active-low.
#define RMT_RX_ACTIVE_LEVEL  0   /*!< If we connect with a IR receiver, the data is active low */
#define RMT_TX_CARRIER_EN    1   /*!< Enable carrier for IR transmitter test with IR led */
#endif

/*dem duoc tung do counter tuong ung thoi gian 10us*/
// #define HEADER_HIGH_US    9000                         /*!< NEC protocol header: positive 9ms */
// #define HEADER_LOW_US     4500                         /*!< NEC protocol header: negative 4.5ms*/
// #define BIT_ONE_HIGH_US    560                         /*!< NEC protocol data bit 1: positive 0.56ms */
// #define BIT_ONE_LOW_US    (2250-BIT_ONE_HIGH_US)   /*!< NEC protocol data bit 1: negative 1.69ms */
// #define BIT_ZERO_HIGH_US   560                         /*!< NEC protocol data bit 0: positive 0.56ms */
// #define BIT_ZERO_LOW_US   (1120-BIT_ZERO_HIGH_US)  /*!< NEC protocol data bit 0: negative 0.56ms */
// #define BIT_END            560                         /*!< NEC protocol end: positive 0.56ms */
// #define BIT_MARGIN         20                          /*!< NEC parse margin time */

#define US_ITEM_DURATION(d)  ((d & 0x7fff)*10/RMT_TICK_10_US)  /*!< Parse duration time from memory register value */
#define RMT_TX_DATA_NUM  100    /*!< NEC tx test data number */
#define rmt_item32_tIMEOUT_US  40500   /*!< RMT receiver timeout value(us) */

/*luu y: RMT_CLK_DIV cang lon thi den dem cung 1 time xung thi thanh ghi RMT counter luu so cang be hon
max thanh ghi 15bit la 32676 vd: div = 100 thi tick10us = 8, mat 8 xung thi dem dc 10us
khi do thoi gian xung lon nhat tinh dc la 32676*10/8 = 40900 us. nen de timeout khoang 40500
toi uu nhat la thanh ghi timeout idle_threshold max thi div lon hon, nhung dan den do xung bi lech gia tri hon
*/

#define MARK_EXCESS 20 //tweeked to get the right timing
#define SPACE_EXCESS 20 //tweeked to get the right timing

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool isRmtInRx;
extern bool isRmtInTx;
extern bool checkStateIrSendCmd;
extern uint32_t timeOutIrSendCmd;

/*******************************************************************************
 * Variables
 ******************************************************************************/
// SemaphoreHandle_t smpRmt = NULL;

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
/*---------------------function for send IR-------------------------------------*/
/*
 * @brief Build register value of waveform for  one data bit : bao gom 1 do rong xung cao va 1 do rong xung thap 
 */
static inline void rmt_fillitem_level(rmt_item32_t* item, uint16_t high_us, uint16_t low_us)
{
    //levelx = 1: mark IR, o day duration0 la high_us~ thoi gian mark, truyen 16bit thap truoc
    item->level0 = 1;         //16 bit thap, 
    item->duration0 = (uint32_t)(high_us) * RMT_TICK_10_US/10;   //duration: so counter
    item->level1 = 0;          //16 bit cao
    item->duration1 = (uint32_t)(low_us) * RMT_TICK_10_US/10;
}

/*
 * @brief Generate  header value: active 9ms + negative 4.5ms
 */
void rmt_rmt_fillitem_header(rmt_item32_t* item, uint16_t hdr_mark_us, uint16_t hdr_space_us)
{
    rmt_fillitem_level(item, hdr_mark_us, hdr_space_us);
}

/*
 * @brief Generate data bit 1: positive 0.56ms + negative 1.69ms
 */
 void rmt_rmt_fillitem_bit_one(rmt_item32_t* item, uint16_t bit_mark_us, uint16_t one_space_us)
{
    rmt_fillitem_level(item, bit_mark_us, one_space_us);
}

/*
 * @brief Generate data bit 0: positive 0.56ms + negative 0.56ms
 */
 void rmt_fillitem_bit_zero(rmt_item32_t* item, uint16_t bit_mark_us, uint16_t zero_space_us)
{
    rmt_fillitem_level(item, bit_mark_us, zero_space_us);
}

/*
 * @brief Generate end signal: positive 0.56ms
 */
 void rmt_fillitem_end(rmt_item32_t* item, uint16_t end_mark_us, uint16_t end_space_us)
{
    rmt_fillitem_level(item, end_mark_us, 0x7fff);  //space du lon (cho bang max 32767)
}

/*
 * @brief Build 32bit waveform.
 */
void rmtDriver_build_items(rmt_item32_t* item, uint16_t mark_us, uint16_t space_us)
{
    rmt_fillitem_level(item,mark_us,space_us);      //space max dung la  32767 * RMT_TICK_10_US/10
}

/*
 * @brief RMT transmitter initialization
 */
void rmtDriver_tx_init(uint32_t hz) //default 38Khz
{
    esp_err_t check_err;
    if(isRmtInRx == true) return;
    if (!isRmtInTx)
    {
        rmt_config_t rmt_tx;
        rmt_tx.channel = (rmt_channel_id_t)RMT_TX_CHANNEL;
        rmt_tx.gpio_num = (gpio_num_t)RMT_TX_GPIO_NUM;
        rmt_tx.mem_block_num = 8;              
        rmt_tx.clk_div = RMT_CLK_DIV;
        rmt_tx.tx_config.loop_en = false;
        rmt_tx.tx_config.carrier_duty_percent = 50;
        rmt_tx.tx_config.carrier_freq_hz = hz;
        rmt_tx.tx_config.carrier_level = (rmt_carrier_level_t)1;
        rmt_tx.tx_config.carrier_en = RMT_TX_CARRIER_EN; //co tron song mang
        rmt_tx.tx_config.idle_level = (rmt_idle_level_t)0;                 //level pin khi khong transmitter
        rmt_tx.tx_config.idle_output_en = true;
        rmt_tx.rmt_mode = RMT_MODE_TX;
        rmt_config(&rmt_tx);
        check_err = rmt_driver_install(rmt_tx.channel, 0, 0);
        if (check_err == ESP_OK) 
        {
            isRmtInTx = true;
            printf("rmt driver TX install ok\n");
        }
        else printf("rmt driver TX install fail\n");
    }
}

//luu y: lenPulse phai nen la so chan (chua ca endSpace o cuoi khung truyen)
void rmtDriver_send(uint16_t *us_template, uint16_t lenPulse)
{
    if(isRmtInRx == true) return;
    if(lenPulse%2) return;
    //build item
    int numItem = lenPulse/2;  //1 item = 2x2byte
    if(numItem == 0) return;
    size_t size = (sizeof(rmt_item32_t) *numItem);
    //each item represent a cycle of waveform.
    rmt_item32_t* item = (rmt_item32_t*) malloc(size); //allocate memory
    
    memset((void*) item, 0, size); //wipe current data in memory
    int itemIndex = 0;
    int pulIndex = 0;
    
    while(pulIndex < lenPulse) {
        //    To build a series of waveforms. 
        rmtDriver_build_items(&item[itemIndex],us_template[pulIndex],us_template[pulIndex+1]);
        pulIndex=pulIndex+2;
        itemIndex++;
    }

    //To send data according to the waveform items.
    rmt_write_items((rmt_channel_id_t)RMT_TX_CHANNEL, item, numItem, true);
    //Wait until sending is done.
    rmt_wait_tx_done((rmt_channel_id_t)RMT_TX_CHANNEL,portMAX_DELAY);
    //before we free the data, make sure sending is already done.
    free(item);
    printf("sent rmt done!\n");
    vTaskDelay(20/ portTICK_RATE_MS);
    checkStateIrSendCmd = false;
    timeOutIrSendCmd = 0;   
}

/*------------------------function for rx rmt------------------------------*/

/*
 * @brief RMT receiver initialization
 */
void rmtDriver_rx_init()
{
    esp_err_t check_err;
    if(isRmtInTx == true) return;
    if (!isRmtInRx)
    {
        rmt_config_t rmt_rx;
        rmt_rx.channel = (rmt_channel_id_t)RMT_RX_CHANNEL;
        rmt_rx.gpio_num = (gpio_num_t)RMT_RX_GPIO_NUM;
        gpio_pullup_en((gpio_num_t)RMT_RX_GPIO_NUM);
        rmt_rx.clk_div = RMT_CLK_DIV;
        rmt_rx.mem_block_num = 8;
        rmt_rx.rmt_mode = RMT_MODE_RX;
        // 80000000/100 (RMT_CLK_DIV)(dem duoc 800000 = 1s) -> 800000 / 100 = 8000  = 125us
        //filter pulse < thresh nay
        rmt_rx.rx_config.filter_en = true;
        rmt_rx.rx_config.filter_ticks_thresh = 100; 
        //idle thresh: kiem tra time level pin khong thay doi lon hon thresh nay thi biet coi la nhan xong, ghi 0 vao cuoi
        rmt_rx.rx_config.idle_threshold = rmt_item32_tIMEOUT_US / 10 * (RMT_TICK_10_US);  //so counter
        rmt_config(&rmt_rx);
        check_err = rmt_driver_install(rmt_rx.channel, 4000, 0);
        if (check_err == ESP_OK) 
        {
            isRmtInRx = true;
            printf("rmt driver RX install ok\n");
        }
        else printf("rmt driver RX install fail\n");
    }
}

// void rmtDriver_receive()
// {
//     smpRmt = xSemaphoreCreateBinary();
// }

void rmt_stopTxOrRx(bool isTx)
{
    esp_err_t check_err;
    rmt_config_t config;
    config.channel = (isTx == true) ? (rmt_channel_id_t)RMT_TX_CHANNEL: (rmt_channel_id_t)RMT_RX_CHANNEL;
    if(isTx)
    {
        if(isRmtInTx == false) return;
        rmt_tx_stop(config.channel);
        isRmtInTx = false;
    }
    else 
    {
        if(isRmtInRx == false) return;
        rmt_rx_stop(config.channel);
        isRmtInRx = false;
    }
    check_err = rmt_driver_uninstall(config.channel);
    if (check_err == ESP_OK) printf("rmt driver uninstall ok\n");
    else printf("rmt driver uninstall fail\n");
}


/***********************************************/

