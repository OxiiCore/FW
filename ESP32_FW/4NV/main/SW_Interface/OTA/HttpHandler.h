#ifndef HTTP_HANDLER
#define HTTP_HANDLER

#include "Global.h"
extern "C" {
#define MAX_LEN_TOCKEN 500

// callback
// void GatewayConfig_addDeviceToUserDone(int result);
bool Http_getDeviceTocken();
// void Http_addDeviceToUser(char *userId);
// bool Http_sendFirmWareVer();
bool Http_getTokenStr(char *tokenStr);

bool Http_sendDeviceLocation(char* lat, char* lon);
bool Http_downloadFileCertificate(char *linkFile);
bool Http_downloadFileKeyMqtt(char *linkFile);

}
#endif