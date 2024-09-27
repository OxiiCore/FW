/**
 ******************************************************************************
 * @file    MqttHandler.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "MqttHandler.h"
#include "Wifi_handler.h"
#include "HTG_Utility.h"
#include "Gateway_config.h"
#include "MKP_W_Protocol.h"
#include "OutputControl.h"
#include "HttpHandler.h"
#include "UART_Handler.h"
#include "lwip/sockets.h"
#include "lwip/dns.h"
#include "lwip/netdb.h"
#include "DateTime.h"
#include "mqtt_client.h"
#include "UartVoice.h"
#include "BLE_handler.h"
#include "FlashHandler.h"
#include "esp32/rom/rtc.h"
#include "wifi_repeater.h"
#include "WatchDog.h"
#include "timeCheck.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "MQTT_Handler"

#ifndef DISABLE_LOG_ALL
#define MQTT_LOG_INFO_ON
#endif

#ifdef MQTT_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define MAX_LEN_MSG 250
#define MQTT_PORT 1883

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool returnConfigWifi;
extern bool g_enTest;
extern bool g_registerOk;
extern char g_product_Id[PRODUCT_ID_LEN];
extern char g_password[PASSWORD_LEN];
extern struct tm timeLocal;
extern dataTimeoutDisconnect infoTimeoutDisconnect;
extern dataInfoWifiRepeater_t infoWifiRepeater;
extern mqtt_certKey_t *pMqttCertKey;

extern const uint8_t client_cert_pem_start[] asm("_binary_client_crt_start");
extern const uint8_t client_cert_pem_end[] asm("_binary_client_crt_end");
extern const uint8_t client_key_pem_start[] asm("_binary_client_key_start");
extern const uint8_t client_key_pem_end[] asm("_binary_client_key_end");

extern const uint8_t mqtt_eclipse_org_pem_start[]   asm("_binary_mqtt_eclipse_org_pem_start");
extern const uint8_t mqtt_eclipse_org_pem_end[]   asm("_binary_mqtt_eclipse_org_pem_end");

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool g_isMqttConnected = false;
bool g_mqttHaveNewCertificate = false;
bool needConfirmNewCerificate = false;
bool s_isFirstConnected = true;
char topic_filter[4][30] = {0};
int msgIdSubConfirm = -1;

uint8_t count_error_connect = 0;
uint16_t count_restart_client = 0;

mqtt_certKey_t certKeyMqtt = {"none", "none"};
mqtt_environment_t envir = {"none"};

esp_mqtt_client_handle_t g_mqttCientHandle;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void topic_name_filter(char *data, int len);
void sub_string(char *des,char *src,int start, int end);

/*******************************************************************************
 * Process Properties
 ******************************************************************************/
void MQTT_SubscribeToDeviceTopic(char *product_Id)
{
	if(!g_mqttHaveNewCertificate) return;
	char topicName[50] = "";
	subTopicFromProductId(product_Id, topicName);
	int msg_id = esp_mqtt_client_subscribe(g_mqttCientHandle, topicName, 0);
    log_info(" Subcribe to topic: %s , id: %d", topicName, msg_id);

}

int MQTT_SubscribeTopicGetCert()
{
	char ptopic[100] = "";
	#ifdef AWS_PHASE_STAGING
	sprintf(ptopic, "certificates/stg/getcert/%s", g_product_Id);
	#elif defined(AWS_PHASE_DEVERLOP)
	sprintf(ptopic, "certificates/dev/getcert/%s", g_product_Id);
	#elif  defined(AWS_PHASE_PRODUCTION)
	sprintf(ptopic, "certificates/getcert/%s", g_product_Id);
	#endif
	int msg_id = esp_mqtt_client_subscribe(g_mqttCientHandle, ptopic, 0);
    log_info(" Subcribe to topic: %s , id: %d", ptopic, msg_id);
	return msg_id;
}

int MQTT_SubscribeTopicConfirmCert()
{
	char ptopic[100] = "";
	#ifdef AWS_PHASE_STAGING
	sprintf(ptopic, "certificates/stg/confirm/%s", g_product_Id);
	#elif defined(AWS_PHASE_DEVERLOP)
	sprintf(ptopic, "certificates/dev/confirm/%s", g_product_Id);
	#elif  defined(AWS_PHASE_PRODUCTION)
	sprintf(ptopic, "certificates/confirm/%s", g_product_Id);
	#endif
	int msg_id = esp_mqtt_client_subscribe(g_mqttCientHandle, ptopic, 0);
    log_info(" Subcribe to topic: %s , id: %d", ptopic, msg_id);
	return msg_id;
}

/*
Note: If message is too long, there will be multiple event
For now, message too long is not handled
*/
void MQTT_data_cb(esp_mqtt_event_handle_t event)
{
	char *topic = (char *)malloc(event->topic_len + 1);
	memcpy(topic, event->topic, event->topic_len);
	topic[event->topic_len] = 0;
	log_info("[Receive] topic: %s", topic);

	char *data = (char *)malloc(event->data_len + 1);
	memcpy(data, event->data + event->current_data_offset, event->data_len);
	data[event->data_len] = 0;
	printf("[Receive] data [%d/%d bytes]: %s\n", event->data_len + event->current_data_offset, event->total_data_len, data);

	if(strncmp(topic,"certificates",12) == 0)
	{	
		PROTO_processCertificate(topic, data);
	}
	else
	{
		topic_name_filter(topic, event->topic_len);

		// log_info("Username: %s\n", topic_filter[USER_NAME]);
		// log_info("EventType: %s\n", topic_filter[EVENT_TYPE]);
		// log_info("LocalID: %s\n", topic_filter[LOCAL_ID]);
		// log_info("PropertyCode: %s\n", topic_filter[PROPERTY_CODE]);

		PROTO_processCmd(data);
	}	
	
	free(topic);
	free(data);
}

/*******************************************************************************
 * MQTT Event
 ******************************************************************************/
static esp_err_t mqtt_event_handler(esp_mqtt_event_handle_t event)
{
	// your_context_t *context = event->context;
	switch (event->event_id)
	{
		case MQTT_EVENT_CONNECTED:
		{
			log_info("MQTT_EVENT_CONNECTED");
			count_error_connect = 0;
			count_restart_client = 0;

			MQTT_SubscribeToDeviceTopic(g_product_Id);
			if(!g_mqttHaveNewCertificate) MQTT_SubscribeTopicGetCert();
			if(needConfirmNewCerificate) msgIdSubConfirm = MQTT_SubscribeTopicConfirmCert();

			g_isMqttConnected = true;
			if (s_isFirstConnected)
			{
				if(!g_enTest)
				{
					uartVoice_sendRaInfo();
					if(!g_mqttHaveNewCertificate)
					{
						MQTT_PublishRequestGetCeritificate(g_product_Id);
					}
				}
				s_isFirstConnected = false;
			}

			MQTT_connectToServerDone();
			uartVoice_needUpdateAllParam();
			break;
		}
		case MQTT_EVENT_DISCONNECTED:
		{
			log_info("MQTT_EVENT_DISCONNECTED");
			g_isMqttConnected = false;
			break;
		}
		case MQTT_EVENT_SUBSCRIBED:
			log_info("MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
			if(event->msg_id == msgIdSubConfirm)
			{
				if(needConfirmNewCerificate)
				{
					MQTT_PublishRequestConfirmCeritificate(g_product_Id);
					needConfirmNewCerificate = false;
				}
			}	
			break;
		case MQTT_EVENT_UNSUBSCRIBED:
			log_info("MQTT_EVENT_UNSUBSCRIBED, msg_id=%d", event->msg_id);
			break;
		case MQTT_EVENT_PUBLISHED:
			log_info("MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
			break;
		case MQTT_EVENT_DATA:
			log_info("MQTT_EVENT_DATA");
			MQTT_data_cb(event);
			break;
		case MQTT_EVENT_ERROR:
			log_info("MQTT_EVENT_ERROR");
			count_error_connect++;
			if (count_error_connect >= 12) 
			{
				MQTT_restartClient();
				count_error_connect = 0;
			}
			break;
		default:
			log_info("Other event id:%d", event->event_id);
			break;
		}
	return ESP_OK;
}

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void MQTT_Initialize()
{
	if(FlashHandler_getEnvironmentMqttInStore() == false)
    {
        FlashHandler_saveEnvironmentMqttInStore();
    }
	if(FlashHandler_getCertKeyMqttInStore() == false)
	{
		// FlashHandler_saveCertKeyMqttInStore();
	}
	else
	{
		if(strcmp(certKeyMqtt.cert,"none") == 0 && strcmp(certKeyMqtt.key,"none") == 0)
		{
			g_mqttHaveNewCertificate = false;
		}
		else
		{
			g_mqttHaveNewCertificate = true;
			if(strcmp(envir.environment, ENVIR_STR) != 0)    //sai envir hoac envir moi
            {
                g_mqttHaveNewCertificate = false;
                printf("had cert but bad cert\n");
            }
		}
	}
	printf("cer is have new cer: %s, len cer: %d len key: %d\n",g_mqttHaveNewCertificate == true ? "yes":"no", strlen(certKeyMqtt.cert), strlen(certKeyMqtt.key));
	if(!g_mqttHaveNewCertificate)
	{
		strcpy(envir.environment, ENVIR_STR);
		strcpy(certKeyMqtt.cert, (const char*)client_cert_pem_start);
		strcpy(certKeyMqtt.key, (const char*)client_key_pem_start);
		printf("copy cert key default: %d, %d\n", strlen(certKeyMqtt.cert), strlen(certKeyMqtt.key));
	}
	
	const esp_mqtt_client_config_t mqtt_cfg = {
        .event_handle = mqtt_event_handler,
		#ifdef AWS_PHASE_PRODUCTION
			.uri = "mqtts://a1c5v69u5m9t9z-ats.iot.ap-southeast-1.amazonaws.com:8883",
        #else
            .uri = "mqtts://atun55ecc1yka-ats.iot.ap-southeast-1.amazonaws.com:8883",
        #endif
		.client_id = g_product_Id,
        .cert_pem = (const char *)mqtt_eclipse_org_pem_start,
        .client_cert_pem = (const char *)(certKeyMqtt.cert),
        .client_key_pem = (const char *)(certKeyMqtt.key),
    };
	g_mqttCientHandle = esp_mqtt_client_init(&mqtt_cfg);
}

void MQTT_Start()
{
	if (!g_isMqttConnected)
	{
		esp_mqtt_client_start(g_mqttCientHandle);
	}
}

void MQTT_Stop()
{
	if (g_isMqttConnected)
	{
		esp_mqtt_client_stop(g_mqttCientHandle);
	}
}

void MQTT_restartClient()
{
	log_error(" -> Restart MQTT Client When MQTT_EVENT_ERROR");
	Wifi_stop();
	Oxii_Delay_Ms_Random(3000, 5000);
	Wifi_start();
	count_restart_client++;
	log_error(" --> %s: %d", __func__, count_restart_client);
}

void MQTT_connectToServerDone()
{
	printf("mqtt connect done\n");
	if (returnConfigWifi)
	{
		returnConfigWifi = false;
        Flash_saveReturnConfigWifi();
		ESP_resetChip();
	}
	if (infoTimeoutDisconnect.confirmTimeoutDisconnect) 
    {
		// khi có kết nối với server trở lại sẽ kết thúc task xử lý quá trình mất kết nối
        log_info("End process timeout disconnect");
        infoTimeoutDisconnect.confirmTimeoutDisconnect = false;
		vTaskDelay(1000/ portTICK_RATE_MS);
        if (infoTimeoutDisconnect.wifiMode == 1)
        {
			// nếu mode wifi trước khi timeout disconnect đang repeater thì sẽ return repeater
			log_info("Return wifi repeater");
            infoWifiRepeater.check_wifiRepeater = true;
            Flash_saveInfoRepeater();
        }
        infoTimeoutDisconnect.wifiMode = 0;
        Flash_saveInfoTimeoutDisconnect();
		ESP_resetChip();
    }
}

void MQTT_PublishToThisDeviceTopic(char *pubData)
{
	MQTT_PublishToDeviceTopic(g_product_Id, pubData);
}

int MQTT_PublishToDeviceTopic(char* pubTopicName,char* pubData)
{
	if(!g_mqttHaveNewCertificate)
	{
		return 0;
	}
	if (!g_isMqttConnected)
	{
		return -1;
	}
	if(esp_mqtt_client_publish(g_mqttCientHandle, pubTopicName, pubData, strlen(pubData), 0, 0) == -1)
	{
		return -1;
	}
	log_info(" [Device] Publish Topic: %s", pubTopicName);
	printf(" [Device] Publish Data: %s\n", pubData);

	//pubTopicFromProductId(productId, topicName);
	//mqtt_publish(client, topicName, pubData, strlen(pubData), 0, 0);
	
	return 0;
}

void MQTT_PublishVersion(uint16_t hardver, uint16_t firmver, uint16_t mcuFirmver, uint16_t commonVer)
{
    if(!g_mqttHaveNewCertificate)
    {
        return;
    }
    char pData[MAX_LEN_MSG] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"seriNumber\":\"%s\",\"hardwareVerOfFirm\":\"%d\",\"firmwareVersion\":\"%d\",\"mcuFirmVer\":\"%d\",\"commonVer\":\"%d\"}}",g_product_Id,hardver, firmver, mcuFirmver, commonVer);

    pubTopicFromProductId(g_product_Id,"UP","1","f_version",pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData); 
}

void MQTT_PublishRssi(int8_t newRssi)
{
	if(!g_mqttHaveNewCertificate)
	{
		return;
	}
    char pData[MAX_LEN_MSG] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":%d}",newRssi);

    pubTopicFromProductId(g_product_Id,"UP","0","rssi",pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishSwitchState(uint8_t localId, uint8_t state)
{
	if(!g_mqttHaveNewCertificate)
	{
		return;
	}
	char localIdStr[10];
	sprintf(localIdStr,"%d",localId);
    char pData[50] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":%d}",state);

    pubTopicFromProductId(g_product_Id,"UP",localIdStr,(char*)PROPERTY_CODE_W_SWITCH,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishInfoModel(uint8_t localId, uint8_t model)
{
	char localIdStr[10];
	sprintf(localIdStr,"%d",localId);
    char pData[50] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":%d}",model);

    pubTopicFromProductId(g_product_Id,"UP",localIdStr,(char*)PROPERTY_CODE_UPDATE_MODEL,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishWifiRepeaterState(uint8_t localId, uint8_t state)
{
	char localIdStr[10];
	sprintf(localIdStr,"%d",localId);
    char pData[50] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":%d}",state);

    pubTopicFromProductId(g_product_Id,"UP",localIdStr,(char*)PROPERTY_CODE_WIFI_REPEATER,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishBlufi(uint8_t localId, uint8_t state)
{
	char localIdStr[10];
	sprintf(localIdStr,"%d",localId);
    char pData[50] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":%d}",state);

    pubTopicFromProductId(g_product_Id,"UP",localIdStr,(char*)PROPERTY_CODE_UPDATE_BLUFI,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishTimeActiveDevice(char* data)
{
	char* pData = (char*)malloc(strlen(data) + 20);
    char pubTopicName[100] = {0};
	sprintf(pData, "{\"d\":%s}",data);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)PROPERTY_CODE_ACTIVE_DEVICE,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData); 
	free(pData);                                   
}

void MQTT_PublishInfoWifi(char* data)
{
	char* pData = (char*)malloc(strlen(data) + 20);
    char pubTopicName[100] = {0};
	sprintf(pData, "{\"d\":%s}",data);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)PROPERTY_CODE_INFO_WIFI,pubTopicName);
    MQTT_PublishToDeviceTopic(pubTopicName,pData); 
	free(pData);                                   
}

void MQTT_PublishIrAcSaveLocal(char* model, char* vendor, int8_t state)
{
	char localIdStr[10];
	sprintf(localIdStr,"%d",1);
    char pData[100] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"Model\":\"%s\",\"Vendor\":\"%s\",\"Status\":%d}}", model, vendor, state);

    pubTopicFromProductId(g_product_Id,"UP",localIdStr,(char*)PROPERTY_CODE_SAVE_IR_AC,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishIrNonAcSaveLocal(char* model, char* protocol, int8_t state)
{
	char localIdStr[10];
	sprintf(localIdStr,"%d",1);
    char pData[100] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"Model\":\"%s\",\"Protocol\":\"%s\",\"Status\":%d}}", model, protocol, state);

    pubTopicFromProductId(g_product_Id,"UP",localIdStr,(char*)PROPERTY_CODE_SAVE_IR_NONAC,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishAllIrLocalSetting(char* data)
{
	char* pData = (char*)malloc(strlen(data) + 20);
    char pubTopicName[100] = {0};
	sprintf(pData, "{\"d\":%s}",data);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)PROPERTY_CODE_IR_LOCAL_SETTING,pubTopicName);
    MQTT_PublishToDeviceTopic(pubTopicName,pData); 
	free(pData);                                   
}

void MQTT_PublishStateUpdateFirmware(char* data)
{
	char* pData = (char*)malloc(strlen(data) + 20);
    char pubTopicName[100] = {0};
	sprintf(pData, "{\"d\":%s}",data);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)PROPERTY_CODE_UPDATE_FIRMWARE,pubTopicName);
    MQTT_PublishToDeviceTopic(pubTopicName,pData); 
	free(pData);                                   
}

void MQTT_PublishDataIR(char* data, char* property)
{
	char* pData = (char*)malloc(strlen(data) + 20);
    char pubTopicName[100] = {0};
	sprintf(pData, "{\"d\":\"%s\"}",data);

    pubTopicFromProductId(g_product_Id,"UP","1",property,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData); 
	free(pData);
}

void MQTT_PublishUserData(uint32_t userId, int8_t state)
{
	char localIdStr[10];
	sprintf(localIdStr,"%d",1);
    char pData[100] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"userId\":%u,\"status\":%d}}", userId, state);

    pubTopicFromProductId(g_product_Id,"UP",localIdStr,(char*)PROPERTY_CODE_USER_DATA,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishActivityLog(uint8_t localId, uint8_t state, char* reason)
{
    char pData[MAX_LEN_MSG] = "[]";
    char pubTopicName[100] = {0};
	char timeString[50] = "";
    sprintf(timeString, "%s%02d-%02d-%02d %02d:%02d:%02d", timeLocal.tm_year >= 100 ? "20" : "19", 
															timeLocal.tm_year >= 100 ?  timeLocal.tm_year - 100 : timeLocal.tm_year, 
															timeLocal.tm_mon+1, timeLocal.tm_mday,
                                                            timeLocal.tm_hour, timeLocal.tm_min, timeLocal.tm_sec);
    sprintf((char*)pData,"{\"d\":{\"time\":\"%s\",\"log\":[{\"id\":%d,\"state\":%d,\"reason\":\"%s\"}]}}", timeString, localId, state, reason);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)PROPERTY_CODE_ACTIVITY_LOG,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishOtherLog(char* log)
{
    char pData[MAX_LEN_MSG] = "[]";
    char pubTopicName[100] = {0};
	char timeString[50] = "";
    sprintf(timeString, "%s%02d-%02d-%02d %02d:%02d:%02d", timeLocal.tm_year >= 100 ? "20" : "19", 
															timeLocal.tm_year >= 100 ?  timeLocal.tm_year - 100 : timeLocal.tm_year, 
															timeLocal.tm_mon+1, timeLocal.tm_mday,
                                                            timeLocal.tm_hour, timeLocal.tm_min, timeLocal.tm_sec);
    sprintf((char*)pData,"{\"d\":{\"time\":\"%s\",\"log\":%s}}", timeString, log);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)PROPERTY_CODE_ACTIVITY_LOG,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishInfoLocate(uint32_t otp)
{
    char pData[MAX_LEN_MSG] = "[]";
    char pubTopicName[100] = {0};
	char timeString[50] = "";
    sprintf(timeString, "%s%02d-%02d-%02d %02d:%02d:%02d", timeLocal.tm_year >= 100 ? "20" : "19", 
															timeLocal.tm_year >= 100 ?  timeLocal.tm_year - 100 : timeLocal.tm_year, 
															timeLocal.tm_mon+1, timeLocal.tm_mday,
                                                            timeLocal.tm_hour, timeLocal.tm_min, timeLocal.tm_sec);
    sprintf((char*)pData,"{\"d\":{\"time\":\"%s\",\"otp\":%06d}}", timeString, otp);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)PROPERTY_CODE_INFO_LOCATE,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void MQTT_PublishPowerDaily(char* data)
{
	char* pData = (char*)malloc(strlen(data) + 20);
    char pubTopicName[100] = {0};
	sprintf(pData, "{\"d\":%s}",data);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)PROPERTY_CODE_ENERGY_DAILY,pubTopicName);
    MQTT_PublishToDeviceTopic(pubTopicName,pData); 
	free(pData);                                   
}

void MQTT_PublishDataCommon(char* data, char* property)
{
	char pData[MAX_LEN_MSG] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":%s}",data);

    pubTopicFromProductId(g_product_Id,"UP","1",property,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData); 
}

int MQTT_publishWithData(char* pData, char* pCode)
{
    char pubTopicName[100] = {0};
	pubTopicFromProductId(g_product_Id,"UP","1",pCode,pubTopicName); 

	if(!g_mqttHaveNewCertificate)
	{
		return 0;
	}
	if (!g_isMqttConnected)
		return -1;

	MQTT_PublishToDeviceTopic(pubTopicName,pData);										
	printf("\r\n");
	return 0;
}

int MQTT_publishData(char* pValue, char* pCode)
{
	char pData[MAX_LEN_MSG] = "[]";
    char pubTopicName[100] = {0};
	sprintf((char*)pData,"{\"d\":%s}",pValue);
	pubTopicFromProductId(g_product_Id,"UP","1",pCode,pubTopicName); 

	if(!g_mqttHaveNewCertificate)
	{
		return 0;
	}
	if (!g_isMqttConnected)
		return -1;

	MQTT_PublishToDeviceTopic(pubTopicName,pData);										
	printf("\r\n");
	return 0;
}

int MQTT_PublishRequestGetCeritificate(char* productId)
{
	char pData[100] = "";
	char pTopic[100] = "";
	#ifdef AWS_PHASE_STAGING
	strcpy((char*)pTopic, "certificates/stg/getcert");
	#elif defined(AWS_PHASE_DEVERLOP)
	strcpy((char*)pTopic, "certificates/dev/getcert");
	#elif  defined(AWS_PHASE_PRODUCTION)
	strcpy((char*)pTopic, "certificates/getcert");
	#endif
	sprintf((char*)pData,"{\"serial_number\":\"%s\"}",productId);
	if (!g_isMqttConnected)
		return -1;
	if(esp_mqtt_client_publish(g_mqttCientHandle, pTopic, pData, strlen(pData), 0, 0) == -1)
	{
		return -1;
	}
	log_info(" [Device] Publish Topic: %s",pTopic);
	log_info(" [Device] Publish Data: %s",pData);
	return 0;
}

int MQTT_PublishRequestConfirmCeritificate(char* productId)
{
	char pData[100] = "";
	char pTopic[100] = "";
	#ifdef AWS_PHASE_STAGING
	strcpy((char*)pTopic, "certificates/stg/confirm");
	#elif defined(AWS_PHASE_DEVERLOP)
	strcpy((char*)pTopic, "certificates/dev/confirm");
	#elif  defined(AWS_PHASE_PRODUCTION)
	strcpy((char*)pTopic, "certificates/confirm");
	#endif
	sprintf((char*)pData,"{\"serial_number\":\"%s\"}",productId);
	if (!g_isMqttConnected)
		return -1;
	if(esp_mqtt_client_publish(g_mqttCientHandle, pTopic, pData, strlen(pData), 0, 0) == -1)
	{
		return -1;
	}
	log_info(" [Device] Publish Topic: %s",pTopic);
	log_info(" [Device] Publish Data: %s",pData);
	return 0;
}

void sub_string(char *des,char *src,int start, int end)
{
    int index = 0;
    for(int i = start + 1; i < end; i++)
    {
        des[index++] = src[i];
    }
    des[index] = '\0';
}

void topic_name_filter(char *data, int len)
{
    // format topic: d/proId/s/username/event_type/localID/propertycode
	// format ota topic: d/proId/s/admin/UF
    int index[7], count = 0, count_sub = 0;
    for(int i = 0; i < len; i++)
    {
        if(data[i] == '/')
        {
            index[count++] = i;
        }
    }
    index[count] = len; //cuoi cua topic name khong co dau "/" nen phai them chi so vao cuoi

    for(int i = 2; i < count; i++)
    {
        sub_string(topic_filter[count_sub++],data,index[i],index[i+1]);
    }
    
}

void MQTT_SetPropertyCode(char *propertyCode)
{
	strcpy(topic_filter[PROPERTY_CODE] , propertyCode);
}

static void taskCheckFileCertificate(void* arg)
{
	while(1)
	{
		if(pMqttCertKey != NULL)
		{
			if(strlen(pMqttCertKey->key) > 0 && strlen(pMqttCertKey->cert) > 0)
			{
				esp_mqtt_client_disconnect(g_mqttCientHandle); //-> mqtt ->force to state timeout then auto reconnect
				printf("update config mqtt...\n");
				strcpy(certKeyMqtt.cert, (const char*)pMqttCertKey->cert);
				strcpy(certKeyMqtt.key, (const char*)pMqttCertKey->key);
				//update config
				// const esp_mqtt_client_config_t mqtt_cfg = {
				// .uri = "mqtts://atun55ecc1yka-ats.iot.ap-southeast-1.amazonaws.com:8883",
				// .event_handle = mqtt_event_handler,
				// .client_cert_pem = (const char *)(certKeyMqtt.cert),
				// .client_key_pem = (const char *)(certKeyMqtt.key),
				// .cert_pem = (const char *)mqtt_eclipse_org_pem_start,
				// .client_id = g_product_Id,
				// };
				// esp_mqtt_set_config(g_mqttCientHandle,&mqtt_cfg);
				printf("start reconnect mqtt...\n");//should call reconnect (force reconnect)  from disconnect
				esp_mqtt_client_reconnect(g_mqttCientHandle);
				needConfirmNewCerificate = true;
				break;
			}
			else{
				break;
			}
		}
		else{
			break;
		}
	}
	if(pMqttCertKey != NULL)
	{
		free(pMqttCertKey);
		pMqttCertKey = NULL;
	}
	vTaskDelete(NULL);
}

void MqttHandle_startCheckNewCerificate()
{
	xTaskCreate(taskCheckFileCertificate, "taskFileCertificate", 4096, NULL, 5, NULL);
}

/***********************************************/