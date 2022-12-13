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
dataIrNonAcLocalCommon dataIrNonAcLocalCommon_Store[MAX_IR_NON_AC_COMMON];
dataIrNonAcLocalPrivate dataIrNonAcLocalPrivate_Store[MAX_IR_NON_AC_PRIVATE];
dataIrAcLocal dataIrAcLocal_Store[MAX_IR_AC];
char *data;

void remoteControl_reportAllSettingIrLocal()
{
    char dataIrSetting[800] = "", data_settingAC[400] = "", data_settingNonAc[350] = "";
    uint8_t count_protocol = 0, count_vendor = 0;

    char data_save_protocol[300] = "", buf_data_protocol[30] = "";
    for (uint8_t cnt_p = 0; cnt_p < MAX_IR_NON_AC_COMMON; cnt_p++){
        if (dataIrNonAcLocalCommon_Store[cnt_p].MapID_Local != 0){
            count_protocol++;
            if (dataIrNonAcLocalCommon_Store[cnt_p].Model_Protocol != NULL) {
                sprintf(buf_data_protocol, "\"%s\",", dataIrNonAcLocalCommon_Store[cnt_p].Model_Protocol);
                strcat(data_save_protocol, buf_data_protocol);
            }
        }
    }
    if (count_protocol == 0) strcpy(data_settingNonAc, "\"totalNonAc\":0,\"irNonAc\":[]");
    else {
        data_save_protocol[strlen(data_save_protocol) - 1] = '\0'; //remove ','
        sprintf(data_settingNonAc, "\"totalNonAc\":%d,\"irNonAc\":[%s]", count_protocol, data_save_protocol);
    }

    char data_save_vendor[350] = "", buf_data_vendor[35] = "";
    for (uint8_t cnt_v = 0; cnt_v < MAX_IR_AC; cnt_v++){
        if (dataIrAcLocal_Store[cnt_v].mapIdIrAcLocal != 0){
            count_vendor++;
            if (dataIrAcLocal_Store[cnt_v].nameIrAcLocal != NULL) {
                sprintf(buf_data_vendor, "\"%s\",", dataIrAcLocal_Store[cnt_v].nameIrAcLocal);
                strcat(data_save_vendor, buf_data_vendor);
            }
        }
    }
    if (count_vendor == 0) strcpy(data_settingAC, "\"totalAc\":0,\"irAc\":[]");
    else {
        data_save_vendor[strlen(data_save_vendor) - 1] = '\0'; //remove ','
        sprintf(data_settingAC, "\"totalAc\":%d,\"irAc\":[%s]", count_vendor, data_save_vendor);
    }

    sprintf(dataIrSetting, "{\"saveIr\":[{%s},{%s}]}", data_settingNonAc, data_settingAC);
    MQTT_PublishAllIrLocalSetting(dataIrSetting);
}

void remoteControl_processIrAcSaveLocal(char* irData)
{
    char vendor[30];
    uint8_t state = 1;
    uint8_t i = 0, j = 0;

    cJSON *msgIrLocal = cJSON_Parse(irData);
	if (msgIrLocal == NULL)
	{
		ESP_LOGI(TAG,"CJSON_Parse unsuccess!");
		return;
	}

    if(cJSON_HasObjectItem(msgIrLocal,"d"))
    {
        cJSON* itemIr = cJSON_GetObjectItem(msgIrLocal,"d");
        if(cJSON_HasObjectItem(itemIr, PROPERTY_VENDOR))
		{
            strcpy(vendor, cJSON_GetObjectItem(itemIr, PROPERTY_VENDOR)->valuestring);
        }
        if(cJSON_HasObjectItem(itemIr, PROPERTY_STATE))
		{
            state = cJSON_GetObjectItem(itemIr, PROPERTY_STATE)->valueint;
        }

        if (vendor == NULL){
            ESP_LOGE(TAG,"Data IR AC invalid");
            MQTT_PublishIrAcSaveLocal(vendor, DATA_INVALID);
            goto endProcess;
        }
        else {
            for (i = 0; i < MAX_IR_AC; i++){
                if (strcmp(dataIrAcLocal_Store[i].nameIrAcLocal, vendor) == 0 && (state == 1)) {
                    ESP_LOGW(TAG,"Data IR AC duplicate");
                    MQTT_PublishIrAcSaveLocal(vendor, DATA_DUPLICATE);
                    goto endProcess;
                }
            }
        }
        if (state == 0) 
        {
            if (strcmp(vendor, PROPERTY_DELETE_ALL) == 0){
                if (remoteControl_deleteAllDataIrAcLocal()){
                    MQTT_PublishIrAcSaveLocal(vendor, DELETE_SUCCESS);
                }
                else {
                    MQTT_PublishIrAcSaveLocal(vendor, DELETE_FAIL);
                }
            }
            else {
                if (remoteControl_deleteDataIrAcLocal(vendor)){
                    MQTT_PublishIrAcSaveLocal(vendor, DELETE_SUCCESS);
                }
                else {
                    MQTT_PublishIrAcSaveLocal(vendor, DELETE_FAIL);
                }
            }
            goto endProcess;
        }
    }

    for (j = 0; j < MAX_IR_AC; j++){
        if (dataIrAcLocal_Store[j].mapIdIrAcLocal == 0){
            strcpy(dataIrAcLocal_Store[j].nameIrAcLocal, vendor);
            dataIrAcLocal_Store[j].mapIdIrAcLocal = j + 1;
            ESP_LOGI(TAG,"vendor: %s,mapID: %d", dataIrAcLocal_Store[j].nameIrAcLocal, dataIrAcLocal_Store[j].mapIdIrAcLocal);
            if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_AC_DATA, KEY_IR_DATA, &dataIrAcLocal_Store, sizeof(dataIrAcLocal_Store))){
                ESP_LOGI(TAG,"Set IR AC local success");
                MQTT_PublishIrAcSaveLocal(vendor, SAVE_SUCCESS);
                goto endProcess;
            }
            else {
                ESP_LOGE(TAG,"Set IR AC local fail");
                MQTT_PublishIrAcSaveLocal(vendor, SAVE_FAIL);
                goto endProcess;
            }
        }
    }
    ESP_LOGW(TAG,"IR AC full memory");
    MQTT_PublishIrAcSaveLocal(vendor, FULL_MEMORY);

endProcess:
    remoteControl_reportAllSettingIrLocal();
    cJSON_Delete(msgIrLocal);
}

void remoteControl_processIrNonAcSaveLocal(char* irData)
{
    struct {char irDataTemp[40];} irDataTemp_List[40];
    char protocol[25], model[25];
    char *ptr_tok = NULL, *ptr_Data = NULL;
    uint8_t bits = 0, repeat = 0, state = 1;
    uint8_t i = 0, j = 0;
    uint16_t k = 0, t = 0;

    cJSON *msgIrLocal = cJSON_Parse(irData);
	if (msgIrLocal == NULL)
	{
		ESP_LOGI(TAG,"CJSON_Parse unsuccess!");
		return;
	}

    if(cJSON_HasObjectItem(msgIrLocal,"d"))
    {
        cJSON* itemIr = cJSON_GetObjectItem(msgIrLocal,"d");
        if(cJSON_HasObjectItem(itemIr, PROPERTY_MODEL))
		{
            strcpy(model, cJSON_GetObjectItem(itemIr, PROPERTY_MODEL)->valuestring);
        }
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
            state = cJSON_GetObjectItem(itemIr, PROPERTY_STATE)->valueint;
        }

        if (model == NULL){
            ESP_LOGE(TAG,"Data IR non AC invalid");
            MQTT_PublishIrNonAcSaveLocal(model, DATA_INVALID);
            goto endProcess;
        }
        else {
            for (i = 0; i < MAX_IR_NON_AC_COMMON; i++){
                if (strcmp(dataIrNonAcLocalCommon_Store[i].Model_Protocol, model) == 0 && (state == 1)) {
                    ESP_LOGW(TAG,"Data IR non AC duplicate");
                    MQTT_PublishIrNonAcSaveLocal(model, DATA_DUPLICATE);
                    goto endProcess;
                }
            }
        }
        if (state == 0) 
        {
            if (strcmp(model, PROPERTY_DELETE_ALL) == 0){
                if (remoteControl_deleteAllDataIrNonAcLocal()){
                    MQTT_PublishIrNonAcSaveLocal(model, DELETE_SUCCESS);
                }
                else {
                    MQTT_PublishIrNonAcSaveLocal(model, DELETE_FAIL);
                }
            }
            else {
                if (remoteControl_deleteDataIrNonAcLocal(model)){
                    MQTT_PublishIrNonAcSaveLocal(model, DELETE_SUCCESS);
                }
                else {
                    MQTT_PublishIrNonAcSaveLocal(model, DELETE_FAIL);
                }
            }
            goto endProcess;
        }
    }

    for (j = 0; j < MAX_IR_NON_AC_COMMON; j++){
        if (dataIrNonAcLocalCommon_Store[j].MapID_Local == 0){
            strcpy(dataIrNonAcLocalCommon_Store[j].Model_Protocol, model);
            strcpy(dataIrNonAcLocalCommon_Store[j].Protocol_Local, protocol);
            dataIrNonAcLocalCommon_Store[j].Bit_Local = bits;
            dataIrNonAcLocalCommon_Store[j].Repeat_Local = repeat;
            dataIrNonAcLocalCommon_Store[j].MapID_Local = j + 1;
            ESP_LOGI(TAG,"model: %s,protocol: %s,bits: %d,repeat: %d,mapID: %d", dataIrNonAcLocalCommon_Store[j].Model_Protocol,
                                                                                dataIrNonAcLocalCommon_Store[j].Protocol_Local, 
                                                                                dataIrNonAcLocalCommon_Store[j].Bit_Local, 
                                                                                dataIrNonAcLocalCommon_Store[j].Repeat_Local, 
                                                                                dataIrNonAcLocalCommon_Store[j].MapID_Local);

            if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_NON_AC_COMMON, KEY_IR_DATA, &dataIrNonAcLocalCommon_Store, sizeof(dataIrNonAcLocalCommon_Store))){
                ESP_LOGI(TAG,"Set IR Non AC local common success");
            }
            else {
                ESP_LOGE(TAG,"SSet IR Non AC local common fail");
                MQTT_PublishIrNonAcSaveLocal(model, SAVE_FAIL);
                goto endProcess;
            }

            ptr_tok = strtok(data,",");
            while (ptr_tok != NULL)
            {
                strcpy(irDataTemp_List[k].irDataTemp, ptr_tok);
                ESP_LOGI(TAG,"%d.command[%d]: %s\n", j, k, irDataTemp_List[k].irDataTemp);
                ptr_tok = strtok(NULL,",");
                k++;
                if (k == MAX_IR_NON_AC_COMMAND) break;
            }
            for (t = 0; t < k; t++)
            {
                ptr_Data = strtok(irDataTemp_List[t].irDataTemp, "/");
                dataIrNonAcLocalPrivate_Store[j*MAX_IR_NON_AC_COMMAND + t].Data_Local = strtoull(ptr_Data, NULL, 0);
                // ESP_LOGI(TAG,"%d.data[%d]: 0x%llx\n", j, j*MAX_IR_NON_AC_COMMAND + t, dataIrNonAcLocalPrivate_Store[j*MAX_IR_NON_AC_COMMAND + t].Data_Local);
                ptr_Data = strtok(NULL,"/");
                if (ptr_Data == NULL) 
                {
                    ESP_LOGE(TAG,"Data IR Non AC invalid");
                    strcpy(dataIrNonAcLocalCommon_Store[j].Model_Protocol, "");
                    strcpy(dataIrNonAcLocalCommon_Store[j].Protocol_Local, "");
                    dataIrNonAcLocalCommon_Store[j].Bit_Local = 0;
                    dataIrNonAcLocalCommon_Store[j].Repeat_Local = 0;
                    dataIrNonAcLocalCommon_Store[j].MapID_Local = 0;
                    MQTT_PublishIrNonAcSaveLocal(model, DATA_INVALID);
                    goto endProcess;
                }
                strcpy(dataIrNonAcLocalPrivate_Store[j*MAX_IR_NON_AC_COMMAND + t].Key_dataLocal, ptr_Data);
                // ESP_LOGI(TAG,"%d.key[%d]: %s\n", j, j*MAX_IR_NON_AC_COMMAND + t, dataIrNonAcLocalPrivate_Store[j*MAX_IR_NON_AC_COMMAND + t].Key_dataLocal);
            }

            if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_NON_AC_PRIVATE, KEY_IR_DATA, &dataIrNonAcLocalPrivate_Store, sizeof(dataIrNonAcLocalPrivate_Store))){
                ESP_LOGI(TAG,"Set IR Non AC local private success");
            }
            else {
                ESP_LOGE(TAG,"Set IR Non AC local private fail");
                MQTT_PublishIrNonAcSaveLocal(model, SAVE_FAIL);
                goto endProcess;
            }
            MQTT_PublishIrNonAcSaveLocal(model, SAVE_SUCCESS);
           goto endProcess;
        }
    }
    MQTT_PublishIrNonAcSaveLocal(model, FULL_MEMORY);
    ESP_LOGW(TAG,"IR Non AC full memory");

endProcess:
    remoteControl_reportAllSettingIrLocal();
    free(data);
    cJSON_Delete(msgIrLocal);
    
}

bool remoteControl_deleteAllDataIrAcLocal()
{
    for (uint8_t cnt1 = 0; cnt1 < MAX_IR_AC; cnt1++)
    {
        strcpy(dataIrAcLocal_Store[cnt1].nameIrAcLocal, "");
        dataIrAcLocal_Store[cnt1].mapIdIrAcLocal = 0;
    }
    if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_AC_DATA, KEY_IR_DATA, &dataIrAcLocal_Store, sizeof(dataIrAcLocal_Store))){
        ESP_LOGW(TAG,"Delete all data IR AC success");
        return true;
    }
    else {
        ESP_LOGE(TAG,"Delete all data IR AC fail");
        return false;
    }
}

bool remoteControl_deleteDataIrAcLocal(char *vendor)
{
    for (uint8_t cnt1 = 0; cnt1 < MAX_IR_AC; cnt1++)
    {
        if (strcmp(vendor, dataIrAcLocal_Store[cnt1].nameIrAcLocal) == 0) {
            strcpy(dataIrAcLocal_Store[cnt1].nameIrAcLocal, "");
            dataIrAcLocal_Store[cnt1].mapIdIrAcLocal = 0;
            if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_AC_DATA, KEY_IR_DATA, &dataIrAcLocal_Store, sizeof(dataIrAcLocal_Store))){
                ESP_LOGW(TAG,"Delete data IR AC success");
                return true;
            }
            else {
                ESP_LOGE(TAG,"Delete data IR AC fail");
                return false;
            }
        }
    }
    ESP_LOGE(TAG,"Delete data IR AC fail");
    return false;
}

bool remoteControl_deleteAllDataIrNonAcLocal()
{
    bool temp1, temp2;
    for (uint8_t cnt1 = 0; cnt1 < MAX_IR_NON_AC_COMMON; cnt1++)
    {
        strcpy(dataIrNonAcLocalCommon_Store[cnt1].Model_Protocol, "");
        strcpy(dataIrNonAcLocalCommon_Store[cnt1].Protocol_Local, "");
        dataIrNonAcLocalCommon_Store[cnt1].Bit_Local = 0;
        dataIrNonAcLocalCommon_Store[cnt1].Repeat_Local = 0;
        dataIrNonAcLocalCommon_Store[cnt1].MapID_Local = 0;
    }
    for (uint16_t cnt2 = 0; cnt2 < MAX_IR_NON_AC_PRIVATE; cnt2++)
    {
        strcpy(dataIrNonAcLocalPrivate_Store[cnt2].Key_dataLocal, "");
        dataIrNonAcLocalPrivate_Store[cnt2].Data_Local = 0;
    }

    temp1 = FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_NON_AC_COMMON, KEY_IR_DATA, &dataIrNonAcLocalCommon_Store, sizeof(dataIrNonAcLocalCommon_Store));
    temp2 = FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_NON_AC_PRIVATE, KEY_IR_DATA, &dataIrNonAcLocalPrivate_Store, sizeof(dataIrNonAcLocalPrivate_Store));

    if (temp1 && temp2){
        ESP_LOGW(TAG,"Delete data IR Non AC success");
        return true;
    }
    else {
        ESP_LOGE(TAG,"Delete data IR Non AC fail");
        return false;
    }
}

bool remoteControl_deleteDataIrNonAcLocal(char *model)
{
    bool temp1, temp2;
    for (uint8_t cnt1 = 0; cnt1 < MAX_IR_NON_AC_COMMON; cnt1++)
    {
        if (strcmp(model, dataIrNonAcLocalCommon_Store[cnt1].Model_Protocol) == 0){
            for (uint16_t cnt2 = cnt1*MAX_IR_NON_AC_COMMAND; cnt2 < cnt1*MAX_IR_NON_AC_COMMAND + MAX_IR_NON_AC_COMMAND; cnt2++)
            {
                strcpy(dataIrNonAcLocalPrivate_Store[cnt2].Key_dataLocal, "");
                dataIrNonAcLocalPrivate_Store[cnt2].Data_Local = 0;
            }
            strcpy(dataIrNonAcLocalCommon_Store[cnt1].Model_Protocol, "");
            strcpy(dataIrNonAcLocalCommon_Store[cnt1].Protocol_Local, "");
            dataIrNonAcLocalCommon_Store[cnt1].Bit_Local = 0;
            dataIrNonAcLocalCommon_Store[cnt1].Repeat_Local = 0;
            dataIrNonAcLocalCommon_Store[cnt1].MapID_Local = 0;

            temp1 = FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_NON_AC_COMMON, KEY_IR_DATA, &dataIrNonAcLocalCommon_Store, sizeof(dataIrNonAcLocalCommon_Store));
            temp2 = FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_NON_AC_PRIVATE, KEY_IR_DATA, &dataIrNonAcLocalPrivate_Store, sizeof(dataIrNonAcLocalPrivate_Store));

            if (temp1 && temp2){
                ESP_LOGW(TAG,"Delete data IR Non AC success");
                return true;
            }
            else {
                ESP_LOGE(TAG,"Delete data IR Non AC fail");
                return false;
            }
        }
    }
    ESP_LOGE(TAG,"Delete data IR Non AC fail");
    return false;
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
    if ((buf == NULL) && (len == 0))
    {
        MQTT_PublishDataIR("none", PROPERTY_RC_LEARN_RETURN);
        return;
    }
    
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
