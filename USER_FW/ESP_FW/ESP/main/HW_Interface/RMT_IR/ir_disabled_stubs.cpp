#include "stdint.h"
#include "stdbool.h"

struct cJSON; // forward declaration to avoid heavy include

extern "C" {
// IR-related global flags expected by the app
bool irRecording = false;
bool irSending = false;
bool isRmtInRx = false;
bool isLearningIr = false;
bool needStopSendToRecord = false;
bool checkStateIrSendCmd = false;

// rmtDriver stubs
void rmtDriver_tx_init(uint32_t) {}
void rmt_stopTxOrRx(bool) {}
void rmtDriver_send(uint16_t*, uint16_t) {}

// IRSender stubs
uint8_t IRSender_bitReverse(uint8_t x) { return x; }
void IRSender_addByteToTemplateUs(uint16_t*, uint8_t, int, int, int) {}
void IRSender_sendRaw(uint16_t*, uint16_t, uint32_t) {}

// IRrecord stubs
void IRrecord_start() {}
void IRrecord_stop() {}

// remoteControl stubs
void remoteControl_reportAllSettingIrLocal() {}
void remoteControl_processIrAcSaveLocal(char*) {}
void remoteControl_processIrNonAcSaveLocal(char*) {}
void remoteControl_processDeleteAllIrLocal(char*) {}
bool remoteControl_deleteAllDataIrAcLocal() { return true; }
bool remoteControl_deleteDataIrAcLocal(char*) { return true; }
bool remoteControl_deleteAllDataIrNonAcLocal() { return true; }
bool remoteControl_deleteDataIrNonAcLocal(char*) { return true; }
void remoteControl_learnRequest(uint8_t) {}
void remoteControl_learnReturnCode(uint16_t*, uint16_t) {}
void remoteControl_logReturnLearn(void*) {}
void remoteControl_updateMode(bool) {}
int nonacRemoteCtrl_controlNonAc(char*) { return -1; }
void remoteControl_testRc(char*) {}
bool checIrSendCommand() { return false; }

// irRemoteLib stubs
typedef void (*irRemoteLib_FuncHardwareIrSend)(uint16_t*, uint16_t, uint32_t);
void irRemoteLib_registerFuncHardwareIrSend(irRemoteLib_FuncHardwareIrSend) {}
int irRemoteLib_test() { return -1; }
int irRemoteLib_controlIrSend(cJSON*) { return -1; }
int irRemoteLib_controlIrHvac(cJSON*) { return -1; }
void irRemoteLib_initFuncReceive() {}
void* irRemoteLib_decodeTest(uint16_t*, uint16_t) { return 0; }
}


