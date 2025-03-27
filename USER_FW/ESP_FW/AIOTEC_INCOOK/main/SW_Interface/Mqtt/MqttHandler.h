/**
 ******************************************************************************
 * @file    MqttHandler.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __MQTT_HANDLER_H
#define __MQTT_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
enum s_topic_filter
{
    USER_NAME,
    EVENT_TYPE,
    LOCAL_ID,
    PROPERTY_CODE
};

typedef struct 
{
    char cert[1500];
    char key[2000];
} mqtt_certKey_t;

typedef struct 
{
    char environment[10];
} mqtt_environment_t;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define USER_NAME_MQTT_SMARTHIZ     "smarthiz"

// #define AWS_PHASE_PRODUCTION
// #define ENVIR_STR    "PROD"

// #define AWS_PHASE_DEVERLOP
// #define ENVIR_STR    "DEV"

#define AWS_PHASE_STAGING
#define ENVIR_STR    "STG"

/* Exported functions ------------------------------------------------------- */
void MQTT_Initialize();
void MQTT_Start();
void MQTT_Stop();
void MQTT_restartClient();
void MQTT_connectToServerDone();

int MQTT_SubscribeToDeviceTopic(char *product_Id);
int MQTT_SubscribeTopicGetCert();
int MQTT_SubscribeTopicConfirmCert();
int MQTT_PublishRequestGetCeritificate(char* productId);
int MQTT_PublishRequestConfirmCeritificate(char* productId);
void MqttHandle_startCheckNewCerificate();

void MQTT_PublishVersion(uint16_t hardver, uint16_t commonVer, uint16_t firmver, uint16_t mcuFirmver, uint16_t mcu2Firmver);
void MQTT_PublishRssi(int8_t newRssi);
void MQTT_PublishInCookState(uint8_t id, uint8_t state);
void MQTT_PublishLockTouch(uint8_t state);
void MQTT_PublishModeStart(uint8_t state);
void MQTT_PublishInfoModel(uint8_t model);
void MQTT_PublishTimeActiveDevice(char* data);
void MQTT_PublishInfoWifi(char* data);
void MQTT_PublishStateUpdateFirmware(char* data);
void MQTT_PublishUserData(uint32_t userId, int8_t state);
void MQTT_PublishDataCommon(char* data, char* property);
void MQTT_PublishData(char* data, char* property);

#endif /*__MQTT_HANDLER_H*/
