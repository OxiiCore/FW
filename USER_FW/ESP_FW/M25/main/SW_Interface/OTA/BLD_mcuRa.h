/**
 ******************************************************************************
 * @file    BLD_mcuRa.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __BLD_MCU_RA_H
#define __BLD_MCU_RA_H

/* Includes ------------------------------------------------------------------*/
/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define RA_RES_PIN          GPIO_NUM_4
#define RA_MD_PIN           GPIO_NUM_17

/* Exported functions ------------------------------------------------------- */
void bldMcuRa_updateInfoMcu(uint16_t hard, uint16_t firm, uint16_t model);
void bldMcuRa_pinInit();
void bldMcuRa_pinDeinit();
void bldMcuRa_bootModeEntry();
void bldMcuRa_bootModeRelease();
uint8_t bldMcuRa_checksum(uint8_t* buf, uint16_t length);
void bldMcuRa_sendMcuFrame(uint8_t* buf, uint16_t length);
bool bldMcuRa_receiveOk(uint8_t* bufout, uint16_t bufsize, uint16_t* lenCoreBslOut, uint16_t lenExpect);
bool bldMcuRa_synchonous();
bool bldMcuRa_inquiry();
bool bldMcuRa_changeBaud(uint32_t baud);
bool bldMcuRa_getSignature();
bool bldMcuRa_getAreaInfo();
bool bldMcuRa_eraseCommand();
bool bldMcuRa_writeCommand();
bool bldMcuRa_commandSendDataBlock(uint8_t* data, uint16_t len, uint32_t addr);
bool bldMcuRa_commandSendData();
bool bldMcuRa_checkData();
void bldMcuRa_taskUpdate();

#endif /*__BLD_MCU_RA_H*/