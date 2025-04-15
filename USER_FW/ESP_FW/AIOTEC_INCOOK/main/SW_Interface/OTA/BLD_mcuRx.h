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
/* Exported functions ------------------------------------------------------- */
void bldMcuRx_pinInit(uint8_t phase);
void bldMcuRx_pinDeinit(uint8_t phase);
void bldMcuRx_bootModeEntry(uint8_t phase);
void bldMcuRx_bootModeRelease(uint8_t phase);
void bldMcuRx_taskUpdate(uint8_t phase);

#endif /*__BLD_MCU_RX_H*/