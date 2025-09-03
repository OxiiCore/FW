/**
 ******************************************************************************
 * @file    BLD_mcuVoice.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __BLD_MCU_VOICE_H
#define __BLD_MCU_VOICE_H

/* Includes ------------------------------------------------------------------*/

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define VOICE_RES_PIN       GPIO_NUM_21
#define VOICE_MD_PIN        GPIO_NUM_19

/* Exported functions ------------------------------------------------------- */
void bldMcuVoice_updateInfoMcu(uint16_t hard, uint16_t firm, uint16_t model);
void bldMcuVoice_pinInit();
void bldMcuVoice_pinDeinit();
void bldMcuVoice_bootModeEntry();
void bldMcuVoice_bootModeRelease();
uint8_t bldMcuVoice_checksum(uint8_t* buf, uint16_t length);
void bldMcuVoice_sendMcuFrame(uint8_t* buf, uint16_t length);
bool bldMcuVoice_receiveOk(uint8_t* bufout, uint16_t bufsize, uint16_t* lenCoreBslOut, uint16_t lenExpect);
bool bldMcuVoice_synchonous();
bool bldMcuVoice_inquiry();
bool bldMcuVoice_changeBaud(uint32_t baud);
bool bldMcuVoice_getSignature();
bool bldMcuVoice_getAreaInfo();
bool bldMcuVoice_eraseCommand();
bool bldMcuVoice_writeCommand();
bool bldMcuVoice_commandSendDataBlock(uint8_t* data, uint16_t len, uint32_t addr);
bool bldMcuVoice_commandSendData();
bool bldMcuVoice_checkData();
void bldMcuVoice_taskUpdate();

}

#endif /*__BLD_MCU_VOICE_H*/