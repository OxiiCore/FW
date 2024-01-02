/**
 ******************************************************************************
 * @file    remoteControl.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __REMOTE_CONTROL_H
#define __REMOTE_CONTROL_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include "irRemoteLib.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
typedef struct 
{
    char Model_Protocol[25];
    char Protocol_Local[25];
    uint8_t Bit_Local;
    uint8_t Repeat_Local;
    uint8_t MapID_Local;
}dataIrNonAcLocalCommon;

typedef struct 
{
    uint64_t Data_Local;
    char Key_dataLocal[8];
}dataIrNonAcLocalPrivate;

typedef struct
{
    char Model_Vendor[30];
    char Vendor_Local[30];
    uint8_t MapID_Local;
}dataIrAcLocal;

enum updateStateIrLocal
{
    FULL_MEMORY = -1,
    SAVE_FAIL,
    SAVE_SUCCESS,
    DELETE_FAIL,
    DELETE_SUCCESS,
    DATA_INVALID,
    DATA_DUPLICATE
};

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define PROPERTY_DELETE_ALL "DELETE_ALL"
#define PROPERTY_VENDOR "Vendor"
#define PROPERTY_MODEL "ModelName"
#define PROPERTY_PROTOCOL "Protocol"
#define PROPERTY_BITS "Bits"
#define PROPERTY_DATA "Data"
#define PROPERTY_REPEAT "Repeat"
#define PROPERTY_STATE "Status"

#define MAX_IR_AC 10
#define MAX_IR_NON_AC_COMMON 10
#define MAX_IR_NON_AC_PRIVATE 400
#define MAX_IR_NON_AC_COMMAND 40
#define NAME_IR_NON_AC_COMMON "irCommon"
#define NAME_IR_NON_AC_PRIVATE "irPrivate"
#define NAME_IR_AC_DATA "irAcData"
#define KEY_IR_DATA "irKeyLocal"
#define NAME_IR_OLD_DATA "irOldData"
#define KEY_IR_OLD_DATA "deleteData"

/* Exported functions ------------------------------------------------------- */
void remoteControl_reportAllSettingIrLocal();
void remoteControl_processIrAcSaveLocal(char* irData);
void remoteControl_processIrNonAcSaveLocal(char* irData);
void remoteControl_processDeleteAllIrLocal(char* irData);
bool remoteControl_deleteAllDataIrAcLocal();
bool remoteControl_deleteDataIrAcLocal(char *model);
bool remoteControl_deleteAllDataIrNonAcLocal();
bool remoteControl_deleteDataIrNonAcLocal(char *model);
void remoteControl_learnRequest(uint8_t isEnable);
void remoteControl_learnReturnCode(uint16_t* buf, uint16_t len);
void remoteControl_logReturnLearn(irDecodeData_t irDataLearnDecode);
void remoteControl_updateMode(bool isLearn);
int nonacRemoteCtrl_controlNonAc(char* base64Code);
void remoteControl_idSettingLearnRequest(uint8_t id); 
void remoteControl_testRc(char* data);
void remoteControl_testFactory(uint16_t* buf, uint16_t len);
void remoteControl_IrTestFactory(void* arg);
bool checIrSendCommand();

}

#endif /*__REMOTE_CONTROL_H*/