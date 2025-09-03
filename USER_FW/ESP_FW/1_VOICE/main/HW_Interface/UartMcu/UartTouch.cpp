/**
 ******************************************************************************
 * @file    UartTouch.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "UartTouch.h"
#include "UartVoice.h"
#include "HTG_Utility.h"
#include "driver/gpio.h"
#include "MqttHandler.h"
#include "BLD_mcuTouch.h"
#include "Wifi_handler.h"
#include "BLD_mcuVoice.h"
#include "gateway_config.h"
#include "SMT_Protocol.h"
#include "voiceAuto.h"
#include "FlashHandler.h"
#include "OutputControl.h"
#include "BLE_Mesh_handler.h"
#include "BLE_Mesh_flash.h"
#include "ics43434.h"
#include "timeCheck.h"
#include "hlw8012.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Uart_Touch"

#ifndef DISABLE_LOG_ALL
#define UART_TOUCH_LOG_INFO_ON
#endif

#ifdef UART_TOUCH_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#endif

#define BUF_SIZE_TOUCH      (1050)
#define RD_BUF_SIZE_TOUCH   (BUF_SIZE_TOUCH)

#define TOUCH_RXD_PIN       (GPIO_NUM_27)
#define TOUCH_TXD_PIN       (GPIO_NUM_26)

#define MAX_NUM_CMD_TOUCH   (10)
#define MAX_NUM_STR_TOUCH   (2) //chi tach duoc thanh 2 chuoi ngan cach boi 1 ki tu ','

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool g_isMqttConnected;
extern bool bleMesh_inited;
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint16_t msp_mcu_firm;
extern ble_mesh_info_provision info_provision;
extern ble_mesh_info_active info_active;
extern voiceAutoRule_t voiceRule;
extern ble_mesh_info_group info_group[MAX_GROUP_ONE_NODE];
extern ble_mesh_connect_multi info_conn_multi[MAX_STATE_CONNECT_MULTI];
extern ble_mesh_connect_master_slave info_conn_ms[MAX_STATE_CONNECT_MS];

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef void (*cmd_ptr_function)(uint8_t *);

typedef struct
{
    const char* cmd_name;
    cmd_ptr_function ptr_fun;
} touch_command_packet_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool needSendFirmVerMqtt = false;
bool g_mcuTouchOtaRunning = false;
uint8_t g_switchState[NUM_SWITCH_TOUCH] = {0};
uint8_t g_lockState = 0;
uint8_t g_stateMode = 0;
infoGetPowerMcu dataPowerMcu;
QueueHandle_t s_uartQueue_touch;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void uartTouch_handleVersion(uint8_t *data_in);
void uartTouch_handleMcuToWifi(uint8_t *data_in);
void uartTouch_handleHardResetCmd(uint8_t *data_in);
void uartTouch_HandleMcuReset(uint8_t *data_in);
void uartTouch_handleBslPassword(uint8_t* data_in);

/*******************************************************************************
 * Command
 ******************************************************************************/
touch_command_packet_t touch_cmd_user[MAX_NUM_CMD_TOUCH] =
{
    {"MCU2_INFO", uartTouch_handleVersion},
    {"UP", uartTouch_handleMcuToWifi},
    {"HARD_RESET", uartTouch_handleHardResetCmd},
    {"MCU2_RESET", uartTouch_HandleMcuReset},
    {"BSL_PW", uartTouch_handleBslPassword},
};

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void uartTouch_requestBslPassword()
{
    uartTouch_sendMeassage("[BSL_PW,0,]");
}

void uartTouch_sendMeassage(char* str)
{
    if (g_mcuTouchOtaRunning) return;
    uart_write_bytes(UART_NUM_TOUCH, (char*)str, strlen(str));
    log_info("send: %s",str);
}

void uartTouch_handleVersion(uint8_t* data_in)
{
    char* p_hwMcu = NULL;
    char* p_fwMcu = NULL; 
    char* p_modelMcu = NULL; 
    char* ptr_tok = NULL;

    ptr_tok = strtok((char*)data_in,",");
    if (ptr_tok == NULL)
    {
        return;
    }
    p_hwMcu = ptr_tok;
    ptr_tok = strtok(NULL,",");
    if (ptr_tok == NULL)
    {
        return;
    }
    p_fwMcu = ptr_tok;
    ptr_tok = strtok(NULL,",");
    if (ptr_tok == NULL)
    {
        return;
    }
    p_modelMcu = ptr_tok;
    
    uint16_t hw_touch = 0, fw_touch = 0, md_touch = 0;
    if (strncmp(p_hwMcu,"HW-",3) == 0)
    {
        hw_touch = atoi(p_hwMcu+3);
    }
    if (strncmp(p_fwMcu,"FW-",3) == 0)
    {
        fw_touch = atoi(p_fwMcu+3);
    }
    if (strncmp(p_modelMcu,"MD-",3) == 0)
    {
        md_touch = atoi(p_modelMcu+3);
    }
    printf("info mcu touch: hw_touch %d, fw_touch %d, md_touch %d\n", hw_touch, fw_touch, md_touch);

    bldMcu_updateInfoMcu(hw_touch, fw_touch, md_touch);

    vTaskDelay(10/portTICK_PERIOD_MS);
    needSendFirmVerMqtt = true;
}

void uartTouch_sendMspInfo()
{
	uartTouch_sendMeassage("[MCU2_INFO,0,]");
}

void uartTouch_needUpdateAllParam()
{
    uartTouch_sendMeassage("[GET_IO,1]");
}

void uartTouch_sendSwitchState(uint8_t id, uint8_t state, bool ack)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_W_SWITCH ",%d:%d:%d]",id,state,ack);
    uartTouch_sendMeassage(buf);
}

void uartTouch_sendCallSwitch(uint8_t state)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_CALL_SWITCH ",%d]",state);
    uartTouch_sendMeassage(buf);
}

void uartTouch_sendLockTouch(uint8_t state)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_LOCK_TOUCH ",%d]",state);
    uartTouch_sendMeassage(buf);
}

void uartTouch_sendStateMode(uint8_t state)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_STATE_MODE ",%d]",state);
    uartTouch_sendMeassage(buf);
}

void uartTouch_sendConfirmEnergy(uint8_t state)
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_ENERGY_CONFIRM ",%d]",state);
    uartTouch_sendMeassage(buf);
}

void uartTouch_sendGetEnergy()
{
    char buf[100];
    sprintf(buf,"[CP," PROPERTY_CODE_GET_ENERGY ",1]");
    uartTouch_sendMeassage(buf);
}

void uartTouch_sendAllSwitchState(uint8_t state)
{
    uartTouch_sendSwitchState(1, state, false);
    vTaskDelay(10/portTICK_RATE_MS);
}

bool uartTouch_sendStateSum(uint8_t value)
{
    Oxii_Print_Binary(value);
    uint8_t s_id = (value>>4) & 0x0F;
    uint8_t s_state = value & 0x0F;
    
    if (s_id == 0) 
    {
        log_error("ID Invalid");
        return false;
    }
    else 
    {
        for (uint8_t i = 0; i < 4; i++)
        {
            if (((s_id>>i) & 0x01) == 1) {
                uint8_t s_temp = (s_state>>i) & 0x01;
                uartTouch_sendSwitchState(i+1, s_temp, false);
                vTaskDelay(10/portTICK_RATE_MS);
            }
        }
        return true;
    }
}

void uartTouch_setStateLabel(uint8_t label)
{
    for (uint8_t i = 0; i < NUM_CMD_ARRAY_VOICE; i++)
    {
        if (voiceRule.ruleList[i].mapIdList[0][0] == label) uartTouch_sendSwitchState(i+1, 0, false);
        else if (voiceRule.ruleList[i].mapIdList[1][0] == label) uartTouch_sendSwitchState(i+1, 1, false);
        vTaskDelay(10/portTICK_RATE_MS);
    }
}

void uartTouch_setStateGroup(uint16_t group, uint8_t value)
{
    for (uint8_t c_group = 0; c_group < MAX_GROUP_ONE_NODE; c_group++)
    {
        if (group == info_group[c_group].group) 
        {
            for (uint8_t id = 0; id < 4; id++)
            {
                if (info_group[c_group].lid[id] == 1) uartTouch_sendSwitchState(id+1, value, false);
                vTaskDelay(10/portTICK_RATE_MS);
            }
            break;
        }
    }
}

void uartTouch_checkStateConnectMulti(uint8_t id, uint8_t value)
{
    if (info_conn_multi[id-1].state == true) 
    {
        uartTouch_setStateConnectMulti(info_conn_multi[id-1].key, value);
        BLE_Mesh_nodeSendStateConnectMulti(value, info_conn_multi[id-1].key);
        vTaskDelay(200/portTICK_RATE_MS);
    }
    else if ((info_conn_ms[id-1].state == true) && (info_conn_ms[id-1].master == true))
    {
        uartTouch_setStateConnectMasterSlave(info_conn_ms[id-1].key, value);
        BLE_Mesh_nodeSendStateConnectMulti(value, info_conn_ms[id-1].key);
        vTaskDelay(200/portTICK_RATE_MS);
    }
    uartTouch_updateStateTouch(id, value);
}

void uartTouch_setStateConnectMulti(uint16_t key, uint8_t value)
{
    for (uint8_t i = 0; i < MAX_STATE_CONNECT_MULTI; i++)
    {
        if ((info_conn_multi[i].key == key) && (info_conn_multi[i].state == true)) uartTouch_sendSwitchState(i+1, value, false);
        vTaskDelay(10/portTICK_RATE_MS);
    }
}

void uartTouch_setStateConnectMasterSlave(uint16_t key, uint8_t value)
{
    for (uint8_t i = 0; i < MAX_STATE_CONNECT_MS; i++)
    {
        if ((info_conn_ms[i].key == key) && (info_conn_ms[i].state == true)) uartTouch_sendSwitchState(i+1, value, false);
        vTaskDelay(10/portTICK_RATE_MS);
    }
}

void uartTouch_resetAllStateSwitch()
{
    uartTouch_sendStateMode(2);
    vTaskDelay(20/portTICK_RATE_MS);
    uartTouch_sendLockTouch(0);
}

void uartTouch_updateButtonTouch(uint8_t id, uint8_t state)
{
    if (g_isMqttConnected == true)
    {
        MQTT_PublishSwitchState(id, state);
    }
}

void uartTouch_updateStateVoiceCmd()
{
    uint8_t state_sum = 0x10;

    for (uint8_t i = 0; i < NUM_SWITCH_TOUCH; i++)
    {
        if (g_switchState[i] == 1) OXII_SET_BIT(state_sum, i);
        else OXII_CLEAR_BIT(state_sum, i);
    }

    if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() && (s_proxy_conect_direct || s_mobile_join_mesh))
    {
        BLE_Mesh_nodeSendCmdToMobile(TID_CP_BT_SUM, state_sum, 1);
    }
    else if (g_isMqttConnected == true)
    {
        MQTT_PublishSwitchState(TID_CP_BT_SUM, state_sum);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        BLE_Mesh_sendOnOffUpdate(TID_UP_BT_SUM, state_sum, info_provision.adr_gateway);
    }
}

void uartTouch_updateButtonSum(uint8_t value)
{
    if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() && (s_proxy_conect_direct || s_mobile_join_mesh))
    {
        BLE_Mesh_nodeSendCmdToMobile(TID_CP_BT_SUM, value, 1);
    }
    else if (g_isMqttConnected == true)
    {
       MQTT_PublishSwitchState(TID_CP_BT_SUM, value);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        BLE_Mesh_sendOnOffUpdate(TID_UP_BT_SUM, value, info_provision.adr_gateway);
    }
}

void uartTouch_updateStateTouch(uint8_t id, uint8_t state)
{
    uint8_t val_sum = 0x00;
    
    if (BUTTON_VALID_SMARTHIZ(id)) OXII_SET_BIT(val_sum, (id+3));
    else return;

    if (state) OXII_SET_BIT(val_sum, (id-1));
    else OXII_CLEAR_BIT(val_sum, (id-1));

    if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() && (s_proxy_conect_direct || s_mobile_join_mesh))
    {
        BLE_Mesh_nodeSendCmdToMobile(TID_CP_BT_TOUCH, val_sum, 1);
    }
    else if (g_isMqttConnected == true)
    {
        MQTT_PublishSwitchState(TID_CP_BT_TOUCH, val_sum);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        BLE_Mesh_sendOnOffUpdate(TID_UP_BT_TOUCH, val_sum, info_provision.adr_gateway);
    }
}

void uartTouch_updateStateSwitch(uint8_t id, uint8_t state)
{
    if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() && (s_proxy_conect_direct || s_mobile_join_mesh))
    {
        BLE_Mesh_nodeSendCmdToMobile(id, state, 1);
    }
    else if (g_isMqttConnected == true)
    {
        MQTT_PublishSwitchState(id, state);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        BLE_Mesh_sendOnOffUpdate(id+4, state, info_provision.adr_gateway);
    }
}

void uartTouch_updateStateLockTouch(char* state)
{
    uint8_t state_number = atoi(state);
    if (g_isMqttConnected == true)
    {
        MQTT_PublishDataCommon(state, PROPERTY_CODE_LOCK_TOUCH);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        BLE_Mesh_nodeSendCmdToGateway(TID_UP_LOCK_TOUCH, state_number, 0);
    }
}

void uartTouch_updateStateMode(char* state)
{
    uint8_t state_number = atoi(state);
    if (g_isMqttConnected == true)
    {
        MQTT_PublishDataCommon(state, PROPERTY_CODE_STATE_MODE);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        BLE_Mesh_nodeSendCmdToGateway(TID_UP_STATE_MODE, state_number, 0);
    }
}

void uartTouch_updateEnergy(char* energy)
{
    uint16_t energy_number = atoi(energy);
    if (g_isMqttConnected == true)
    {
        MQTT_PublishDataCommon(energy, PROPERTY_CODE_ENERGY);
    }
    else if (info_active.checkBleMesh && bleMesh_inited && BLE_Mesh_checkNodeProvisioned() &&   \
        ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        // chưa xử lý
    }
}

void uartTouch_handleMcuToWifi(uint8_t* data_in)
{
    char* property = NULL;
    char* data = NULL;
    char* ptok = strtok((char*)data_in,",");

    if (ptok == NULL)
    {
        return;
    }
    property = ptok;
    ptok = strtok(NULL, ",");
    if (ptok == NULL)
    {
        return;
    }
    data = ptok;

    if (strcmp(property, PROPERTY_CODE_W_SWITCH) == 0)
    {
        char *id = NULL;
        char* state = NULL;
        ptok = strtok(data,":");
        if (ptok == NULL) return;
        id = ptok;
        ptok = strtok(NULL, ":");
        if (ptok == NULL) return;
        state = ptok;
        uint8_t id_int = (uint8_t)atoi(id);
        uint8_t state_int = (uint8_t)atoi(state);
        g_switchState[id_int - 1] = state_int;
        uartTouch_checkStateConnectMulti(id_int, state_int);
    }
    else if (strcmp(property, PROPERTY_CODE_BUTTON_TOUCH) == 0)
    {
        char *id = NULL;
        char* state = NULL;
        ptok = strtok(data,":");
        if (ptok == NULL) return;
        id = ptok;
        ptok = strtok(NULL, ":");
        if (ptok == NULL) return;
        state = ptok;
        uint8_t id_int = (uint8_t)atoi(id);
        uint8_t state_int = (uint8_t)atoi(state);
        g_switchState[id_int - 1] = state_int;
        uartTouch_updateButtonTouch(id_int, state_int);
    }
    else if (strcmp(property, PROPERTY_CODE_LOCK_TOUCH) == 0)
    {
        g_lockState = atoi(data);
        uartTouch_updateStateLockTouch(data);
    }
    else if (strcmp(property, PROPERTY_CODE_STATE_MODE) == 0)
    {
        g_stateMode = atoi(data);
        uartTouch_updateStateMode(data);
    }
    else if (strcmp(property, PROPERTY_CODE_ENERGY) == 0)
    {
        uint32_t pulse = atoi(data);
        if (checkRealTimeLocal()) 
        {
            uartTouch_sendConfirmEnergy(1);
            dataPowerMcu.pulse += pulse;
            dataPowerMcu.wh =  hlw8012_getEnergy_Ws(dataPowerMcu.pulse)/3600;
            FlashHandler_savePowerInStore();
            printf("pulse cnt: %u, wh: %u\n", dataPowerMcu.pulse, dataPowerMcu.wh);
            char wh_str[10]; 
            sprintf(wh_str,"%d",dataPowerMcu.wh);
            uartTouch_updateEnergy(wh_str);
        }
    } 
}

void uartTouch_handleHardResetCmd(uint8_t* data_in)
{
    GatewayConfig_hardResetInit();
}

void uartTouch_HandleMcuReset(uint8_t* data_in)
{
	uartTouch_sendMeassage("[MCU2_INFO,0,]");
}

void uartTouch_handleBslPassword(uint8_t* data_in)
{
    uint8_t bslPw[32];
    for (uint8_t i = 0; i < strlen((char*)data_in); i = i + 2)
    {
        bslPw[i/2] = DecodeCheckSum(data_in[i], data_in[i+1]);
    }
    bldMcu_handleGetBslPassword(bslPw, 32);
}

void uartTouch_handleFrameMcuTouch(uint8_t *data_rcv, uint16_t length)
{
    uint8_t *buf_data_in_touch = (uint8_t *)data_rcv;
    uint16_t i_touch = 0;

    uint8_t *ptr_arr_touch[MAX_NUM_STR_TOUCH] = {NULL, NULL};
    uint8_t num_ptr_touch = 0;

    if ((buf_data_in_touch[0] == '[') && (buf_data_in_touch[length - 1] == ']'))
    {
        ptr_arr_touch[num_ptr_touch] = buf_data_in_touch + 1; //bo qua '['
        while (i_touch < length)
        {
            if (buf_data_in_touch[i_touch] == ',')
            {

                num_ptr_touch++;
                if (num_ptr_touch == MAX_NUM_STR_TOUCH) break;

                buf_data_in_touch[i_touch] = '\0'; //','-> '\0'
                ptr_arr_touch[num_ptr_touch] = buf_data_in_touch + i_touch + 1;
            }
            i_touch++;
        }
        buf_data_in_touch[length - 1] = '\0';
        uint8_t num_cmd_touch = 0;

        for (num_cmd_touch = 0; num_cmd_touch < MAX_NUM_CMD_TOUCH; num_cmd_touch++)
        {
            if (strcmp((const char *)ptr_arr_touch[0], touch_cmd_user[num_cmd_touch].cmd_name) == 0)
            {
                touch_cmd_user[num_cmd_touch].ptr_fun(ptr_arr_touch[1]);
                break;
            }
        }
    }
}

static void UartTouch_rxTask(void *arg)
{
    uint8_t *dtmp_touch = (uint8_t *)malloc(RD_BUF_SIZE_TOUCH);
    uint16_t dataLen_touch = 0;

    while (1)
    {
        if (g_mcuTouchOtaRunning) 
        {
            vTaskDelay(100/portTICK_PERIOD_MS);
            continue;
        }
        int rxBytes_touch = uart_read_bytes(UART_NUM_TOUCH, dtmp_touch + dataLen_touch, 1, 1000/portTICK_RATE_MS);
        if (rxBytes_touch <= 0)
        {
            continue;
        }
        dataLen_touch += rxBytes_touch;
        // printf("%c", dtmp_touch[dataLen_touch - 1]);
        if (dtmp_touch[dataLen_touch - 1] == '\r' || dtmp_touch[dataLen_touch - 1] == '\n' || dtmp_touch[dataLen_touch - 1] == ']')
        {
            if (dataLen_touch > 3)
            {
                dtmp_touch[dataLen_touch] = '\0';
                log_info("receive %d byte : %s", dataLen_touch, dtmp_touch);
                if (dtmp_touch[dataLen_touch - 1] == ']')
                {
                    uartTouch_handleFrameMcuTouch(dtmp_touch, dataLen_touch);
                }
            }
            dataLen_touch = 0;
        }
    }
    free(dtmp_touch);
    vTaskDelete(NULL);
}

void Uart_Touch_Initialize()
{
    const uart_config_t uart_config_touch = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    uart_driver_install(UART_NUM_TOUCH, BUF_SIZE_TOUCH * 2, RD_BUF_SIZE_TOUCH * 2, 10, &s_uartQueue_touch, 0);
    uart_param_config(UART_NUM_TOUCH, &uart_config_touch);
    uart_set_pin(UART_NUM_TOUCH, TOUCH_TXD_PIN, TOUCH_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    xTaskCreatePinnedToCore(UartTouch_rxTask, "UartTouch_rxTask", 4*1024, (void *)CPU_CORE_1, 5, NULL, CPU_CORE_1);
}

/***********************************************/
