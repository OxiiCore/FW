/**
 ******************************************************************************
 * @file    OTA_http.h
 * @author  Sharitek Co.,LTD.
 * @date    March 23, 2024
 ******************************************************************************/

#ifndef __OTA_HTTP_H
#define __OTA_HTTP_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
typedef enum
{
    PHASE_OTA_NONE = 0,
    PHASE_OTA_ESP,
    PHASE_OTA_MSP,
} phase_ota_mcu;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
void OTA_http_DoOTA(char *linkFile, uint8_t phase);

#endif /*__OTA_HTTP_H*/
