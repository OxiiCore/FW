/**
 ******************************************************************************
 * @file    remoteControl.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Global.h"
#include "cJSON.h"
#include "MKP_W_Protocol.h"
#include "IRrecord.h"
#include "base64.h"
#include "MqttHandler.h"
#include "IRSender.h"
#include "remoteControl.h"
#include "timeCheck.h"
#include "FlashHandler.h"
#include "irRemoteLib.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "irDecode.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "remoteControl"

#ifndef DISABLE_LOG_ALL
#define REMOTE_CONTROL_LOG_INFO_ON
#endif

#ifdef REMOTE_CONTROL_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool irRecording;
extern bool isIrTestFactory;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool checkStateIrSendCmd = false;
bool irSending = false;
bool isLearningIr = false;
bool isIrTestFactory_Tx = false;
bool IR_oldDataLocal = false;
char *data = NULL;
unsigned char* isIrTestDataBuffer;
uint8_t isIrIdSetting = false;
dataIrNonAcLocalCommon dataIrNonAcLocalCommon_Store[MAX_IR_NON_AC_COMMON];
dataIrNonAcLocalPrivate dataIrNonAcLocalPrivate_Store[MAX_IR_NON_AC_PRIVATE];
dataIrAcLocal dataIrAcLocal_Store[MAX_IR_AC];

/*******************************************************************************
 * Process IR Local 
 ******************************************************************************/
void remoteControl_reportAllSettingIrLocal()
{
    char dataIrSetting[800] = "", data_settingAC[400] = "", data_settingNonAc[350] = "";
    uint8_t count_protocol = 0, count_vendor = 0;

    char data_save_protocol[300] = "", buf_data_protocol[30] = "";
    for (uint8_t cnt_p = 0; cnt_p < MAX_IR_NON_AC_COMMON; cnt_p++){
        if (dataIrNonAcLocalCommon_Store[cnt_p].MapID_Local != 0){
            count_protocol++;
            if (strlen(dataIrNonAcLocalCommon_Store[cnt_p].Model_Protocol) > 0) {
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
        if (dataIrAcLocal_Store[cnt_v].MapID_Local != 0){
            count_vendor++;
            if (strlen(dataIrAcLocal_Store[cnt_v].Model_Vendor) > 0) {
                sprintf(buf_data_vendor, "\"%s\",", dataIrAcLocal_Store[cnt_v].Model_Vendor);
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
    char vendor[30] = "", model[30] = "";
    uint8_t state = 1;
    uint8_t i = 0, j = 0;

    cJSON *msgIrLocal = cJSON_Parse(irData);
	if (msgIrLocal == NULL)
	{
		log_info("CJSON_Parse unsuccess!");
		return;
	}

    if(cJSON_HasObjectItem(msgIrLocal,"d"))
    {
        cJSON* itemIr = cJSON_GetObjectItem(msgIrLocal,"d");
        if(cJSON_HasObjectItem(itemIr, PROPERTY_MODEL))
		{
            strcpy(model, cJSON_GetObjectItem(itemIr, PROPERTY_MODEL)->valuestring);
        }
        if(cJSON_HasObjectItem(itemIr, PROPERTY_VENDOR))
		{
            strcpy(vendor, cJSON_GetObjectItem(itemIr, PROPERTY_VENDOR)->valuestring);
        }
        if(cJSON_HasObjectItem(itemIr, PROPERTY_STATE))
		{
            state = cJSON_GetObjectItem(itemIr, PROPERTY_STATE)->valueint;
        }

        printf("%s, %s, %d\n", model, vendor, state);
        
        if ((strlen(model) == 0) || (strlen(vendor) == 0)){
            log_error("Data IR AC invalid");
            MQTT_PublishIrAcSaveLocal(model, vendor, DATA_INVALID);
            goto endProcess;
        }
        if (state == 0) 
        {
            if (strcmp(model, PROPERTY_DELETE_ALL) == 0){
                log_error("Data IR AC invalid");
                MQTT_PublishIrAcSaveLocal(model, vendor, DATA_INVALID);
            }
            else {
                if (remoteControl_deleteDataIrAcLocal(model)){
                    MQTT_PublishIrAcSaveLocal(model, vendor, DELETE_SUCCESS);
                }
                else {
                    MQTT_PublishIrAcSaveLocal(model, vendor, DELETE_FAIL);
                }
            }
            goto endProcess;
        }
        else if (state == 1)
        {
            for (i = 0; i < MAX_IR_AC; i++){
                if (strcmp(dataIrAcLocal_Store[i].Model_Vendor, model) == 0) {
                    log_warning("Data IR AC duplicate");
                    MQTT_PublishIrAcSaveLocal(model, vendor, DATA_DUPLICATE);
                    goto endProcess;
                }
            }
        }
        else 
        {
            log_error("Data IR AC invalid");
            MQTT_PublishIrAcSaveLocal(model, vendor, DATA_INVALID);
            goto endProcess;
        }
    }

    for (j = 0; j < MAX_IR_AC; j++){
        if (dataIrAcLocal_Store[j].MapID_Local == 0){
            strcpy(dataIrAcLocal_Store[j].Model_Vendor, model);
            strcpy(dataIrAcLocal_Store[j].Vendor_Local, vendor);
            dataIrAcLocal_Store[j].MapID_Local = j + 1;
            log_info("model: %s,vendor: %s,mapID: %d", dataIrAcLocal_Store[j].Model_Vendor, dataIrAcLocal_Store[j].Vendor_Local, dataIrAcLocal_Store[j].MapID_Local);
            if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_AC_DATA, KEY_IR_DATA, &dataIrAcLocal_Store, sizeof(dataIrAcLocal_Store))){
                log_info("Set IR AC local success");
                MQTT_PublishIrAcSaveLocal(model, vendor, SAVE_SUCCESS);
                goto endProcess;
            }
            else {
                log_error("Set IR AC local fail");
                MQTT_PublishIrAcSaveLocal(model, vendor, SAVE_FAIL);
                goto endProcess;
            }
        }
    }
    log_warning("IR AC full memory");
    MQTT_PublishIrAcSaveLocal(model, vendor, FULL_MEMORY);

endProcess:
    remoteControl_reportAllSettingIrLocal();
    cJSON_Delete(msgIrLocal);
}

void remoteControl_processIrNonAcSaveLocal(char* irData)
{
    struct {char irDataTemp[40];} irDataTemp_List[40];
    char protocol[25] = "", model[25] = "";
    char *ptr_tok = NULL, *ptr_Data = NULL;
    uint8_t bits = 0, repeat = 0, state = 1;
    uint8_t i = 0, j = 0;
    uint16_t k = 0, t = 0;

    cJSON *msgIrLocal = cJSON_Parse(irData);
	if (msgIrLocal == NULL)
	{
		log_info("CJSON_Parse unsuccess!");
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
            if (strlen(cJSON_GetObjectItem(itemIr, PROPERTY_DATA)->valuestring) == 0) goto dataInvalid;
            data = (char*) malloc(strlen(cJSON_GetObjectItem(itemIr, PROPERTY_DATA)->valuestring) + 1);
            strcpy(data, cJSON_GetObjectItem(itemIr, PROPERTY_DATA)->valuestring);
        }
        else 
        {
            data = (char*) malloc(1);
            strcpy(data, "");
        }
        if(cJSON_HasObjectItem(itemIr, PROPERTY_REPEAT))
		{
            repeat = cJSON_GetObjectItem(itemIr, PROPERTY_REPEAT)->valueint;
        }
        if(cJSON_HasObjectItem(itemIr, PROPERTY_STATE))
		{
            state = cJSON_GetObjectItem(itemIr, PROPERTY_STATE)->valueint;
        }

        printf("%s, %s, %d, %s, %d, %d\n", model, protocol, bits, data, repeat, state);

        if ((strlen(model) == 0) || (strlen(protocol) == 0)){
        dataInvalid:
            log_error("Data IR non AC invalid");
            MQTT_PublishIrNonAcSaveLocal(model, protocol, DATA_INVALID);
            goto endProcess;
        }
        if (state == 0) 
        {
            if (strcmp(model, PROPERTY_DELETE_ALL) == 0){
                log_error("Data IR non AC invalid");
                MQTT_PublishIrNonAcSaveLocal(model, protocol, DATA_INVALID);
            }
            else {
                if (remoteControl_deleteDataIrNonAcLocal(model)){
                    MQTT_PublishIrNonAcSaveLocal(model, protocol, DELETE_SUCCESS);
                }
                else {
                    MQTT_PublishIrNonAcSaveLocal(model, protocol, DELETE_FAIL);
                }
            }
            goto endProcess;
        }
        else if (state == 1)
        {
            for (i = 0; i < MAX_IR_NON_AC_COMMON; i++){
                if (strcmp(dataIrNonAcLocalCommon_Store[i].Model_Protocol, model) == 0) {
                    log_warning("Data IR non AC duplicate");
                    MQTT_PublishIrNonAcSaveLocal(model, protocol, DATA_DUPLICATE);
                    goto endProcess;
                }
            }
        }
        else
        {
            log_error("Data IR non AC invalid");
            MQTT_PublishIrNonAcSaveLocal(model, protocol, DATA_INVALID);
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
            log_info("model: %s,protocol: %s,bits: %d,repeat: %d,mapID: %d", dataIrNonAcLocalCommon_Store[j].Model_Protocol,
                                                                                dataIrNonAcLocalCommon_Store[j].Protocol_Local, 
                                                                                dataIrNonAcLocalCommon_Store[j].Bit_Local, 
                                                                                dataIrNonAcLocalCommon_Store[j].Repeat_Local, 
                                                                                dataIrNonAcLocalCommon_Store[j].MapID_Local);

            if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_NON_AC_COMMON, KEY_IR_DATA, &dataIrNonAcLocalCommon_Store, sizeof(dataIrNonAcLocalCommon_Store))){
                log_info("Set IR Non AC local common success");
            }
            else {
                log_error("SSet IR Non AC local common fail");
                MQTT_PublishIrNonAcSaveLocal(model, protocol, SAVE_FAIL);
                goto endProcess;
            }

            ptr_tok = strtok(data,",");
            while (ptr_tok != NULL)
            {
                strcpy(irDataTemp_List[k].irDataTemp, ptr_tok);
                log_info("%d.command[%d]: %s\n", j, k, irDataTemp_List[k].irDataTemp);
                ptr_tok = strtok(NULL,",");
                k++;
                if (k == MAX_IR_NON_AC_COMMAND) break;
            }
            for (t = 0; t < k; t++)
            {
                ptr_Data = strtok(irDataTemp_List[t].irDataTemp, "/");
                if (ptr_Data != NULL) dataIrNonAcLocalPrivate_Store[j*MAX_IR_NON_AC_COMMAND + t].Data_Local = strtoull(ptr_Data, NULL, 0);
                else goto ptrDataNull;
                // log_info("%d.data[%d]: 0x%llx\n", j, j*MAX_IR_NON_AC_COMMAND + t, dataIrNonAcLocalPrivate_Store[j*MAX_IR_NON_AC_COMMAND + t].Data_Local);
                ptr_Data = strtok(NULL,"/");
                if (ptr_Data == NULL) 
                {
                ptrDataNull:
                    log_error("Data IR Non AC invalid");
                    strcpy(dataIrNonAcLocalCommon_Store[j].Model_Protocol, "");
                    strcpy(dataIrNonAcLocalCommon_Store[j].Protocol_Local, "");
                    dataIrNonAcLocalCommon_Store[j].Bit_Local = 0;
                    dataIrNonAcLocalCommon_Store[j].Repeat_Local = 0;
                    dataIrNonAcLocalCommon_Store[j].MapID_Local = 0;
                    MQTT_PublishIrNonAcSaveLocal(model, protocol, DATA_INVALID);
                    goto endProcess;
                }
                strcpy(dataIrNonAcLocalPrivate_Store[j*MAX_IR_NON_AC_COMMAND + t].Key_dataLocal, ptr_Data);
                // log_info("%d.key[%d]: %s\n", j, j*MAX_IR_NON_AC_COMMAND + t, dataIrNonAcLocalPrivate_Store[j*MAX_IR_NON_AC_COMMAND + t].Key_dataLocal);
            }

            if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_NON_AC_PRIVATE, KEY_IR_DATA, &dataIrNonAcLocalPrivate_Store, sizeof(dataIrNonAcLocalPrivate_Store))){
                log_info("Set IR Non AC local private success");
            }
            else {
                log_error("Set IR Non AC local private fail");
                MQTT_PublishIrNonAcSaveLocal(model, protocol, SAVE_FAIL);
                goto endProcess;
            }
            MQTT_PublishIrNonAcSaveLocal(model, protocol, SAVE_SUCCESS);
           goto endProcess;
        }
    }
    MQTT_PublishIrNonAcSaveLocal(model, protocol, FULL_MEMORY);
    log_warning("IR Non AC full memory");

endProcess:
    remoteControl_reportAllSettingIrLocal();
    free(data);
    cJSON_Delete(msgIrLocal);
    
}

void remoteControl_processDeleteAllIrLocal(char* irData)
{
    char model[30] = "";
    bool err1 = false, err2 = false;
    uint8_t state = 0;

    cJSON *msgIrLocal = cJSON_Parse(irData);
	if (msgIrLocal == NULL)
	{
		log_info("CJSON_Parse unsuccess!");
		return;
	}

    if(cJSON_HasObjectItem(msgIrLocal,"d"))
    {
        cJSON* itemIr = cJSON_GetObjectItem(msgIrLocal,"d");
        if(cJSON_HasObjectItem(itemIr, PROPERTY_MODEL))
		{
            strcpy(model, cJSON_GetObjectItem(itemIr, PROPERTY_MODEL)->valuestring);
        }
        if(cJSON_HasObjectItem(itemIr, PROPERTY_STATE))
		{
            state = cJSON_GetObjectItem(itemIr, PROPERTY_STATE)->valueint;
        }
    }

    printf("%s, %d\n", model, state);

    if ((strcmp(model, PROPERTY_DELETE_ALL) == 0) && (state == 0))
    {
        err1 = remoteControl_deleteAllDataIrAcLocal();
        err2 = remoteControl_deleteAllDataIrNonAcLocal();
        if (err1 && err2){
            MQTT_PublishIrAcSaveLocal(model, "none", DELETE_SUCCESS);
            MQTT_PublishIrNonAcSaveLocal(model, "none", DELETE_SUCCESS);
        }
        else {
            MQTT_PublishIrAcSaveLocal(model, "none", DELETE_FAIL);
            MQTT_PublishIrNonAcSaveLocal(model, "none", DELETE_FAIL);
        }
    }
    else 
    {
        MQTT_PublishIrAcSaveLocal(model, "none", DATA_INVALID);
        MQTT_PublishIrNonAcSaveLocal(model, "none", DATA_INVALID);
    }

    remoteControl_reportAllSettingIrLocal();
    cJSON_Delete(msgIrLocal);
}

bool remoteControl_deleteAllDataIrAcLocal()
{
    for (uint8_t cnt1 = 0; cnt1 < MAX_IR_AC; cnt1++)
    {
        strcpy(dataIrAcLocal_Store[cnt1].Model_Vendor, "");
        strcpy(dataIrAcLocal_Store[cnt1].Vendor_Local, "");
        dataIrAcLocal_Store[cnt1].MapID_Local = 0;
    }
    if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_AC_DATA, KEY_IR_DATA, &dataIrAcLocal_Store, sizeof(dataIrAcLocal_Store))){
        log_warning("Delete all data IR AC success");
        return true;
    }
    else {
        log_error("Delete all data IR AC fail");
        return false;
    }
}

bool remoteControl_deleteDataIrAcLocal(char *model)
{
    for (uint8_t cnt1 = 0; cnt1 < MAX_IR_AC; cnt1++)
    {
        if (strcmp(model, dataIrAcLocal_Store[cnt1].Model_Vendor) == 0) {
            strcpy(dataIrAcLocal_Store[cnt1].Model_Vendor, "");
            strcpy(dataIrAcLocal_Store[cnt1].Vendor_Local, "");
            dataIrAcLocal_Store[cnt1].MapID_Local = 0;
            if (FlashHandler_setDataToPartition(PARTITION_IRDATA, NAME_IR_AC_DATA, KEY_IR_DATA, &dataIrAcLocal_Store, sizeof(dataIrAcLocal_Store))){
                log_warning("Delete data IR AC success");
                return true;
            }
            else {
                log_error("Delete data IR AC fail");
                return false;
            }
        }
    }
    log_error("Delete data IR AC fail");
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
        log_warning("Delete data IR Non AC success");
        return true;
    }
    else {
        log_error("Delete data IR Non AC fail");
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
                log_warning("Delete data IR Non AC success");
                return true;
            }
            else {
                log_error("Delete data IR Non AC fail");
                return false;
            }
        }
    }
    log_error("Delete data IR Non AC fail");
    return false;
}

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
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
    free(pulEncoded);
}

void remoteControl_logReturnLearn(irDecodeData_t irDataLearnDecode)
{
    char learnDecode[250] = "";
    const char *decode_type_text = convertDecodeTypeToString(irDataLearnDecode.decode_type);
    const bool hasState = hasACState(irDataLearnDecode.decode_type);
    if (hasState)
    {
        char state_temp[10] = "";
        char string_state_temp[kStateSizeMax*2+3] = "0x";
        uint16_t i = 0;
        for (i = 0; irDataLearnDecode.bits > i*8; i++) 
        {
            sprintf(state_temp, "%02X", irDataLearnDecode.state[i]);
            strcat(string_state_temp, state_temp);
        }
        sprintf(learnDecode, "[{\"Type\":\"AC\",\"Decode_Type\":\"%s\",\"Hex_Decode\":\"%s\",\"Bytes\":%d}]", decode_type_text, string_state_temp, i);
    }
    else
    {
        sprintf(learnDecode, "[{\"Type\":\"NonAC\",\"Decode_Type\":\"%s\",\"Hex_Decode\":\"0x%llX\",\"Bits\":%d}]", decode_type_text, irDataLearnDecode.value, irDataLearnDecode.bits);
    }
    MQTT_PublishOtherLog(learnDecode);
}

void remoteControl_testRc(char* data)
{
    //ma xung format base64
    if (!nonacRemoteCtrl_controlNonAc(data)) MQTT_PublishDataCommon( "1",PROPERTY_RC_TEST);
    else {
        checkStateIrSendCmd = false;
        MQTT_PublishDataCommon( "0",PROPERTY_RC_TEST);
    }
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
    log_info("lenPul(2byte): %d, encoded: %s, lenStr: %d\n",len, isIrTestDataBuffer, strlen((char*)isIrTestDataBuffer));
    isIrTestFactory_Tx = true;
}

bool checIrSendCommand()
{
    if (irRecording)
    {
        printf("wait ir record stop\n");
        return true;
    }
	if (checkStateIrSendCmd) 
    {
        printf("wait ir send stop\n");
        return true;
    }
	else 
    {
		checkStateIrSendCmd = true;
		return false;
	}
}

/***********************************************/