#ifndef REMOTECONTROL_H
#define REMOTECONTROL_H

#include "Global.h"

extern "C" {

#define PROPERTY_PROTOCOL "Protocol"
#define PROPERTY_BITS "Bits"
#define PROPERTY_DATA "Data"
#define PROPERTY_REPEAT "Repeat"
#define PROPERTY_STATE "Status"

#define MAX_IR_COMMON 15
#define MAX_IR_PRIVATE 600
#define MAX_IR_COMMAND 40
#define NAME_IRDATA_COMMON "ir_common"
#define NAME_IRDATA_PRIVATE "ir_private"
#define KEY_IRDATA "ir_key_local"

typedef struct 
{
    char Protocol_Local[25];
    uint8_t Bit_Local;
    uint8_t Repeat_Local;
    uint8_t MapID_Local;
}dataIrLocalCommon;

typedef struct 
{
    uint64_t Data_Local;
    char Key_dataLocal[8];
}dataIrLocalPrivate;

enum updateStateIrLocal
{
    FULL_MEMORY = -1,
    SAVE_FAIL,
    SAVE_SUCCESS,
    ERASE_SUCCESS,
    DATA_INVALID,
};

void remoteControl_irProcessDataSaveLocal(char* irData);
void remoteControl_eraseDataIrLocal();
void remoteControl_controlDevice(char* deviceId, char* property, char * data);
void remoteControl_learnRequest(uint8_t isEnable);
void remoteControl_learnReturnCode(uint16_t* buf, uint16_t len);
void remoteControl_updateMode(bool isLearn);
int nonacRemoteCtrl_controlNonAc(char* base64Code);
void remoteControl_idSettingLearnRequest(uint8_t id); 
void remoteControl_testRc(char* data);
void remoteControl_testFactory(uint16_t* buf, uint16_t len);
void remoteControl_IrTestFactory(void* arg);

}

#endif