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
#include "SMT_Protocol.h"
#include "OutputControl.h"
#include "HttpHandler.h"
#include "lwip/sockets.h"
#include "lwip/dns.h"
#include "lwip/netdb.h"
#include "DateTime.h"
#include "mqtt_client.h"
#include "UartVoice.h"
#include "UartTouch.h"
#include "BLE_handler.h"
#include "FlashHandler.h"
// #include "esp32/rom/rtc.h"  // Commented out for ESP32-C3
#include "wifi_repeater.h"
#include "WatchDog.h"
#include "timeCheck.h"
#include "BLE_Mesh_handler.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "MQTT_Handler"

#ifndef DISABLE_LOG_ALL
#define MQTT_LOG_INFO_ON
#endif

#ifdef MQTT_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_warn(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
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
extern bool g_registerOk;
extern bool bleMesh_wifiWakeUp;
extern bool checkUpdateInfoNormalNode;
extern char g_product_Id[PRODUCT_ID_LEN];
extern char g_password[PASSWORD_LEN];
extern uint32_t timeCheckWifiWakeUp;
extern uint32_t timeUpdateInfoNormalNode;

extern struct tm timeLocal;
extern info_repeater_t info_repeater;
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

esp_mqtt_client_handle_t g_mqttClientOxii;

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
	int msg_id = esp_mqtt_client_subscribe(g_mqttClientOxii, topicName, 0);
    log_info(" Subcribe to topic: %s , id: %d", topicName, msg_id);

}

void MQTT_SubscribeToControlTopic(char *product_Id)
{
	if(!g_mqttHaveNewCertificate) return;
	char topicName[100] = "";
	sprintf(topicName, "d/%s/s/control", product_Id);
	int msg_id = esp_mqtt_client_subscribe(g_mqttClientOxii, topicName, 0);
    log_info(" Subcribe to control topic: %s , id: %d", topicName, msg_id);
}

void MQTT_SubscribeToConfigTopic(char *product_Id)
{
	if(!g_mqttHaveNewCertificate) return;
	char topicName[100] = "";
	sprintf(topicName, "d/%s/s/config", product_Id);
	int msg_id = esp_mqtt_client_subscribe(g_mqttClientOxii, topicName, 0);
    log_info(" Subcribe to config topic: %s , id: %d", topicName, msg_id);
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
	int msg_id = esp_mqtt_client_subscribe(g_mqttClientOxii, ptopic, 0);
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
	int msg_id = esp_mqtt_client_subscribe(g_mqttClientOxii, ptopic, 0);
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
	log_info("[Receive] data [%d/%d bytes]: %s", event->data_len + event->current_data_offset, event->total_data_len, data);

	if(strncmp(topic,"certificates",12) == 0)
	{	
		PROTO_processCertificate(topic, data);
	}
	else if(strstr(topic, "/control") != NULL)
	{
		// Handle control topic messages
		log_info("[Control Topic] Received message: %s", data);
		PROTO_processControlTopic(data);
	}
	else if(strstr(topic, "/config") != NULL)
	{
		// Handle config topic messages
		log_info("[Config Topic] Received message: %s", data);
		PROTO_processConfigTopic(data);
	}
	else if(strstr(topic, "lock_status") != NULL)
	{
		// Handle lock_status topic messages (connect to lock)
		log_info("[Lock Status Topic] Received message: %s", data);
		PROTO_processLockStatusTopic(data);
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
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
	esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
	// your_context_t *context = event->context;
	switch (event->event_id)
	{
		case MQTT_EVENT_CONNECTED:
		{
			log_info("MQTT_EVENT_CONNECTED");
			count_error_connect = 0;
			count_restart_client = 0;

			MQTT_SubscribeToDeviceTopic(g_product_Id);
			MQTT_SubscribeToControlTopic(g_product_Id);
			MQTT_SubscribeToConfigTopic(g_product_Id);

			if (!g_mqttHaveNewCertificate) MQTT_SubscribeTopicGetCert();
			if (needConfirmNewCerificate) msgIdSubConfirm = MQTT_SubscribeTopicConfirmCert();

			g_isMqttConnected = true;
			if (s_isFirstConnected)
			{
				if (!g_mqttHaveNewCertificate)
				{
					MQTT_PublishRequestGetCeritificate(g_product_Id);
				}
				s_isFirstConnected = false;
			}
			MQTT_connectToServerDone();

			uartTouch_sendMspInfo();
			vTaskDelay(10/portTICK_PERIOD_MS);
			// Voice feature removed
			// uartVoice_sendRaInfo();
			vTaskDelay(10/portTICK_PERIOD_MS);
			uartTouch_needUpdateAllParam();
			vTaskDelay(10/portTICK_PERIOD_MS);
			BLE_Mesh_reportAllSetting();

			checkUpdateInfoNormalNode = true;
			timeUpdateInfoNormalNode = 0;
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
			if (bleMesh_wifiWakeUp) 
			{
				timeCheckWifiWakeUp = xTaskGetTickCount();
			}
			MQTT_data_cb(event);
			break;
		case MQTT_EVENT_ERROR:
			log_info("MQTT_EVENT_ERROR");
			count_error_connect++;
			if (count_error_connect >= 6) 
			{
				MQTT_restartClient();
				count_error_connect = 0;
			}
			break;
		default:
			log_info("Other event id:%d", event->event_id);
			break;
	}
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
                log_warn("had cert but bad cert");
            }
		}
	}
	log_info("cer is have new cer: %s, len cer: %d len key: %d",g_mqttHaveNewCertificate == true ? "yes":"no", strlen(certKeyMqtt.cert), strlen(certKeyMqtt.key));
	if(!g_mqttHaveNewCertificate)
	{
		strcpy(envir.environment, ENVIR_STR);
		strcpy(certKeyMqtt.cert, (const char*)client_cert_pem_start);
		strcpy(certKeyMqtt.key, (const char*)client_key_pem_start);
		log_info("copy cert key default: %d, %d", strlen(certKeyMqtt.cert), strlen(certKeyMqtt.key));
	}
	
	const esp_mqtt_client_config_t mqtt_cfg = {
		.broker = {
			.address = {
				#ifdef AWS_PHASE_PRODUCTION
					.uri = "mqtts://a1c5v69u5m9t9z-ats.iot.ap-southeast-1.amazonaws.com:8883",
				#else
					.uri = "mqtts://a900bu7wan57n-ats.iot.ap-southeast-1.amazonaws.com:8883",
				#endif
			},
			.verification = {
				.certificate = (const char *)mqtt_eclipse_org_pem_start,
			},
		},
		.credentials = {
			.client_id = g_product_Id,
			.authentication = {
				.password = NULL,
				.certificate = (const char *)(certKeyMqtt.cert),
				.key = (const char *)(certKeyMqtt.key),
			},
		},
		.session = {
			.keepalive = 60,
		},
    };
	g_mqttClientOxii = esp_mqtt_client_init(&mqtt_cfg);
	
	// Register event handler for ESP-IDF 5.x
	esp_mqtt_client_register_event(g_mqttClientOxii, MQTT_EVENT_ANY, mqtt_event_handler, NULL);
}

void MQTT_Start()
{
	if (!g_isMqttConnected)
	{
		esp_mqtt_client_start(g_mqttClientOxii);
	}
}

void MQTT_Stop()
{
	if (g_isMqttConnected)
	{
		esp_err_t err = ESP_OK;
		err = esp_mqtt_client_stop(g_mqttClientOxii);
		if (err != ESP_OK ) 
		{
			log_error("Stop MQTT Fail");
		}
		else 
		{
			log_info("Stop MQTT Success");
			g_isMqttConnected = false;
		}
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
	log_info("mqtt connect done");
}

void MQTT_PublishToThisDeviceTopic(char *pubData)
{
	MQTT_PublishToDeviceTopic(g_product_Id, pubData);
}

int MQTT_PublishToDeviceTopic(char* pubTopicName, char* pubData)
{
	if (!g_mqttHaveNewCertificate)
	{
		return 0;
	}
	if (!g_isMqttConnected)
	{
		return -1;
	}
	if (esp_mqtt_client_publish(g_mqttClientOxii, pubTopicName, pubData, strlen(pubData), 0, 0) == -1)
	{
		return -1;
	}
	log_info(" [Device] Publish Topic: %s", pubTopicName);
	log_info(" [Device] Publish Data: %s", pubData);

	return 0;
}

void MQTT_PublishToDeviceTopicBleMesh(char* pubTopicName, char* pubData)
{
	if (!g_mqttHaveNewCertificate) return;
	if (!g_isMqttConnected) return;
    if (esp_mqtt_client_publish(g_mqttClientOxii, pubTopicName, pubData, strlen(pubData), 0, 0) == -1) return;

	log_info(" [Device] ===> Ble Mesh Publish Topic: %s", pubTopicName);
}

void MQTT_PublishCheckAlive()
{
    char pData[50] = "{\"d\":1}";
    char pubTopicName[100] = {0};

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)PROPERTY_CODE_CHECK_ALIVE,pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);
}

void MQTT_PublishVersion(uint16_t hardver, uint16_t commonVer, uint16_t firmver, uint16_t mcuFirmver, uint16_t mcu2Firmver)
{
    if(!g_mqttHaveNewCertificate)
    {
        return;
    }
    char pData[MAX_LEN_MSG] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":{\"seriNumber\":\"%s\",\"hardwareVerOfFirm\":\"%d\",\"commonVer\":\"%d\",\"firmwareVersion\":\"%d\",\"mcuFirmVer\":\"%d\",\"mcu2Firmver\":\"%d\"}}",g_product_Id,hardver,commonVer,firmver,mcuFirmver,mcu2Firmver);

    pubTopicFromProductId(g_product_Id,"UP","1",(char*)PRO_CODE_F_VERSION,pubTopicName); 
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

    pubTopicFromProductId(g_product_Id,"UP","0",(char*)PROPERTY_CODE_WIFI_RSSI,pubTopicName); 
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

void MQTT_PublishAllSwitchState(uint8_t state)
{
	for (uint8_t i = 0; i < 4; i++)
	{
		MQTT_PublishSwitchState(i+1, state);
                vTaskDelay(10/portTICK_PERIOD_MS);
	}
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

void MQTT_PublishLockStatus(const char* status, const char* seriNumber, uint64_t timestamp)
{
	if(!g_mqttHaveNewCertificate)
	{
		return;
	}
	if (!g_isMqttConnected)
	{
		return;
	}
	
	char pData[200] = {0};
	char pubTopicName[100] = {0};
	
	// Format: {"d": {"status":"lock","seriNumber":"A4C138D5CCD3","timestamp":1764133517000}}
	// Note: d is a JSON object, not a JSON string
	sprintf(pData, "{\"d\":{\"status\":\"%s\",\"seriNumber\":\"%s\",\"timestamp\":%llu}}", 
	        status, seriNumber, timestamp);
	
	pubTopicFromProductId(g_product_Id, "UP", "1", (char*)PROPERTY_CODE_LOCK_STATUS, pubTopicName);
	MQTT_PublishToDeviceTopic(pubTopicName, pData);
}

void MQTT_PublishLockConnection(const char* seriNumber, bool connected)
{
	if(!g_mqttHaveNewCertificate)
	{
		return;
	}
	if (!g_isMqttConnected)
	{
		return;
	}
	
	char pData[200] = {0};
	char pubTopicName[100] = {0};
	
	// Format: {"d": {"seriNumber":"A4C138E1EC4D","connected":"1"}}
	sprintf(pData, "{\"d\":{\"seriNumber\":\"%s\",\"connected\":\"%d\"}}", 
	        seriNumber, connected ? 1 : 0);
	sprintf(pubTopicName, "d/%s/p/UP/1/lock_connection/smarthiz", g_product_Id);
	if (esp_mqtt_client_publish(g_mqttClientOxii, pubTopicName, pData, strlen(pData), 0, 0) == -1)
	{
		log_error("Failed to publish lock connection status");
		return;
	}
	
	log_info(" [Lock Connection] Publish Topic: %s", pubTopicName);
	log_info(" [Lock Connection] Publish Data: %s", pData);
}

void MQTT_PublishLockControlAddPass(const char* seriNumber, const char* lock_name, uint32_t key_id, 
                                     const char* password, uint8_t permission, bool enabled, 
                                     uint32_t valid_from, uint32_t valid_to, bool success)
{
	if(!g_mqttHaveNewCertificate)
	{
		return;
	}
	if (!g_isMqttConnected)
	{
		return;
	}
	
	char pData[500] = {0};
	char pubTopicName[100] = {0};
	
	// Determine passwordType based on valid_from and valid_to
	const char* password_type = "permanent";
	if (valid_from > 0 || valid_to > 0) {
		password_type = "temporary";
	}
	
	// Use empty string if lock_name is NULL or empty
	const char* name_str = (lock_name && strlen(lock_name) > 0) ? lock_name : "";
	
	// Format: {"d": {"action":"ADD_PASS","success":"1","seriNumber":"A4C138E1EC4D","data":{"id":3746734,"name":"","password":"987654","permission":0,"enabled":true,"type":"password","passwordType":"permanent","validFrom":0,"validTo":0}}}
	sprintf(pData, "{\"d\":{\"action\":\"ADD_PASS\",\"success\":\"%d\",\"seriNumber\":\"%s\",\"data\":{\"id\":%" PRIu32 ",\"name\":\"%s\",\"password\":\"%s\",\"permission\":%d,\"enabled\":%s,\"type\":\"password\",\"passwordType\":\"%s\",\"validFrom\":%" PRIu32 ",\"validTo\":%" PRIu32 "}}}",
	        success ? 1 : 0, seriNumber, key_id, name_str, password, permission, enabled ? "true" : "false", password_type, valid_from, valid_to);
	
	// Topic: d/MCTC3001/p/UP/1/lock_control/smarthiz
	sprintf(pubTopicName, "d/%s/p/UP/1/lock_config/smarthiz", g_product_Id);
	
	if (esp_mqtt_client_publish(g_mqttClientOxii, pubTopicName, pData, strlen(pData), 0, 0) == -1)
	{
		log_error("Failed to publish lock control add pass");
		return;
	}
	log_info(" [Lock Control] Publish Topic: %s", pubTopicName);
	log_info(" [Lock Control] Publish Data: %s", pData);
}

void MQTT_PublishLockControlDelPass(const char* seriNumber, const char* lock_name, uint32_t key_id, 
                                     uint8_t key_type, bool success)
{
	if(!g_mqttHaveNewCertificate)
	{
		return;
	}
	if (!g_isMqttConnected)
	{
		return;
	}
	
	char pData[400] = {0};
	char pubTopicName[100] = {0};
	
	// Use empty string if lock_name is NULL or empty
	const char* name_str = (lock_name && strlen(lock_name) > 0) ? lock_name : "";
	
	// Format: {"d": {"action":"DEL_PASS","success":"1","seriNumber":"A4C138E1EC4D","data":{"id":5424321,"name":"","type":"password"}}}
	sprintf(pData, "{\"d\":{\"action\":\"DEL_PASS\",\"success\":\"%d\",\"seriNumber\":\"%s\",\"data\":{\"id\":%" PRIu32 ",\"name\":\"%s\",\"type\":\"password\"}}}",
	        success ? 1 : 0, seriNumber, key_id, name_str);
	
	// Topic: d/MCTC3001/p/UP/1/lock_control/smarthiz
	sprintf(pubTopicName, "d/%s/p/UP/1/lock_control/smarthiz", g_product_Id);
	
	if (esp_mqtt_client_publish(g_mqttClientOxii, pubTopicName, pData, strlen(pData), 0, 0) == -1)
	{
		log_error("Failed to publish lock control del pass");
		return;
	}
	log_info(" [Lock Control] Publish Topic: %s", pubTopicName);
	log_info(" [Lock Control] Publish Data: %s", pData);
}

void MQTT_PublishLockOpenLogs(const char* seriNumber, uint8_t battery, uint64_t timestamp, 
                               const char* unlock_logs_json)
{
	if(!g_mqttHaveNewCertificate)
	{
		return;
	}
	if (!g_isMqttConnected)
	{
		return;
	}
	
	// Key type definitions
	#define KEY_TYPE_PASSWORD            1
	#define KEY_TYPE_CARD                2
	#define KEY_TYPE_FINGERPRINT         3
	#define KEY_TYPE_OFFLINE_PASSWORD    4
	#define KEY_TYPE_BLUETOOTH           5
	
	// Parse unlock_logs_json to categorize by keyType
	// unlock_logs_json is already a JSON array: [{"logId":X,"timestamp":X,"keyType":X,"keyId":X,"keyTypeName":"..."},...]
	
	// Use cJSON to parse and categorize logs
	cJSON *logs_array = cJSON_Parse(unlock_logs_json);
	if (logs_array == NULL || !cJSON_IsArray(logs_array)) {
		log_error("Failed to parse unlock logs JSON");
		return;
	}
	
	// Create categorized arrays
	cJSON *unlock_logs_by_password = cJSON_CreateArray();
	cJSON *unlock_logs_by_card = cJSON_CreateArray();
	cJSON *unlock_logs_by_ble = cJSON_CreateArray();
	cJSON *unlock_logs_by_fingerprint = cJSON_CreateArray();
	cJSON *unlock_logs_by_other = cJSON_CreateArray();
	
	// Categorize logs
	int array_size = cJSON_GetArraySize(logs_array);
	for (int i = 0; i < array_size; i++) {
		cJSON *log_item = cJSON_GetArrayItem(logs_array, i);
		if (log_item == NULL) continue;
		
		cJSON *key_type_item = cJSON_GetObjectItem(log_item, "keyType");
		if (key_type_item == NULL || !cJSON_IsNumber(key_type_item)) continue;
		
		int key_type = key_type_item->valueint;
		
		// Create a copy of the log item for the categorized array
		cJSON *log_copy = cJSON_Duplicate(log_item, 1);
		
		// Add "name" field for password logs (same as keyTypeName)
		if (key_type == KEY_TYPE_PASSWORD) {
			cJSON *key_type_name = cJSON_GetObjectItem(log_item, "keyTypeName");
			if (key_type_name != NULL && cJSON_IsString(key_type_name)) {
				cJSON_AddStringToObject(log_copy, "name", key_type_name->valuestring);
			}
		}
		
		// Categorize
		switch (key_type) {
			case KEY_TYPE_PASSWORD:
				cJSON_AddItemToArray(unlock_logs_by_password, log_copy);
				break;
			case KEY_TYPE_CARD:
				cJSON_AddItemToArray(unlock_logs_by_card, log_copy);
				break;
			case KEY_TYPE_FINGERPRINT:
				cJSON_AddItemToArray(unlock_logs_by_fingerprint, log_copy);
				break;
			case KEY_TYPE_BLUETOOTH:
				cJSON_AddItemToArray(unlock_logs_by_ble, log_copy);
				break;
			default:
				cJSON_AddItemToArray(unlock_logs_by_other, log_copy);
				break;
		}
	}
	
	// Build final JSON with new format: {"d": {"seriNumber":"...", "data":{...}}}
	cJSON *root = cJSON_CreateObject();
	cJSON *d_object = cJSON_CreateObject();
	cJSON *data_object = cJSON_CreateObject();
	
	// Add seriNumber to d object
	cJSON_AddStringToObject(d_object, "seriNumber", seriNumber);
	
	// Add all data fields to data object
	cJSON_AddStringToObject(data_object, "command", "lock");
	cJSON_AddStringToObject(data_object, "commandType", "control");
	cJSON_AddStringToObject(data_object, "info", seriNumber);
	cJSON_AddNumberToObject(data_object, "timestamp", timestamp);
	cJSON_AddNumberToObject(data_object, "battery", battery);
	cJSON_AddItemToObject(data_object, "unlockLogs", cJSON_Duplicate(logs_array, 1));
	cJSON_AddItemToObject(data_object, "unlockLogsByPassword", unlock_logs_by_password);
	cJSON_AddItemToObject(data_object, "unlockLogsByCard", unlock_logs_by_card);
	cJSON_AddItemToObject(data_object, "unlockLogsByBLE", unlock_logs_by_ble);
	cJSON_AddItemToObject(data_object, "unlockLogsByFingerprint", unlock_logs_by_fingerprint);
	cJSON_AddItemToObject(data_object, "unlockLogsByOther", unlock_logs_by_other);
	cJSON_AddItemToObject(data_object, "alarms", cJSON_CreateArray());
	
	// Add data object to d object
	cJSON_AddItemToObject(d_object, "data", data_object);
	
	// Add d object to root
	cJSON_AddItemToObject(root, "d", d_object);
	
	// Convert to string
	char *json_string = cJSON_Print(root);
	if (json_string == NULL) {
		log_error("Failed to create JSON string for open logs");
		cJSON_Delete(root);
		cJSON_Delete(logs_array);
		return;
	}
	
	// Publish to lock_control_histories topic
	char pubTopicName[100] = {0};
	sprintf(pubTopicName, "d/%s/p/UP/1/lock_control_histories/smarthiz", g_product_Id);
	
	if (esp_mqtt_client_publish(g_mqttClientOxii, pubTopicName, json_string, strlen(json_string), 0, 0) == -1)
	{
		log_error("Failed to publish lock open logs");
		free(json_string);
		cJSON_Delete(root);
		cJSON_Delete(logs_array);
		return;
	}
	
	log_info(" [Lock Open Logs] Publish Topic: %s", pubTopicName);
	log_info(" [Lock Open Logs] Publish Data: %s", json_string);
	
	// Cleanup
	free(json_string);
	cJSON_Delete(root);
	cJSON_Delete(logs_array);
}

void MQTT_PublishLockAlarms(const char* seriNumber, uint8_t battery, uint64_t timestamp, 
                            const char* alarms_json)
{
	if(!g_mqttHaveNewCertificate)
	{
		return;
	}
	if (!g_isMqttConnected)
	{
		return;
	}
	
	// Parse alarms_json to build final JSON
	// alarms_json is already a JSON array: [{"alarmId":X,"alarmType":X,"keyId":X,"keyType":X,"timestamp":X},...]
	
	// Use cJSON to parse alarms
	cJSON *alarms_array = cJSON_Parse(alarms_json);
	if (alarms_array == NULL || !cJSON_IsArray(alarms_array)) {
		log_error("Failed to parse alarms JSON");
		return;
	}
	
	// Build final JSON (similar to open logs format)
	cJSON *root = cJSON_CreateObject();
	cJSON_AddStringToObject(root, "command", "lock");
	cJSON_AddStringToObject(root, "commandType", "control");
	cJSON_AddStringToObject(root, "info", "MCTTEST003");
	cJSON_AddNumberToObject(root, "timestamp", timestamp);
	cJSON_AddNumberToObject(root, "battery", battery);
	cJSON_AddItemToObject(root, "alarms", cJSON_Duplicate(alarms_array, 1));
	
	// Convert to string
	char *json_string = cJSON_Print(root);
	if (json_string == NULL) {
		log_error("Failed to create JSON string for alarms");
		cJSON_Delete(root);
		cJSON_Delete(alarms_array);
		return;
	}
	
	// Publish
	char pubTopicName[100] = {0};
	sprintf(pubTopicName, "d/%s/p/UP/1/lock_status/smarthiz", g_product_Id);
	
	if (esp_mqtt_client_publish(g_mqttClientOxii, pubTopicName, json_string, strlen(json_string), 0, 0) == -1)
	{
		log_error("Failed to publish lock alarms");
		free(json_string);
		cJSON_Delete(root);
		cJSON_Delete(alarms_array);
		return;
	}
	
	log_info(" [Lock Alarms] Publish Topic: %s", pubTopicName);
	log_info(" [Lock Alarms] Publish Data: %s", json_string);
	
	// Cleanup
	free(json_string);
	cJSON_Delete(root);
	cJSON_Delete(alarms_array);
}

// IR feature removed
void MQTT_PublishDataIR(char* data, char* property)
{
	// IR feature removed - function stub
	// char* pData = (char*)malloc(strlen(data) + 20);
    // char pubTopicName[100] = {0};
	// sprintf(pData, "{\"d\":\"%s\"}",data);

    // pubTopicFromProductId(g_product_Id,"UP","1",property,pubTopicName); 
    // MQTT_PublishToDeviceTopic(pubTopicName,pData); 
	// free(pData);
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

void MQTT_PublishDataCommon(char* data, char* property)
{
	char pData[MAX_LEN_MSG] = "[]";
    char pubTopicName[100] = {0};
    sprintf((char*)pData,"{\"d\":%s}",data);

	// Check if property is control or config, use dedicated topic
	if (strcmp(property, PROPERTY_CODE_CONTROL) == 0) {
		MQTT_PublishToControlTopic(g_product_Id, pData);
		return;
	}
	else if (strcmp(property, PROPERTY_CODE_CONFIG) == 0) {
		MQTT_PublishToConfigTopic(g_product_Id, pData);
		return;
	}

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
	log_info("");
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
	log_info("");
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
	if(esp_mqtt_client_publish(g_mqttClientOxii, pTopic, pData, strlen(pData), 0, 0) == -1)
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
	if(esp_mqtt_client_publish(g_mqttClientOxii, pTopic, pData, strlen(pData), 0, 0) == -1)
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
				esp_mqtt_client_disconnect(g_mqttClientOxii); //-> mqtt ->force to state timeout then auto reconnect
				log_info("update config mqtt...");
				strcpy(certKeyMqtt.cert, (const char*)pMqttCertKey->cert);
				strcpy(certKeyMqtt.key, (const char*)pMqttCertKey->key);
				log_info("start reconnect mqtt..."); //should call reconnect (force reconnect)  from disconnect
				esp_mqtt_client_reconnect(g_mqttClientOxii);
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
    xTaskCreatePinnedToCore(taskCheckFileCertificate, "taskFileCertificate", 4*1024, NULL, 5, NULL, CPU_CORE_0);
}

/*******************************************************************************
 * Control and Config Topic Publish Functions
 ******************************************************************************/
int MQTT_PublishToControlTopic(char* product_Id, char* pubData)
{
	if (!g_mqttHaveNewCertificate)
	{
		return 0;
	}
	if (!g_isMqttConnected)
	{
		return -1;
	}
	
	char pubTopicName[100] = "";
	sprintf(pubTopicName, "d/%s/p/control", product_Id);
	
	if (esp_mqtt_client_publish(g_mqttClientOxii, pubTopicName, pubData, strlen(pubData), 0, 0) == -1)
	{
		return -1;
	}
	log_info(" [Control] Publish Topic: %s", pubTopicName);
	log_info(" [Control] Publish Data: %s", pubData);
	return 0;
}

int MQTT_PublishToConfigTopic(char* product_Id, char* pubData)
{
	if (!g_mqttHaveNewCertificate)
	{
		return 0;
	}
	if (!g_isMqttConnected)
	{
		return -1;
	}
	
	char pubTopicName[100] = "";
	sprintf(pubTopicName, "d/%s/p/config", product_Id);
	
	if (esp_mqtt_client_publish(g_mqttClientOxii, pubTopicName, pubData, strlen(pubData), 0, 0) == -1)
	{
		return -1;
	}
	log_info(" [Config] Publish Topic: %s", pubTopicName);
	log_info(" [Config] Publish Data: %s", pubData);
	return 0;
}

/***********************************************/