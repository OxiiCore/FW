/**
 ******************************************************************************
 * @file    UartVoice.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "UartVoice.h"
#include "HTG_Utility.h"
#include "UART_Handler.h"
#include "driver/gpio.h"
#include "MqttHandler.h"
#include "BLD_mcu.h"
#include "Wifi_handler.h"
#include "BLD_mcuVoice.h"
#include "gateway_config.h"
#include "MKP_W_Protocol.h"
#include "BleControl.h"
#include "voiceAuto.h"
#include "hlw8012.h"
#include "FlashHandler.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Uart_voice"

#ifndef DISABLE_LOG_ALL
#define UART_VOICE_LOG_INFO_ON
#endif

#ifdef UART_VOICE_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#endif

#define BUF_SIZE (1050)
#define RD_BUF_SIZE (BUF_SIZE)

#define STOP_WATER_CMD_ID 8
#define RESUME_WATER_CMD_ID 11

#define RO_200_ML_CMD_ID 9
#define VOICE_RXD_PIN (GPIO_NUM_17)
#define VOICE_TXD_PIN (GPIO_NUM_18)

#define NUM_SWITCH 4
#define MAX_LEN_CMD_NAME (30)
#define MAX_NUM_CMD (25)
#define MAX_NUM_STR (2) //chi tach duoc thanh 2 chuoi ngan cach boi 1 ki tu ','

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool returnConfigWifi;
extern bool checkVoiceAutoLocalSend;
extern bool g_mcuOtaRunning ;
extern bool isWifiCofg;
extern bool g_isMqttConnected;
extern bool calculateThreshold;
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint16_t ra_mcu_firm;
extern Wifi_State wifiState;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef void (*cmd_ptr_function)(uint8_t *);

typedef struct
{
    const char* cmd_name;
    cmd_ptr_function ptr_fun;
} command_packet_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool s_group1IsActive = false;
bool g_mcuVoiceOtaRunning = false;
bool needSendFirmVerMqtt = false;
bool needSendFirmVer = false;
bool confirmCallSwitch = false;
bool isCheckStateWhenOta = false;
uint8_t g_switchState[NUM_SWITCH] = {0,0,0,0};
uint8_t g_lockState = 0;
uint8_t g_stateMode = 0;
uint8_t cntBtnIdx = 0;
infoGetPowerMcu dataPowerMcu;
QueueHandle_t s_uartQueue;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void uartVoice_backToStateBeforeOta();
void uartVoice_handleVersion(uint8_t *data_in);
void uartVoice_handleMcuToWifi(uint8_t *data_in);
void uartVoice_handleConfigWifiCmd(uint8_t *data_in);
void uartVoice_handleHardResetCmd(uint8_t *data_in);
void uartVoice_HandleRespond(uint8_t *data_in);
void uartVoice_HandleMcuReset(uint8_t *data_in);
void uartVoice_handleBleWifi(uint8_t* data_in);
void uartVoice_handleSetId(uint8_t* data_in);
void uartVoice_handleGetId(uint8_t* data_in);
void uartVoice_handleGetPassword(uint8_t* data_in);
void uartVoice_handleGetHwFw(uint8_t* data_in);
void uartVoice_handleTestReset(uint8_t* data_in);
void uartVoice_handleRegStore(uint8_t* data_in);
void uartVoice_handleRegStt(uint8_t* data_in);
void uartVoice_handleTestBootLoader(uint8_t* data_in);
void uartVoice_handleOnlineCmd(uint8_t* data_in);
void uartVoice_handleBslPassword(uint8_t* data_in);
void uartVoice_handleRequestCertificate(uint8_t* data_in);
void uartVoice_handleWaterState(uint8_t* data_in);
void uartVoice_HandleIoTestEn(uint8_t* data_in);
void uartVoice_HandleButtonTouch(uint8_t* data_in);
void uartVoice_HandleOutSet(uint8_t* data_in);
void uartVoice_HandleInCheck(uint8_t* data_in);

/*******************************************************************************
 * Command
 ******************************************************************************/
command_packet_t voice_cmd_user[MAX_NUM_CMD] =
{
    {"MCU_INFO", uartVoice_handleVersion},
    {"MCU2_INFO", uartVoice_handleVersion},     //mcu msp thi se gui MCU2_INFO
    {"UP", uartVoice_handleMcuToWifi},
    {"Wifi_conf", uartVoice_handleConfigWifiCmd},
    {"HARD_RESET", uartVoice_handleHardResetCmd},
    {"RSP", uartVoice_HandleRespond},
    {"MCU_RESET",uartVoice_HandleMcuReset},
    {"MCU2_RESET",uartVoice_HandleMcuReset},
    {"BLE_WIFI",uartVoice_handleBleWifi},
    {"SET_ID",uartVoice_handleSetId},
    {"GET_ID",uartVoice_handleGetId},
    {"REG_STORE",uartVoice_handleRegStore},
    {"REG_STT",uartVoice_handleRegStt},
    {"GET_PW",uartVoice_handleGetPassword},
    {"GET_HW_FW",uartVoice_handleGetHwFw},
    {"RQS_RESET",uartVoice_handleTestReset},
    {"RQS_BLD", uartVoice_handleTestBootLoader},
    {"ONLINE_CMD",uartVoice_handleOnlineCmd},
    {"BSL_PW", uartVoice_handleBslPassword},
    {"RQS_CERTIFI",uartVoice_handleRequestCertificate},
    {"WATER_STATE", uartVoice_handleWaterState},
    {"IOTEST_EN", uartVoice_HandleIoTestEn},
    {"BTN_IDX",uartVoice_HandleButtonTouch},
    {"OUT_SET",uartVoice_HandleOutSet},
    {"IN_CHECK",uartVoice_HandleInCheck},
};

/*******************************************************************************
 * Local Function
 ******************************************************************************/
void uartVoice_HandleIoTestEn(uint8_t *data_in)
{
    UART_sendRightNow("[IOTEST_EN,0]");
}

void uartVoice_HandleButtonTouch(uint8_t* data_in)
{
    cntBtnIdx++;
    if(cntBtnIdx >= 9)
    {
        return;
    }
    printf("test touch: %d\n",cntBtnIdx);
    if(cntBtnIdx == 1)
    {
        bldMcu_pinInit();
    }
    if(cntBtnIdx % 2 == 0)
    {
        gpio_set_level(TEST_PIN, 1);
        gpio_set_level(RES_PIN, 0);
    }
    else{
        gpio_set_level(TEST_PIN, 0);
        gpio_set_level(RES_PIN, 1);
    }
    char buf[50] = "";
    sprintf(buf,"[BTN_IDX,%s]",data_in);
    UART_sendRightNow(buf);
}

void uartVoice_HandleOutSet(uint8_t* data_in)
{
    char buf[50] = "";
    sprintf(buf,"[OUT_SET,%s]",data_in);
    UART_sendRightNow(buf);
}

void uartVoice_HandleInCheck(uint8_t* data_in)
{
    char buf[50] = "";
    sprintf(buf,"[IN_CHECK,%s]",data_in);
    UART_sendRightNow(buf);
}

void UartVoice_updateFirmVer()
{
    char pData[50] = "";
    char pubTopicName[100] = "";
    sprintf((char*)pData,"{\"d\":%d}",ra_mcu_firm);

    pubTopicFromProductId(g_product_Id,"UP","1","mcu_voice_firmVer",pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void UartVoice_logVoiceCommand(char* cmdStr, int cmdId)
{
    char pData[150] = "";
    char pubTopicName[100] = "";
    sprintf((char*)pData,"{\"d\":{\"mapId\":%d,\"str\":\"%s\",\"type\":%d}}",cmdId,cmdStr,MODEL_VER_NUMBER);

    pubTopicFromProductId(g_product_Id,"UP","1","f_voiceSwitch",pubTopicName); 
    MQTT_PublishToDeviceTopic(pubTopicName,pData);   
}

void UartVoice_getRaInfo()
{
    if(g_mcuVoiceOtaRunning || g_mcuOtaRunning) return;
    uint8_t byteInfo = 0xAB;
    uart_write_bytes(UART_NUM_VOICE, (char*)&byteInfo, 1);
    log_info("get info ra mcu");
}

void UART_requestBslPassword()
{
    uartVoice_sendMeassage("[BSL_PW,0,]");
}

void uartVoice_sendMeassage(char* str)
{
    if(g_mcuVoiceOtaRunning || g_mcuOtaRunning) return;
    uart_write_bytes(UART_NUM_VOICE, (char*)str, strlen(str));
    log_info("send: %s",str);
}

void uartVoice_sendWifiState()
{
    char buf[30];
    uint8_t wifistate = WIFI_STATE_TO_MCU_DISCONNECT;
    if(isWifiCofg || returnConfigWifi)
    {
        if(wifiState == Wifi_State_Got_IP)
        {
            wifistate = WIFI_STATE_TO_MCU_CONFIG_CONNECT;
        }
        else{
           wifistate = WIFI_STATE_TO_MCU_CONFIG;
        }
    }
    else{
        if(wifiState != Wifi_State_Got_IP)
        {
            wifistate = WIFI_STATE_TO_MCU_DISCONNECT;
        }
        else{
            wifistate = WIFI_STATE_TO_MCU_CONNECT;
        }
    }
    sprintf(buf, "[WIFI_STATE,%d]",wifistate);
    uartVoice_sendMeassage(buf);
}

void uartVoice_handleVersion(uint8_t* data_in)
{
    char* p_hwMcu = NULL;char* p_fwMcu = NULL; char* p_modelMcu; char* ptr_tok = NULL;
    ptr_tok = strtok((char*)data_in,",");
    if(ptr_tok == NULL)
    {
        return;
    }
    p_hwMcu = ptr_tok;
    ptr_tok = strtok(NULL,",");
    if(ptr_tok == NULL)
    {
        return;
    }
    p_fwMcu = ptr_tok;
    ptr_tok = strtok(NULL,",");
    if(ptr_tok == NULL)
    {
        return;
    }
    p_modelMcu = ptr_tok;
    
    uint16_t hw = 0, fw = 0, md = 0;
    if(strncmp(p_hwMcu,"HW-",3) == 0)
    {
        hw = atoi(p_hwMcu+3);
    }
    if(strncmp(p_fwMcu,"FW-",3) == 0)
    {
        fw = atoi(p_fwMcu+3);
    }
    if(strncmp(p_modelMcu,"MD-",3) == 0)
    {
        md = atoi(p_modelMcu+3);
    }
    printf("info mcu: hw %d, fw %d, md %d\n", hw, fw, md);
    //up ca 2
    bldMcuVoice_updateInfoMcu(hw,fw);
    bldMcu_updateInfoMcu(hw,fw, md);
    // UartVoice_updateFirmVer();
    needSendFirmVerMqtt = true;
    needSendFirmVer = true;
    if(isCheckStateWhenOta)
    {
#if ((MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_1_NUT))
        uartVoice_backToStateBeforeOta();
#endif
        isCheckStateWhenOta = false;
    }   
    // uartVoice_needUpdateAllParam();
}

void uartVoice_sendTestEn()
{
    uartVoice_sendMeassage("[IOTEST_EN,1]");
}

void uartVoice_sendRaInfo()
{
#if ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_1_NUT))
    uartVoice_sendMeassage("[MCU_INFO,0,]");
#elif ((MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_1_NUT))
	uartVoice_sendMeassage("[MCU2_INFO,0,]");
#else 
#endif
}

void uartVoice_needUpdateAllParam()
{
    uartVoice_sendMeassage("[GET_IO,1]");
    hlw8012_reportInfoThreshold();
}

void uartVoice_sendSwitchState(uint8_t id, uint8_t state)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_W_SWITCH ",%d:%d]",id,state);
    uartVoice_sendMeassage(buf);
}

void uartVoice_sendCallSwitch(uint8_t id, uint8_t state)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_CALL_SWITCH ",%d:%d]",id,state);
    uartVoice_sendMeassage(buf);
}

void uartVoice_sendLockTouch(uint8_t state)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_LOCK_TOUCH ",%d]",state);
    uartVoice_sendMeassage(buf);
}

void uartVoice_sendStateMode(uint8_t state)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_STATE_MODE ",%d]",state);
    uartVoice_sendMeassage(buf);
}

void uartVoice_sendConfirmEnergy(uint8_t state)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_ENERGY_CONFIRM ",%d]",state);
    uartVoice_sendMeassage(buf);
}

void uartVoice_sendGetEnergy()
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_GET_ENERGY ",1]");
    uartVoice_sendMeassage(buf);
}

void uartVoice_sendBlinkError(uint8_t state, uint8_t blueOn)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_ERROR_BLINK ",%d:%d]",state,blueOn);
    uartVoice_sendMeassage(buf);
}

void uartVoice_sendToggleSwitchState(uint8_t id)
{
    uartVoice_sendSwitchState(id, g_switchState[id-1] ^ 1);
    MQTT_PublishActivityLog(id, g_switchState[id-1] ^ 1, "esp_irStateSwicth");
}

void uartVoice_sendAllSwitchState(uint8_t state)
{
    for(uint8_t i = 0; i < NUM_SWITCH; i++)
    {
        if(g_switchState[i] != state)
        {
            printf("Send switch %d state: %d\n",i+1,state);
            uartVoice_sendSwitchState(i+1, state);
            MQTT_PublishActivityLog(i+1, state, "esp_irStateSwicth");
        }
    }
}

void uartVoice_backToStateBeforeOta()
{
    printf("check back to old state\n");
    if(g_lockState == 1)
    {
        uartVoice_sendLockTouch(1);
    }
    for(uint8_t i = 0; i < NUM_SWITCH; i++)
    {
        if(g_switchState[i] == 1)
        {
            uartVoice_sendSwitchState(i+1, 1);
        }
    }
}

void uartVoice_resetAllStateSwitch()
{
    uartVoice_sendStateMode(2);
    vTaskDelay(20/ portTICK_RATE_MS);
    uartVoice_sendSwitchState(1, 0);
    vTaskDelay(20/ portTICK_RATE_MS);
    uartVoice_sendLockTouch(0);
}

void uartVoice_handleMcuToWifi(uint8_t* data_in)
{
    char* property = NULL;
    char* data = NULL;
    char* ptok = strtok((char*)data_in,",");
    if(ptok == NULL)
    {
        return;
    }
    property = ptok;
    ptok = strtok(NULL, ",");
    if(ptok == NULL)
    {
        return;
    }
    data = ptok;


    if(strcmp(property, PROPERTY_CODE_W_SWITCH) == 0)
    {
        char *id = NULL;
        char* state = NULL;
        ptok = strtok(data,":");
        if(ptok == NULL) return;
        id = ptok;
        ptok = strtok(NULL, ":");
        if(ptok == NULL) return;
        state = ptok;
        uint8_t id_int = (uint8_t)atoi(id);
        uint8_t state_int = (uint8_t)atoi(state);
        MQTT_PublishSwitchState(id_int, state_int);
        MQTT_PublishActivityLog(id_int, state_int, "msp_stateSwitch");
        g_switchState[id_int - 1] = state_int;
        hlw8012_reportInfoThreshold();
        // BLEC_sendPropertyToMobile(id,state,PROPERTY_CODE_W_SWITCH);
    }
    else if(strcmp(property, PROPERTY_CODE_BUTTON_TOUCH) == 0)
    {
        char *id = NULL;
        char* state = NULL;
        ptok = strtok(data,":");
        if(ptok == NULL) return;
        id = ptok;
        ptok = strtok(NULL, ":");
        if(ptok == NULL) return;
        state = ptok;
        uint8_t id_int = (uint8_t)atoi(id);
        uint8_t state_int = (uint8_t)atoi(state);
        MQTT_PublishActivityLog(id_int, state_int, "msp_buttonTouch");
    }
    else if(strcmp(property, PROPERTY_CODE_CALL_SWITCH) == 0)
    {
        confirmCallSwitch = true;
    } 
    else if(strcmp(property, PROPERTY_CODE_LOCK_TOUCH) == 0)
    {
        g_lockState = atoi(data);
        MQTT_PublishDataCommon(data, PROPERTY_CODE_LOCK_TOUCH);
        MQTT_PublishActivityLog(1, g_lockState, "msp_lockTouch");
        // BLEC_sendPropertyToMobile("1",data,PROPERTY_CODE_LOCK_TOUCH);
    }    
    else if(strcmp(property, PROPERTY_CODE_ENERGY) == 0)
    {
        //code sau them calib sx
        uint32_t pulse = atoi(data);
        if (calculateThreshold)
        {
            hlw8012_calculatePowerThreshold(pulse);
            return;
        }
        uartVoice_sendConfirmEnergy(1);
        dataPowerMcu.pulse += pulse;
        dataPowerMcu.wh =  hlw8012_getEnergy_Ws(dataPowerMcu.pulse)/3600;
        FlashHandler_savePowerInStore();
        printf("pulse cnt: %u, wh: %u\n", dataPowerMcu.pulse, dataPowerMcu.wh);
        char wh_str[10]; 
        sprintf(wh_str,"%d",dataPowerMcu.wh);
        MQTT_PublishDataCommon(wh_str, PROPERTY_CODE_ENERGY);
    }
    else if(strcmp(property, PROPERTY_CODE_STATE_MODE) == 0)
    {
        g_stateMode = atoi(data);
        MQTT_PublishDataCommon(data, PROPERTY_CODE_STATE_MODE);
        MQTT_PublishActivityLog(1, g_stateMode, "msp_stateMode");
        // BLEC_sendPropertyToMobile("1",data,PROPERTY_CODE_STATE_MODE);
    } 
    else if(strcmp(property, PROPERTY_INFO_PWR_THRESHOLD) == 0)
    {
        char *state = NULL;
        char* threshold = NULL;
        ptok = strtok(data,":");
        if(ptok == NULL) return;
        state = ptok;
        ptok = strtok(NULL, ":");
        if(ptok == NULL) return;
        threshold = ptok;
        uint8_t state_temp = atoi(state);
        uint32_t threshold_temp = (uint32_t)atoi(threshold);
        hlw8012_processInfoThreshold(state_temp, threshold_temp);
    }
}

void uartVoice_handleConfigWifiCmd(uint8_t* data_in)
{
    // GatewayConfig_init();
    GatewayConfig_hardResetInit();
}

void uartVoice_handleHardResetCmd(uint8_t* data_in)
{
    GatewayConfig_hardResetInit();
}

void uartVoice_HandleRespond(uint8_t* data_in)
{

}

void uartVoice_HandleMcuReset(uint8_t* data_in)
{
    //send mcu info
    UART_sendRightNow((char*)"[MCU_RESET,0]");
#if ((MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_RA_VOICE_1_NUT))
    uartVoice_sendMeassage("[MCU_INFO,0,]");
#elif ((MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_4_NUT) || (MODEL_VER_NUMBER == MODEL_VER_MCU_MSP_1_NUT))
	uartVoice_sendMeassage("[MCU2_INFO,0,]");
#else 
#endif
}

void uartVoice_handleBleWifi(uint8_t* data_in)
{

}

void uartVoice_handleSetId(uint8_t* data_in)
{

}

void uartVoice_handleGetId(uint8_t* data_in)
{

}

void uartVoice_handleGetPassword(uint8_t* data_in)
{

}

void uartVoice_handleGetHwFw(uint8_t* data_in)
{

}

void uartVoice_handleTestReset(uint8_t* data_in)
{

}

void uartVoice_handleRegStore(uint8_t* data_in)
{

}

void uartVoice_handleRegStt(uint8_t* data_in)
{

}

void uartVoice_handleTestBootLoader(uint8_t* data_in)
{

}

void uartVoice_handleOnlineCmd(uint8_t* data_in)
{

}

void uartVoice_handleBslPassword(uint8_t* data_in)
{
    uint8_t bslPw[32];
    for(uint8_t i = 0; i < strlen((char*)data_in); i = i + 2)
    {
        bslPw[i/2] = DecodeCheckSum(data_in[i], data_in[i+1]);
    }
    bldMcu_handleGetBslPassword(bslPw, 32);
}

void uartVoice_handleRequestCertificate(uint8_t* data_in)
{

}

void uartVoice_handleWaterState(uint8_t* data_in)
{

}

void uartVoice_handleFrameMcuVoice(uint8_t *data_rcv, uint16_t length)
{
    uint8_t *buf_data_in = (uint8_t *)data_rcv;
    uint16_t i = 0;

    uint8_t *ptr_arr[MAX_NUM_STR] = {NULL, NULL};
    uint8_t num_ptr = 0;

    if ((buf_data_in[0] == '[') && (buf_data_in[length - 1] == ']'))
    {
        ptr_arr[num_ptr] = buf_data_in + 1; //bo qua '['
        while (i < length)
        {
            if (buf_data_in[i] == ',')
            {

                num_ptr++;
                if (num_ptr == MAX_NUM_STR)
                    break;
                buf_data_in[i] = '\0'; //','-> '\0'
                ptr_arr[num_ptr] = buf_data_in + i + 1;
            }
            i++;
        }
        buf_data_in[length - 1] = '\0';
        uint8_t num_cmd = 0;
        if (ptr_arr[1] != NULL)
            log_info("cmd: %s   value: %s", (const char *)ptr_arr[0], (const char *)ptr_arr[1]);
        for (num_cmd = 0; num_cmd < MAX_NUM_CMD; num_cmd++)
        {
            if (strcmp((const char *)ptr_arr[0], voice_cmd_user[num_cmd].cmd_name) == 0)
            {
                voice_cmd_user[num_cmd].ptr_fun(ptr_arr[1]);
                break;
            }
        }
    }
}

void UartVoice_dataHandle(char *data, uint16_t len)
{
    int cmdIndex = -1;
    if (strstr(data, "group index 1 active") != NULL)
    {
        s_group1IsActive = true;
        // UART_SendVoiceCmd(0);
    }
    else if (strstr(data, "group index 0 active") != NULL)
    {
        s_group1IsActive = false;
    }
    else
    {
        char *mapIdStr = strstr(data, "MapID");
        if (mapIdStr != NULL)
        {
            char commandStr[5] = "";
            char *startCmd, *endCmd;
            startCmd = strstr(mapIdStr, "=") + 1;
            // endCmd = strstr(data, "");
            if (startCmd != NULL) // && endCmd != NULL)
            {
                // memcpy(commandStr, startCmd + 1, endCmd - startCmd - 1);
                strcpy(commandStr, startCmd);
                // commandStr[endCmd - startCmd - 1] = '\0';
                cmdIndex = atoi(commandStr);
                if (s_group1IsActive)
                {
                    // if (cmdIndex == RO_200_ML_CMD_ID)
                    // {
                    //     Iro_sendGetWaterCmd(WATER_TYPE_RO, 200, 20);
                    // }
                    // else
                    // {
                        log_info("cmd index [%d]", cmdIndex);
                        // UART_SendVoiceCmd(cmdIndex);
                    // }
                }
                else if (cmdIndex == STOP_WATER_CMD_ID ||  cmdIndex == RESUME_WATER_CMD_ID)
                {
                    log_info("cmd index without trigger [%d]", cmdIndex);
                    // UART_SendVoiceCmd(cmdIndex);
                }
            }
            s_group1IsActive = false;
        }
    }

    //check cmd mcu ok, thi moi dung data de strtok cmdStr
    char bufCmdStr[80] = "";
    char* cmdStr_start = NULL;
    char* cmdStr_end  = NULL;
    if(strstr(data, "Get command") != NULL)
    {
        cmdStr_start = strstr(data, ": ") + 2;
        cmdStr_end = strstr(cmdStr_start, ",");
        strncpy(bufCmdStr, cmdStr_start, cmdStr_end - cmdStr_start);
        printf("VOICE_CMD_STR:%s\n",bufCmdStr);
        voiceAuto_checkRule(cmdIndex);
        if (!checkVoiceAutoLocalSend) UartVoice_logVoiceCommand(bufCmdStr, cmdIndex);
        checkVoiceAutoLocalSend = false;
    }
}

static void UartVoice_rxTask(void *arg)
{
    uart_event_t event;
    uint8_t *dtmp = (uint8_t *)malloc(RD_BUF_SIZE);
    uint16_t dataLen = 0;
    uint32_t lastTimeReceive = 0;
    while (1)
    {
        if(g_mcuVoiceOtaRunning || g_mcuOtaRunning) 
        {
            vTaskDelay(100/portTICK_PERIOD_MS);
            continue;
        }
        int rxBytes = uart_read_bytes(UART_NUM_VOICE, dtmp + dataLen, 1, 1000 / portTICK_RATE_MS);
        if (rxBytes <= 0)
        {
            continue;
        }
        dataLen += rxBytes;
        printf("%c", dtmp[dataLen - 1]);
        if (dtmp[dataLen - 1] == '\r' || dtmp[dataLen - 1] == '\n' || dtmp[dataLen - 1] == ']' )
        {
            if (dataLen > 3)
            {
                dtmp[dataLen] = '\0';
                log_info("receive %d byte : %s", dataLen, dtmp);
                if(dtmp[dataLen - 1] == ']')
                {
                    uartVoice_handleFrameMcuVoice(dtmp, dataLen);
                }
                else {
                    UartVoice_dataHandle((char *)dtmp, dataLen);
                }
            }
            dataLen = 0;
        }
    }
    free(dtmp);
    vTaskDelete(NULL);
}

void UartVoice_Init()
{
    const uart_config_t uart_config = {
        .baud_rate = 115200, //115200
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    uart_driver_install(UART_NUM_VOICE, BUF_SIZE * 2, BUF_SIZE * 2, 10, &s_uartQueue, 0);
    uart_param_config(UART_NUM_VOICE, &uart_config);
    uart_set_pin(UART_NUM_VOICE, VOICE_TXD_PIN, VOICE_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    xTaskCreate(UartVoice_rxTask, "UartVoice_rxTask", 1024 * 5, NULL, 5, NULL);
    uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
}

/***********************************************/
