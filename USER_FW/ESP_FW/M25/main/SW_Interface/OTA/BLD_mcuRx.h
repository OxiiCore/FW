/**
 ******************************************************************************
 * @file    BLD_mcuRx.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __BLD_MCU_RX_H
#define __BLD_MCU_RX_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define RX_RES_PIN          GPIO_NUM_32
#define RX_MD_PIN           GPIO_NUM_33

/* Exported functions ------------------------------------------------------- */
void bldMcuRx_updateInfoMcu(uint16_t hard, uint16_t firm, uint16_t model);
void bldMcuRx_pinInit();
void bldMcuRx_pinDeinit();
void bldMcuRx_bootModeEntry();
void bldMcuRx_bootModeRelease();
uint8_t bldMcuRx_checksum(uint8_t* buf, uint16_t length);
void bldMcuRx_sendMcuFrame(uint8_t* buf, uint16_t length);
bool bldMcuRx_receiveOk(uint8_t* bufout, uint16_t bufsize, uint16_t* lenCoreBslOut, uint16_t lenExpect);
bool bldMcuRx_synchonous();
bool bldMcuRx_inquiry();
bool bldMcuRx_changeBaud(uint32_t baud);
bool bldMcuRx_getSignature();
bool bldMcuRx_getAreaInfo();
bool bldMcuRx_eraseCommand();
bool bldMcuRx_writeCommand();
bool bldMcuRx_commandSendDataBlock(uint8_t* data, uint16_t len, uint32_t addr);
bool bldMcuRx_commandSendData();
bool bldMcuRx_checkData();
void bldMcuRx_taskUpdate();

#endif /*__BLD_MCU_RX_H*/