/**
 ******************************************************************************
 * @file    OTA_http.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __OTA_HTTP_H
#define __OTA_HTTP_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
enum
{
    PHASE_OTA_NONE = 0,
    PHASE_OTA_ESP,
    PHASE_OTA_MCU,
    PHASE_OTA_MCU_VOICE
};

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
void OTA_http_checkAndDo();
void OTA_http_DoOTA(char *linkFile, uint8_t phase);

}

#endif /*__OTA_HTTP_H*/
