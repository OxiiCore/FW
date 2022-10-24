#ifndef REMOTECONTROL_H
#define REMOTECONTROL_H

#include "Global.h"

extern "C" {

typedef struct 
{
    char Protocol_Local[30];
    uint8_t Bit_Local;
    uint8_t Repeat_Local;
    uint8_t MapID_Local;
}dataIrLocal;

enum updateStateIrLocal
{
    FULL = -1,
    FAILURE,
    SUCCESS,
    ERASE,
};

#define PROPERTY_PROTOCOL "Protocol"
#define PROPERTY_BITS "Bits"
#define PROPERTY_DATA "Data"
#define PROPERTY_REPEAT "Repeat"
#define PROPERTY_STATE "Status"

#define MAX_IR_COMMON 20
#define MAX_IR_DATA 1000
#define MAX_IR_COMMAND 50
#define NAME_IRDATA_COMMON "ir_common"
#define NAME_IRDATA_DATA "ir_data"
#define KEY_IRDATA "ir_key_local"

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