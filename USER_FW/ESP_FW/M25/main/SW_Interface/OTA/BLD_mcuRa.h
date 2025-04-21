/**
 ******************************************************************************
 * @file    BLD_mcuRa.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __BLD_MCU_RA_H
#define __BLD_MCU_RA_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "OutputControl.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define RA_RES_PIN          HMI_RES
#define RA_MD_PIN           HMI_MD

/* Exported functions ------------------------------------------------------- */
void bldMcuRa_updateInfoMcu(uint16_t hard, uint16_t firm, uint16_t model);
void bldMcuRa_pinInit();
void bldMcuRa_pinDeinit();
void bldMcuRa_bootModeEntry();
void bldMcuRa_bootModeRelease();
void bldMcuRa_taskUpdate();

#endif /*__BLD_MCU_RA_H*/