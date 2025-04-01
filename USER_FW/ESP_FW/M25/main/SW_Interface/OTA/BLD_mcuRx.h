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
#include "OutputControl.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define RX_RES_PIN          DK_RES
#define RX_MD_PIN           DK_MD

/* Exported functions ------------------------------------------------------- */
void bldMcuRx_updateInfoMcu(uint16_t hard, uint16_t firm, uint16_t model);
void bldMcuRx_pinInit();
void bldMcuRx_pinDeinit();
void bldMcuRx_bootModeEntry();
void bldMcuRx_bootModeRelease();
void bldMcuRx_taskUpdate();

#endif /*__BLD_MCU_RX_H*/