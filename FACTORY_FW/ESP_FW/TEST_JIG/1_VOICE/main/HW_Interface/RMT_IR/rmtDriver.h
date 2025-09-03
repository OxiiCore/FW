/**
 ******************************************************************************
 * @file    rmtDriver.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __RMT_DRIVER_H
#define __RMT_DRIVER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define RMT_TX_CHANNEL          (rmt_channel_t)0                    /*!< RMT channel for transmitter */
#define RMT_RX_CHANNEL          (rmt_channel_t)0                    /*!< RMT channel for receiver */
#define RMT_TX_GPIO_NUM         12                                  /*!< GPIO number for transmitter signal */
#define RMT_RX_GPIO_NUM         4                                   /*!< GPIO number for receiver */
#define RMT_CLK_DIV             100                                 /*!< RMT counter clock divider */
#define RMT_TICK_10_US          (80000000/RMT_CLK_DIV/100000)       /*!< RMT counter value for 10 us.(Source clock is APB clock) */
 
/* Exported functions ------------------------------------------------------- */
void rmtDriver_tx_init(uint32_t hz);
void rmt_stopTxOrRx(bool isTx);
void rmtDriver_send(uint16_t *us_template, uint16_t lenPulse);
void rmtDriver_rx_init();

}

#endif /*__RMT_DRIVER_H*/