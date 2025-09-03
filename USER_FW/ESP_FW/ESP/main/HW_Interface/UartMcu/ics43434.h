/**
 ******************************************************************************
 * @file    ics43434.h
 * @author  Sharitek Co.,LTD.
 * @date    September 15, 2023
 ******************************************************************************/

#ifndef __ICS_43434_H
#define __ICS_43434_H

/* Includes ------------------------------------------------------------------*/
#include "driver/i2s.h"
#include "esp_partition.h"
#include "esp_http_client.h"
#include "esp_tls.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define I2S_BCK_IO      (5)
#define I2S_WS_IO       (25)
#define I2S_DO_IO       I2S_PIN_NO_CHANGE
#define I2S_DI_IO       (35)

/* Exported functions ------------------------------------------------------- */
void ICS_i2sInit();
void ICS_creatTaskReadDataVoice();

}

#endif /*__ICS_43434_H*/