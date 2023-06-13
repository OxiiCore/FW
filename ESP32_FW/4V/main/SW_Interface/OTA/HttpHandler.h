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
#define MAX_LEN_TOCKEN 500

/* Exported functions ------------------------------------------------------- */
// void GatewayConfig_addDeviceToUserDone(int result);
bool Http_getDeviceTocken();
// void Http_addDeviceToUser(char *userId);
// bool Http_sendFirmWareVer();
bool Http_getTokenStr(char *tokenStr);
// bool Http_sendDeviceLocation(char* lat, char* lon);
bool Http_downloadFileCertificate(char *linkFile);
bool Http_downloadFileKeyMqtt(char *linkFile);

}

#endif /*__HTTP_HANDLER_H*/