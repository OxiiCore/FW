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
#include "cJSON.h"

extern "C" {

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

void MQTT_SubscribeToDeviceTopic(char* product_Id);
int MQTT_PublishRequestGetCeritificate(char* productId);
int MQTT_PublishRequestConfirmCeritificate(char* productId);
bool FlashHandler_getCertKeyMqttInStore();
bool FlashHandler_saveCertKeyMqttInStore();
void MqttHandle_startCheckNewCerificate();

int MQTT_PublishToDeviceTopic(char *pubTopicName,char *pubData);
void MQTT_PublishToThisDeviceTopic(char *pubData);
void MQTT_PublishDataCommon(char* data, char* property);
void MQTT_SetPropertyCode(char *propertyCode);
void MQTT_PublishRssi(int8_t newRssi);
void MQTT_PublishVersion(uint16_t hardver, uint16_t firmver, uint16_t mcuFirmver, uint16_t commonVer);
void MQTT_PublishSwitchState(uint8_t localId, uint8_t state);
void MQTT_PublishInfoModel(uint8_t localId, uint8_t model);
void MQTT_PublishWifiRepeaterState(uint8_t localId, uint8_t state);
void MQTT_PublishBlufi(uint8_t localId, uint8_t state);
void MQTT_PublishTimeActiveDevice(char* data);
void MQTT_PublishInfoWifi(char* data);
void MQTT_PublishIrAcSaveLocal(char* model, char* vendor, int8_t state);
void MQTT_PublishIrNonAcSaveLocal(char* model, char* protocol, int8_t state);
void MQTT_PublishAllIrLocalSetting(char* data);
void MQTT_PublishStateUpdateFirmware(char* data);
void MQTT_PublishUserData(uint32_t userId, int8_t state);
void MQTT_PublishActivityLog(uint8_t localId, uint8_t state, char* reason);
void MQTT_PublishOtherLog(char* log);
void MQTT_PublishInfoLocate(uint16_t major);
void MQTT_PublishPowerDaily(char* data);
void MQTT_PublishDataIR(char* data, char* property);
int MQTT_publishWithData(char* pData, char* pCode);
int MQTT_publishData(char* pValue, char* pCode);

}

#endif /*__MQTT_HANDLER_H*/
