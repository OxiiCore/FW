#include "Global.h"
#include "cJSON.h"
#include "MKP_W_Protocol.h"
#include "IRrecord.h"
#include "base64.h"
#include "MqttHandler.h"
#include "IRSender.h"
#include "remoteControl.h"
#include "timeCheck.h"
#include "FlashHandle.h"
#include "irRemoteLib.h"
#include "nvs_flash.h"
#include "nvs.h"

#define TAG "remoteControl"

bool isLearningIr = false;
uint8_t isIrIdSetting = false;
extern bool isIrTestFactory;
bool isIrTestFactory_Tx = false;
unsigned char* isIrTestDataBuffer;
dataIrLocalCommon dataIrLocalCommon_Store[MAX_IR_COMMON];
dataIrLocalPrivate dataIrLocalPrivate_Store[MAX_IR_PRIVATE];
char *data;

void remoteControl_irProcessDataSaveLocal(char* irData)
{
    struct {char irDataTemp[40];} irDataTemp_List[40];
    char protocol[30];
    char *ptr_tok = NULL, *ptr_Data = NULL;
    uint8_t bits = 0, repeat = 0;
    uint16_t i = 0, j = 0, k = 0;

    cJSON *msgIrLocal = cJSON_Parse(irData);
	if (msgIrLocal == NULL)
	{
		ESP_LOGI(TAG,"CJSON_Parse unsuccess!");
		return;
	}

    if(cJSON_HasObjectItem(msgIrLocal,"d"))
    {
        cJSON* itemIr = cJSON_GetObjectItem(msgIrLocal,"d");
        if(cJSON_HasObjectItem(itemIr, PROPERTY_PROTOCOL))
		{
            strcpy(protocol, cJSON_GetObjectItem(itemIr, PROPERTY_PROTOCOL)->valuestring);
        }
        if(cJSON_HasObjectItem(itemIr, PROPERTY_BITS))
		{
            bits = cJSON_GetObjectItem(itemIr, PROPERTY_BITS)->valueint;
        }
        if(cJSON_HasObjectItem(itemIr, PROPERTY_DATA))
		{
            data = (char*) malloc(strlen(cJSON_GetObjectItem(itemIr, PROPERTY_DATA)->valuestring) + 1);
            strcpy(data, cJSON_GetObjectItem(itemIr, PROPERTY_DATA)->valuestring);
            ESP_LOGI(TAG,"data: %s", data);
        }
        if(cJSON_HasObjectItem(itemIr, PROPERTY_REPEAT))
		{
            repeat = cJSON_GetObjectItem(itemIr, PROPERTY_REPEAT)->valueint;
        }
        if(cJSON_HasObjectItem(itemIr, PROPERTY_STATE))
		{
            if ((cJSON_GetObjectItem(itemIr, PROPERTY_STATE)->valueint) == 0) 
            {
                remoteControl_eraseDataIrLocal();
                MQTT_PublishIrSaveLocal(1, ERASE_SUCCESS);
                goto endProcess;
            }
        }
    }

    for (i = 0; i < MAX_IR_COMMON; i++){
        if (dataIrLocalCommon_Store[i].MapID_Local == 0){
            strcpy(dataIrLocalCommon_Store[i].Protocol_Local, protocol);
            dataIrLocalCommon_Store[i].Bit_Local = bits;
            dataIrLocalCommon_Store[i].Repeat_Local = repeat;
            dataIrLocalCommon_Store[i].MapID_Local = i + 1;
            ESP_LOGI(TAG,"protocol: %s,bits: %d,repeat: %d,mapID: %d", dataIrLocalCommon_Store[i].Protocol_Local, 
                                                                        dataIrLocalCommon_Store[i].Bit_Local, 
                                                                        dataIrLocalCommon_Store[i].Repeat_Local, 
                                                                        dataIrLocalCommon_Store[i].MapID_Local);

            if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IRDATA_COMMON, KEY_IRDATA, &dataIrLocalCommon_Store, sizeof(dataIrLocalCommon_Store))){
                ESP_LOGI(TAG,"Set IR local common success");
            }
            else {
                ESP_LOGE(TAG,"Set IR local common fail");
                MQTT_PublishIrSaveLocal(1, SAVE_FAIL);
                goto endProcess;
            }

            ptr_tok = strtok(data,",");
            while (ptr_tok != NULL)
            {
                strcpy(irDataTemp_List[j].irDataTemp, ptr_tok);
                ESP_LOGI(TAG,"%d.command[%d]: %s\n", i, j, irDataTemp_List[j].irDataTemp);
                ptr_tok = strtok(NULL,",");
                j++;
                if (j == MAX_IR_COMMAND) break;
            }
            for (k = 0; k < j; k++)
            {
                ptr_Data = strtok(irDataTemp_List[k].irDataTemp, "/");
                dataIrLocalPrivate_Store[i*MAX_IR_COMMAND + k].Data_Local = strtoull(ptr_Data, NULL, 0);
                // ESP_LOGI(TAG,"%d.data[%d]: %llx\n", i, i*MAX_IR_COMMAND + k, dataIrLocalPrivate_Store[i*MAX_IR_COMMAND + k].Data_Local);
                ptr_Data = strtok(NULL,"/");
                if (ptr_Data == NULL) 
                {
                    ESP_LOGE(TAG,"Data IR invalid");
                    strcpy(dataIrLocalCommon_Store[i].Protocol_Local, "");
                    dataIrLocalCommon_Store[i].Bit_Local = 0;
                    dataIrLocalCommon_Store[i].Repeat_Local = 0;
                    dataIrLocalCommon_Store[i].MapID_Local = 0;
                    MQTT_PublishIrSaveLocal(1, DATA_INVALID);
                    goto endProcess;
                }
                strcpy(dataIrLocalPrivate_Store[i*MAX_IR_COMMAND + k].Key_dataLocal, ptr_Data);
                // ESP_LOGI(TAG,"%d.key[%d]: %s\n", i, i*MAX_IR_COMMAND + k, dataIrLocalPrivate_Store[i*MAX_IR_COMMAND + k].Key_dataLocal);
            }

            if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IRDATA_PRIVATE, KEY_IRDATA, &dataIrLocalPrivate_Store, sizeof(dataIrLocalPrivate_Store))){
                ESP_LOGI(TAG,"Set IR local private success");
            }
            else {
                ESP_LOGE(TAG,"Set IR local private fail");
                MQTT_PublishIrSaveLocal(1, SAVE_FAIL);
                goto endProcess;
            }
            MQTT_PublishIrSaveLocal(1, SAVE_SUCCESS);
           goto endProcess;
        }
    }
    MQTT_PublishIrSaveLocal(1, FULL_MEMORY);
    ESP_LOGW(TAG,"Full memory data");

endProcess:
    free(data);
    cJSON_Delete(msgIrLocal);
    
}

void remoteControl_eraseDataIrLocal()
{
    nvs_flash_erase_partition(PARTITION_IRDATA);
    printf("Erase data IR success\n");
    vTaskDelay(100/ portTICK_RATE_MS);
    nvs_flash_init_partition(PARTITION_IRDATA);
    for (int cnt1 = 0; cnt1 < MAX_IR_COMMON; cnt1++)
    {
        strcpy(dataIrLocalCommon_Store[cnt1].Protocol_Local, "");
        dataIrLocalCommon_Store[cnt1].Bit_Local = 0;
        dataIrLocalCommon_Store[cnt1].Repeat_Local = 0;
        dataIrLocalCommon_Store[cnt1].MapID_Local = 0;
    }
    for (int cnt2 = 0; cnt2 < MAX_IR_PRIVATE; cnt2++)
    {
        dataIrLocalPrivate_Store[cnt2].Data_Local = 0;
        strcpy(dataIrLocalPrivate_Store[cnt2].Key_dataLocal, "");
    }
}

void remoteControl_learnRequest(uint8_t isEnable)
{
    if(isEnable == 1)  //request learn
    {
        isLearningIr = true;
        MQTT_PublishDataCommon( "1",PROPERTY_RC_LEARN);
    }
    else if(isEnable == 0)
    {
        isLearningIr = false;
        MQTT_PublishDataCommon( "0",PROPERTY_RC_LEARN); //update sau
    }
}
void remoteControl_idSettingLearnRequest(uint8_t id)  //neu la 0 thi la thoat
{
    if(id != 0)  //request learn
    {
        isIrIdSetting = id;
        char buf[20];
        sprintf(buf,"%d",id);
        MQTT_PublishDataCommon( buf,PRO_CODE_F_IR_ID_SETTING);
    }
    else if(id == 0)
    {
        isIrIdSetting = 0;
        MQTT_PublishDataCommon( "0",PRO_CODE_F_IR_ID_SETTING); 
    }
}
void remoteControl_updateMode(bool isLearn)
{
    if(isLearn) {
        MQTT_PublishDataCommon( "1",PROPERTY_RC_LEARN);
    }
    else{
        MQTT_PublishDataCommon( "0",PROPERTY_RC_LEARN);
    }
}

bool irSending = false;
int nonacRemoteCtrl_controlNonAc(char* base64Code)
{
    size_t lenght = 0;
    unsigned char* pulDecoded = base64_decode((const unsigned char*)base64Code, (size_t)strlen((char*)base64Code),(size_t*)&lenght);
    if(pulDecoded == NULL) return -1;
    printf("lenbyte %d\n",lenght);
    *((uint16_t*)(pulDecoded+lenght-2)) = SPACE_END_US;
    
    // for(uint16_t i = 0; i < lenght; i +=2 )
    // {
    //     printf("%d, ",*((uint16_t*)(pulDecoded + i)));
    // }

    IRSender_sendRaw((uint16_t*)pulDecoded, lenght/2, 38*1000);
    free(pulDecoded);
    return 0;
}


void remoteControl_learnReturnCode(uint16_t* buf, uint16_t len)
{
    unsigned char * pulEncoded = base64_encode((const unsigned char*)buf,(size_t)sizeof(uint16_t)*len,(size_t*)NULL);
    printf("lenPul(2byte): %d, encoded: %s, lenStr: %d\n",len, pulEncoded, strlen((char*)pulEncoded));

    MQTT_PublishDataIR((char*)pulEncoded, PROPERTY_RC_LEARN_RETURN);
    //verify
    // size_t lenght = 0;
    // unsigned char* pulDecoded = base64_decode((const unsigned char*)pulEncoded, (size_t)strlen((char*)pulEncoded),(size_t*)&lenght);
    // printf("lenbyte %d\n",lenght);
    // for(uint16_t i = 0; i < lenght; i +=2 )
    // {
    //     printf("%d, ",*((uint16_t*)(pulDecoded + i)));
    // }
    // free(pulDecoded);
    free(pulEncoded);
}

void remoteControl_testRc(char* data)
{
    //ma xung format base64
    nonacRemoteCtrl_controlNonAc(data);
    MQTT_PublishDataCommon( "1",PROPERTY_RC_TEST);
}

void remoteControl_IrTestFactory(void* arg)
{
    if(isIrTestFactory_Tx)
    {
        vTaskDelay(3000/ portTICK_RATE_MS);
        nonacRemoteCtrl_controlNonAc((char*)isIrTestDataBuffer);
        isIrTestFactory_Tx = false;
        free(isIrTestDataBuffer);
    }
    if (!isIrTestFactory) timerIrTestFactoryStop();
}

void remoteControl_testFactory(uint16_t* buf, uint16_t len)
{
    isIrTestDataBuffer = base64_encode((const unsigned char*)buf,(size_t)sizeof(uint16_t)*len,(size_t*)NULL);
    ESP_LOGI(TAG,"lenPul(2byte): %d, encoded: %s, lenStr: %d\n",len, isIrTestDataBuffer, strlen((char*)isIrTestDataBuffer));
    isIrTestFactory_Tx = true;
}
