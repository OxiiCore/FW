/**
 ******************************************************************************
 * @file    BLD_mcu.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __BLD_MCU_H
#define __BLD_MCU_H

/* Includes ------------------------------------------------------------------*/

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define TOUCH_TEST_PIN              GPIO_NUM_22  
#define TOUCH_RESET_PIN             GPIO_NUM_23

/* Exported functions ------------------------------------------------------- */
void bldMcu_updateInfoMcu(uint16_t hard, uint16_t firm, uint16_t model);
void bldMcu_pinInit();
void bldMcu_pinDeinit();
void bldMcu_bootModeEntry();
void bldMcu_bootModeRelease();
void Boodloader_pwMcuMspInit();
void bldMcu_sendMcuFrame(uint8_t* buf, uint16_t length);
bool bldMcu_receiveOk(uint8_t* bufout, uint16_t bufsize, uint16_t* lenCoreBslOut, uint16_t lenExpect);
bool bldMcu_commandCheckPassword();
bool bldMcu_commandGetVersion();
bool bldMcu_commandSendDataBlock(uint8_t* data, uint16_t len, uint32_t addr);
bool bldMcu_commandSendData();
bool bldMcu_commandCrcCheck(uint16_t valueCrc, uint32_t addr, uint16_t length);
bool bldMcu_checkData();
void bldMcu_handleGetBslPassword(uint8_t* bslPw, uint8_t len);
void bldMcu_taskUpdate();

}

#endif /*__BLD_MCU_H*/