/**
 ******************************************************************************
 * @file    HttpHandler.h
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/

#ifndef __HTTP_HANDLER_H
#define __HTTP_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define MAX_LEN_TOCKEN 500

/* Exported functions ------------------------------------------------------- */
bool Http_downloadFileCertificate(char *linkFile);
bool Http_downloadFileKeyMqtt(char *linkFile);

#endif /*__HTTP_HANDLER_H*/