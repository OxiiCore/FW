/**
 ******************************************************************************
 * @file    HttpHandler.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __HTTP_HANDLER_H
#define __HTTP_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
bool Http_downloadFileCertificate(char *linkFile);
bool Http_downloadFileKeyMqtt(char *linkFile);

}

#endif /*__HTTP_HANDLER_H*/