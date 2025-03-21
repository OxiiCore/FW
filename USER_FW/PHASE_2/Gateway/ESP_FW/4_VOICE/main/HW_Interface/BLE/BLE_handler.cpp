/**
 ******************************************************************************
 * @file    BLE_handler.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "BLE_handler.h"
#include "HTG_Utility.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_defs.h"
#include "esp_bt_main.h"
#include "esp_gatt_common_api.h"
#include "Wifi_handler.h"
#include "gateway_config.h"
#include "HttpHandler.h"
#include "FlashHandler.h"
#include "BleControl.h"
#include "SMT_Protocol.h"
#include "UartVoice.h"
#include "esp_ibeacon_api.h"
#include "gateway_config.h"
#include "wifi_repeater.h"
#include "timeCheck.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "BLE_HANDLER"

#ifndef DISABLE_LOG_ALL
#define BLE_LOG_INFO_ON
#endif

#ifdef BLE_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

// #define MAX_LEN_PROPERTY_CODE 20
#define MANUFACTURER_DATA_LEN 17
#define PREPARE_BUF_MAX_SIZE 1024

#define PROFILE_NUM 2
#define PROFILE_CONFIG_WIFI_APP_ID 0
#define PROFILE_BLE_CONTROL_APP_ID 1
#define MAX_INSTANCE_CHAR 3

/*------------------------- Service for config wifi -------------------------*/
// service
#define GATTS_SERVICE_UUID_CONFIG_WIFI 0x12AB
// character
#define GATTS_CHAR_UUID_WIFI_LIST 0xAB01
#define GATTS_CHAR_UUID_CONFIG_WIFI_COM 0xAB02
#define GATTS_NUM_HANDLE_CONFIG_WIFI 8

// define for other property attr
#define WIFI_LIST_CHAR_VAL_LEN_MAX 500
#define A_CHAR_VAL_MAX_LEN 100

/*---------------------------- Service for control ---------------------------*/
// service
#define GATTS_SERVICE_UUID_BLE_CONTROL 0x12AC
// character
#define GATTS_CHAR_UUID_BLE_CONTROL_COM 0xAC02
// #define GATTS_CHAR_UUID_PRO_W_SWITCH    0xAC05
// #define GATTS_CHAR_UUID_PRO_LOCK_TOUCH 0xAC06
#define GATTS_NUM_HANDLE_BLE_CONTROL 10

// define for other property attr
#define BLE_CONTROL_CHAR_VAL_LEN_MAX 500
#define B_CHAR_VAL_MAX_LEN 100

/*----------------------------------------------------------------------------*/
#define PRE_CMD_USE_WIFI "_UWF:"
#define PRE_CMD_HARD_RESET "_RST:"
#define PRE_CMD_USER_ID "_AID:"
#define PRE_CMD_LOCATION "_LOI:"
#define PRE_CMD_END "_END:"
#define PRE_CMD_USE_BLE "_UBL:"

#define END_OF_BLE_CONTROL_CMD 0x04
#define BEGIN_OF_BLE_CONTROL_CMD 0X01

#define END_OF_CMD 0x04
#define BEGIN_OF_CMD '_'
#define LEN_OF_PRE_CMD 5
#define PARAM_SEPARATE 0x06
#define START_PARAM_CHAR ':'

#define MAX_PARAM_NUM 10
#define NUM_OF_PRO 2

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool isWifiCofg;
extern bool isHardReset;
extern bool getInfoWifiMobileToEsp;
extern bool returnConfigWifi;
extern bool bleMesh_inited;
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint16_t Wifi_ListSsidLen;
extern uint32_t timeTurnOffBlinkLed;
extern dataInfoWifiRepeater_t infoWifiRepeater;
extern dataTimeoutDisconnect infoTimeoutDisconnect;
extern esp_ble_ibeacon_vendor_t vendor_config;
extern ComMode_t g_comMode;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef enum
{
    CHAR_INST_ID_BLEC_COM = 0,
    // CHAR_INST_ID_BLEC_W_SWITCH,
    // CHAR_INST_ID_BLEC_LOCK_TOUCH,
    CHAR_INST_ID_NUM,
} CharInstId_t;

typedef struct
{
    uint16_t char_handle;
    esp_bt_uuid_t char_uuid;
} gatts_char_inst;

typedef struct
{
    uint8_t *prepare_buf;
    int prepare_len;
} prepare_type_env_t;

// typedef struct bleProChar
// {
//     CharInstId_t instId;
//     uint16_t uuid;
//     esp_attr_value_t *val;
//     char proCode[MAX_LEN_PROPERTY_CODE];
// } BleProChar_t;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool s_isBleControlMode = false;
bool g_bleConfigConnected = false;
bool s_bleControlConnected = false;
bool s_bleConnectBlinkLedSwitch = false;
bool g_haveNewSsid = false;
bool confirmBleStart = false;
bool registered_configWifiService = false;
bool reAdv = false;
bool isAdvertisingStop = false;
bool isScanBeaconStop = true;
bool ble_inited = false;
bool isSensorActive = false;
char g_new_ssid[32], g_new_pwd[32];
uint8_t *wifi_list_char_str = NULL;
uint32_t lastWriteTranID;
esp_bd_addr_t cur_bda;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void gatts_profile_config_wifi_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);
static void gatts_profile_ble_control_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);
void exec_write_event_env(prepare_type_env_t *prepare_write_env, esp_ble_gatts_cb_param_t *param);
void processCmd(uint8_t *cmdLine, uint16_t cmdLineLen);
void writeToComCharEvent(uint8_t len, uint8_t *data);
void writeToBleControlComCharEvent(uint8_t len, uint8_t *data);

/*******************************************************************************
 * Declare Properties BLE
 ******************************************************************************/
/*-------------------------- Service for config wifi -------------------------*/
esp_attr_value_t wifi_list_char_val = {
    .attr_max_len = WIFI_LIST_CHAR_VAL_LEN_MAX,
    .attr_len = WIFI_LIST_CHAR_VAL_LEN_MAX,
    .attr_value = NULL,
};

uint8_t com_str[A_CHAR_VAL_MAX_LEN] = "no data";
esp_attr_value_t com_char_val = {
    .attr_max_len = A_CHAR_VAL_MAX_LEN,
    .attr_len = A_CHAR_VAL_MAX_LEN,
    .attr_value = com_str,
};

/*-------------------------- Service for control -----------------------------*/
uint8_t blecontrol_char_str[BLE_CONTROL_CHAR_VAL_LEN_MAX] = "no data";
esp_attr_value_t bleControl_char_val = {
    .attr_max_len = BLE_CONTROL_CHAR_VAL_LEN_MAX,
    .attr_len = sizeof(blecontrol_char_str),
    .attr_value = blecontrol_char_str,
};

uint8_t pro_wSwitch_char_str[B_CHAR_VAL_MAX_LEN] = "no data";
esp_attr_value_t pro_wSwitch_char_val = {
    .attr_max_len = B_CHAR_VAL_MAX_LEN,
    .attr_len = sizeof(pro_wSwitch_char_str),
    .attr_value = pro_wSwitch_char_str,
};

uint8_t pro_lockTouch_char_str[B_CHAR_VAL_MAX_LEN] = "no data";
esp_attr_value_t pro_lockTouch_char_val = {
    .attr_max_len = B_CHAR_VAL_MAX_LEN,
    .attr_len = sizeof(pro_lockTouch_char_str),
    .attr_value = pro_lockTouch_char_str,
};

/*----------------------------------------------------------------------------*/
struct gatts_profile_inst
{
    esp_gatts_cb_t gatts_cb;
    uint16_t gatts_if;
    uint16_t app_id;
    uint16_t conn_id;
    uint16_t service_handle;
    esp_gatt_srvc_id_t service_id;
    gatts_char_inst charInsts[MAX_INSTANCE_CHAR];
    uint8_t numberOfChar;
    esp_gatt_perm_t perm;
    esp_gatt_char_prop_t property;
    uint16_t descr_handle;
    esp_bt_uuid_t descr_uuid;
};

// const BleProChar_t proChars[NUM_OF_PRO] =
// {
//     {
//         CHAR_INST_ID_BLEC_W_SWITCH,
//         GATTS_CHAR_UUID_PRO_W_SWITCH,
//         &pro_wSwitch_char_val,
//         PROPERTY_CODE_W_SWITCH
//     },
//     {
//         CHAR_INST_ID_BLEC_LOCK_TOUCH,
//         GATTS_CHAR_UUID_PRO_LOCK_TOUCH,
//         &pro_lockTouch_char_val,
//         PROPERTY_CODE_LOCK_TOUCH
//     }
// };

#ifdef CONFIG_SET_RAW_ADV_DATA
    static uint8_t raw_adv_data[] = {
        0x02, 0x01, 0x06,
        0x02, 0x0a, 0xeb, 0x03, 0x03, 0xab, 0xcd};
    static uint8_t raw_scan_rsp_data[] = {
        0x0f, 0x09, 0x45, 0x53, 0x50, 0x5f, 0x47, 0x41, 0x54, 0x54, 0x53, 0x5f, 0x44,
        0x45, 0x4d, 0x4f};
#else /*CONFIG_SET_RAW_ADV_DATA*/
    static uint8_t config_wifi_service_uuid128[32] = {
        /* LSB <--------------------------------------------------------------------------------> MSB */
        //first uuid, 16bit, [12],[13] is the value
        0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0xAB, 0x12, 0x00, 0x00,
        //second uuid, 32bit, [12], [13], [14], [15] is the value
        0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0xAC, 0x12, 0x00, 0x00};

    static uint8_t ble_control_service_uuid128[32] = {
        /* LSB <--------------------------------------------------------------------------------> MSB */
        //first uuid, 16bit, [12],[13] is the value
        0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0xAC, 0x12, 0x00, 0x00,
        //second uuid, 32bit, [12], [13], [14], [15] is the value
        0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0xAB, 0x02, 0x00, 0x00};

    static uint8_t smt_manufacturer[MANUFACTURER_DATA_LEN] = {0x00};

    static esp_ble_adv_data_t config_wifi_adv_data = {
        .set_scan_rsp = false,
        .include_name = true,
        .include_txpower = true,
        .min_interval = 0x20,
        .max_interval = 0x40,
        .appearance = 0x00,
        .manufacturer_len = 0,
        .p_manufacturer_data = NULL,
        .service_data_len = 0,
        .p_service_data = NULL,
        .service_uuid_len = 32,
        .p_service_uuid = config_wifi_service_uuid128,
        .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
    };
    static esp_ble_adv_data_t ble_control_adv_data = {
        .set_scan_rsp = false,
        .include_name = true,
        .include_txpower = true,
        .min_interval = 0x20,
        .max_interval = 0x40,
        .appearance = 0x00,
        .manufacturer_len = 1,   //MANUFACTURER_DATA_LEN,
        .p_manufacturer_data = &smt_manufacturer[0],
        .service_data_len = 0,
        .p_service_data = NULL,
        .service_uuid_len = 16,
        .p_service_uuid = ble_control_service_uuid128,
        .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
    };
#endif /*CONFIG_SET_RAW_ADV_DATA*/

/* One gatt-based profile one app_id and one gatts_if, this array will store the gatts_if returned by ESP_GATTS_REG_EVT */
static struct gatts_profile_inst gl_profile_tab[PROFILE_NUM] = {
    [PROFILE_CONFIG_WIFI_APP_ID] = {
        .gatts_cb = gatts_profile_config_wifi_event_handler,
        .gatts_if = ESP_GATT_IF_NONE,                           /* Not get the gatt_if, so initial is ESP_GATT_IF_NONE */
    },
    [PROFILE_BLE_CONTROL_APP_ID] = {
        .gatts_cb = gatts_profile_ble_control_event_handler,    /* This demo does not implement, similar as profile A */
        .gatts_if = ESP_GATT_IF_NONE,                           /* Not get the gatt_if, so initial is ESP_GATT_IF_NONE */
    }
};

static prepare_type_env_t a_prepare_write_env;
static prepare_type_env_t b_prepare_write_env;

static esp_ble_adv_params_t ble_adv_params = {
    .adv_int_min = 0x20,
    .adv_int_max = 0x40,
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY
};
static esp_ble_scan_params_t ble_scan_params = {
    .scan_type              = BLE_SCAN_TYPE_PASSIVE,
    .own_addr_type          = BLE_ADDR_TYPE_PUBLIC,
    .scan_filter_policy     = BLE_SCAN_FILTER_ALLOW_ALL,
    .scan_interval          = 0x20,
    .scan_window            = 0x10,
    .scan_duplicate         = BLE_SCAN_DUPLICATE_DISABLE
};

/*******************************************************************************
 * BLE Event
 ******************************************************************************/
static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    esp_err_t err;
    switch (event)
    {
        case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
            if(param->adv_data_cmpl.status == ESP_BT_STATUS_SUCCESS)
            {
                log_info("set adv successfully\n");
                esp_ble_gap_start_advertising(&ble_adv_params);
            }
            else
            {
                log_error("set adv fail\n");
            }
            break;
        case ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT:
            log_info("Set param complete\n");
            break;
        case ESP_GAP_BLE_SCAN_RESULT_EVT:
            if (param->scan_rst.search_evt == ESP_GAP_SEARCH_INQ_RES_EVT)
            {
                esp_eddystone_result_t eddystone_res;
                memset(&eddystone_res, 0, sizeof(eddystone_res));
                esp_err_t ret = esp_eddystone_decode(param->scan_rst.ble_adv, param->scan_rst.adv_data_len, &eddystone_res);
                if (ret) 
                {
                    // error:The received data is not an eddystone frame packet or a correct eddystone frame packet.
                    // just return
                } 
                else 
                {   
                    // The received adv data is a correct eddystone frame packet.
                    // Here, we get the eddystone infomation in eddystone_res, we can use the data in res to do other things.
                    // For example, just print them:
                    // log_warning("--------Eddystone Found----------");
                    // esp_log_buffer_hex("BLE_HANDLER: Device address:", param->scan_rst.bda, ESP_BD_ADDR_LEN);
                    // log_info("RSSI of packet:%d dbm", param->scan_rst.rssi);
                    // esp_eddystone_show_inform(&eddystone_res);
                }
            }
            break;
        case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
            if(param->adv_data_raw_cmpl.status == ESP_BT_STATUS_SUCCESS)
            {
                log_info("set adv raw successfully\n");
                esp_ble_gap_start_advertising(&ble_adv_params);
            }
            else
            {
                log_error("set adv raw fail\n");
            }
            break;
        case ESP_GAP_BLE_SCAN_RSP_DATA_RAW_SET_COMPLETE_EVT:
            esp_ble_gap_start_advertising(&ble_adv_params);
            break;
        case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
            // advertising start complete event to indicate advertising start successfully or failed
            if (param->adv_start_cmpl.status != ESP_BT_STATUS_SUCCESS)
            {
                log_error("Advertising start failed\n");
            } 
            else
            {
                log_info("Advertising start ok\n");
                isAdvertisingStop = false;
            }
            break;
        case ESP_GAP_BLE_SCAN_START_COMPLETE_EVT:
            if((err = param->scan_start_cmpl.status) != ESP_BT_STATUS_SUCCESS) 
            {
                log_error("Scan start failed: %s\n", esp_err_to_name(err));
            }
            else 
            {
                log_info("Start scanning\n");
                isScanBeaconStop = false;
            }
            break;
        case ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT:
            if (param->adv_stop_cmpl.status != ESP_BT_STATUS_SUCCESS)
            {
                log_error("Advertising stop failed\n");
            }
            else
            {
                log_info("Stop adv successfully\n");
                isAdvertisingStop = true;
            }
            break;
        case ESP_GAP_BLE_SCAN_STOP_COMPLETE_EVT:
            if((err = param->scan_stop_cmpl.status) != ESP_BT_STATUS_SUCCESS) 
            {
                log_error("Scan stop failed: %s\n", esp_err_to_name(err));
            }
            else 
            {
                log_info("Stop scan successfully\n");
                isScanBeaconStop = true;
            }
            break;
        case ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT:
            // log_info("update connetion params status = %d, min_int = %d, max_int = %d,conn_int = %d,latency = %d, timeout = %d", param->update_conn_params.status,
            //                                                                                                                     param->update_conn_params.min_int,
            //                                                                                                                     param->update_conn_params.max_int,
            //                                                                                                                     param->update_conn_params.conn_int,
            //                                                                                                                     param->update_conn_params.latency,
            //                                                                                                                     param->update_conn_params.timeout);
            break;
        default:
            break;
    }
}

void exec_write_event_env(prepare_type_env_t *prepare_write_env, esp_ble_gatts_cb_param_t *param)
{
    if (param->exec_write.exec_write_flag == ESP_GATT_PREP_WRITE_EXEC)
    {
        esp_log_buffer_hex(TAG, prepare_write_env->prepare_buf, prepare_write_env->prepare_len);
    }
    else
    {
        log_info("ESP_GATT_PREP_WRITE_CANCEL");
    }
    if (prepare_write_env->prepare_buf)
    {
        free(prepare_write_env->prepare_buf);
        prepare_write_env->prepare_buf = NULL;
    }
    prepare_write_env->prepare_len = 0;
}

static void gatts_profile_config_wifi_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    switch (event)
    {
        case ESP_GATTS_REG_EVT:
            log_info("A:REGISTER_APP_EVT, status %d, app_id %d\n", param->reg.status, param->reg.app_id);
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_id.is_primary = true;
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_id.id.inst_id = 0x00;
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_id.id.uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_id.id.uuid.uuid.uuid16 = GATTS_SERVICE_UUID_CONFIG_WIFI;
#ifdef CONFIG_SET_RAW_ADV_DATA
            esp_ble_gap_config_adv_data_raw(raw_adv_data, sizeof(raw_adv_data));
            esp_ble_gap_config_scan_rsp_data_raw(raw_scan_rsp_data, sizeof(raw_scan_rsp_data));
#else /*CONFIG_SET_RAW_ADV_DATA*/
            esp_ble_gap_config_adv_data(&config_wifi_adv_data);
#endif /*CONFIG_SET_RAW_ADV_DATA*/
            esp_ble_gatts_create_service(gatts_if, &gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_id, GATTS_NUM_HANDLE_CONFIG_WIFI);
            break;
        case ESP_GATTS_READ_EVT:
        {
            log_info("A:GATT_READ_EVT");
            break;
        }
        case ESP_GATTS_WRITE_EVT:
        {
            // log_info( "GATT_WRITE_EVT, conn_id %d, trans_id %d, handle %d\n", param->write.conn_id, param->write.trans_id, param->write.handle);
            log_info("A:GATT_WRITE_EVT, value len %d, value %s\n", param->write.len, (char*)param->write.value);
            if (param->write.handle == gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[1].char_handle)
            {
                writeToComCharEvent(param->write.len, param->write.value);
            }
            break;
        }
        case ESP_GATTS_EXEC_WRITE_EVT:
            log_info("A:ESP_GATTS_EXEC_WRITE_EVT");
            esp_ble_gatts_send_response(gatts_if, param->write.conn_id, param->write.trans_id, ESP_GATT_OK, NULL);
            exec_write_event_env(&a_prepare_write_env, param);
            break;
        case ESP_GATTS_MTU_EVT:
        case ESP_GATTS_CONF_EVT:
        case ESP_GATTS_UNREG_EVT:
            break;
        case ESP_GATTS_CREATE_EVT:
            log_info("A:CREATE_SERVICE_EVT, status %d,  service_handle %d\n", param->create.status, param->create.service_handle);
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_handle = param->create.service_handle;
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[0].char_uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[0].char_uuid.uuid.uuid16 = GATTS_CHAR_UUID_WIFI_LIST;
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[1].char_uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[1].char_uuid.uuid.uuid16 = GATTS_CHAR_UUID_CONFIG_WIFI_COM;
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].numberOfChar = 2;

            esp_ble_gatts_start_service(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_handle);
            esp_attr_control_t testAttrControl;
            testAttrControl.auto_rsp = ESP_GATT_AUTO_RSP;

            // add wifi list char
            esp_ble_gatts_add_char(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_handle, 
                                    &gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[0].char_uuid,
                                    ESP_GATT_PERM_READ, ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY, 
                                    &wifi_list_char_val, 
                                    &testAttrControl);
            // add com char
            esp_ble_gatts_add_char(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_handle, 
                                    &gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[1].char_uuid, 
                                    ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                                    ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE_NR | ESP_GATT_CHAR_PROP_BIT_NOTIFY, 
                                    &com_char_val, 
                                    &testAttrControl);
            // add descriptor for com char
            // gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].descr_uuid.len = ESP_UUID_LEN_16;
            // gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].descr_uuid.uuid.uuid16 = ESP_GATT_UUID_CHAR_CLIENT_CONFIG;
            // esp_ble_gatts_add_char_descr(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_handle, 
            //                                 &gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].descr_uuid, 
            //                                 ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, 
            //                                 NULL, 
            //                                 NULL);
            break;
        case ESP_GATTS_ADD_INCL_SRVC_EVT:
            break;
        case ESP_GATTS_ADD_CHAR_EVT:
        {
            log_info("A:ADD_CHAR_EVT, status %d,  attr_handle %d, service_handle %d\n", param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
            if (param->add_char.status)
            {
                break;
            }
            for (int i = 0; i < gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].numberOfChar; i++)
            {
                if (param->add_char.char_uuid.uuid.uuid16 == gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[i].char_uuid.uuid.uuid16)
                {
                    gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[i].char_handle = param->add_char.attr_handle;
                    if (gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[i].char_uuid.uuid.uuid16 == GATTS_CHAR_UUID_CONFIG_WIFI_COM)
                    {
                        // gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].descr_uuid.len = ESP_UUID_LEN_16;
                        // gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].descr_uuid.uuid.uuid16 = ESP_GATT_UUID_CHAR_CLIENT_CONFIG;
                        // esp_ble_gatts_add_char_descr(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_handle, 
                        //                                 &gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].descr_uuid,
                        //                                 ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, 
                        //                                 NULL, 
                        //                                 NULL);
                    }
                    if (i == (gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].numberOfChar -1))
                    {
                        // không xử lý
                    }
                }
            }

            uint16_t length = 0;
            const uint8_t *prf_char;
            esp_ble_gatts_get_attr_value(param->add_char.attr_handle, &length, &prf_char);
            
            // log_info("A:the gatts demo char length = %x\n", length);
            // for (int i = 0; i < length; i++) {
            //     log_info( "prf_char[%x] =%x\n", i, prf_char[i]);
            // }
            // esp_ble_gatts_add_char_descr(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].service_handle, 
            //                                 &gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].descr_uuid,
            //                                 ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, 
            //                                 NULL, 
            //                                 NULL);
            break;
        }
        case ESP_GATTS_ADD_CHAR_DESCR_EVT:
            log_info("A:ADD_DESCR_EVT, status %d, attr_handle %d, service_handle %d\n", param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
            break;
        case ESP_GATTS_DELETE_EVT:
            break;
        case ESP_GATTS_START_EVT:
            log_info("A:SERVICE_START_EVT, status %d, service_handle %d\n", param->start.status, param->start.service_handle);
            break;
        case ESP_GATTS_STOP_EVT:
            break;
        case ESP_GATTS_CONNECT_EVT:
        {
            log_info("A: ESP_GATTS_CONNECT_EVT, conn_id %d, remote %02x:%02x:%02x:%02x:%02x:%02x\n", param->connect.conn_id,
                                                                                                    param->connect.remote_bda[0], 
                                                                                                    param->connect.remote_bda[1], 
                                                                                                    param->connect.remote_bda[2],
                                                                                                    param->connect.remote_bda[3], 
                                                                                                    param->connect.remote_bda[4], 
                                                                                                    param->connect.remote_bda[5]);
            if(s_isBleControlMode && !isWifiCofg) break;
            esp_ble_conn_update_params_t conn_params;
            memcpy(conn_params.bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));

            /* For the IOS system, please reference the apple official documents about the ble connection parameters restrictions. */
            conn_params.latency = 0;
            conn_params.max_int = 0x50; // max_int = 0x50*1.25ms = 100ms
            conn_params.min_int = 0x30; // min_int = 0x30*1.25ms = 60ms
            conn_params.timeout = 400;  // timeout = 400*10ms = 4000ms
            
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].conn_id = param->connect.conn_id;
            //start sent the update connection parameters to the peer device.
            esp_ble_gap_update_conn_params(&conn_params);
            g_bleConfigConnected = true;
            break;
        }
        case ESP_GATTS_DISCONNECT_EVT:
            log_info("A: ESP_GATTS_DISCONNECT_EVT");
            g_bleConfigConnected = false;
            if(!isWifiCofg) break;
            esp_ble_gap_start_advertising(&ble_adv_params);
            break;
        case ESP_GATTS_OPEN_EVT:
        case ESP_GATTS_CANCEL_OPEN_EVT:
        case ESP_GATTS_CLOSE_EVT:
        case ESP_GATTS_LISTEN_EVT:
        case ESP_GATTS_CONGEST_EVT:
        default:
            break;
    }
}

static void gatts_profile_ble_control_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    switch (event)
    {
        case ESP_GATTS_REG_EVT:
            log_info("B:REGISTER_APP_EVT, status %d, app_id %d\n", param->reg.status, param->reg.app_id);
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id.is_primary = true;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id.id.inst_id = 0x00;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id.id.uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id.id.uuid.uuid.uuid16 = GATTS_SERVICE_UUID_BLE_CONTROL;
            // esp_ble_gap_config_adv_data(&ble_control_adv_data);
            // BLE_beaconSetBeacon(20,50);
            esp_ble_gatts_create_service(gatts_if, &gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id, GATTS_NUM_HANDLE_BLE_CONTROL);
            break;
        case ESP_GATTS_READ_EVT:
        {
            log_info("B:GATT_READ_EVT");
            break;
        }
        case ESP_GATTS_WRITE_EVT:
        {
            log_info("B:GATT_WRITE_EVT, value len %d, value %s\n", param->write.len, (char *)param->write.value);
            if (param->write.handle == gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[CHAR_INST_ID_BLEC_COM].char_handle)
            {
                writeToBleControlComCharEvent(param->write.len, param->write.value);
            }
            break;
        }
        case ESP_GATTS_EXEC_WRITE_EVT:
            log_info("B:ESP_GATTS_EXEC_WRITE_EVT");
            esp_ble_gatts_send_response(gatts_if, param->write.conn_id, param->write.trans_id, ESP_GATT_OK, NULL);
            exec_write_event_env(&b_prepare_write_env, param);
            break;
        case ESP_GATTS_MTU_EVT:
            log_info("B:ESP_GATTS_MTU_EVT, MTU %d", param->mtu.mtu);
            break;
        case ESP_GATTS_UNREG_EVT:
            break;
        case ESP_GATTS_CREATE_EVT:
            log_info("B:CREATE_SERVICE_EVT, status %d,  service_handle %d\n", param->create.status, param->create.service_handle);
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle = param->create.service_handle;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].numberOfChar = CHAR_INST_ID_NUM;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[CHAR_INST_ID_BLEC_COM].char_uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[CHAR_INST_ID_BLEC_COM].char_uuid.uuid.uuid16 = GATTS_CHAR_UUID_BLE_CONTROL_COM;

            esp_ble_gatts_start_service(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle);
            esp_attr_control_t testAttrControl;
            testAttrControl.auto_rsp = ESP_GATT_AUTO_RSP;

            // add com char
            esp_ble_gatts_add_char(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle, 
                                    &gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[CHAR_INST_ID_BLEC_COM].char_uuid,
                                    ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, 
                                    ESP_GATT_CHAR_PROP_BIT_READ /*| ESP_GATT_CHAR_PROP_BIT_WRITE*/ | ESP_GATT_CHAR_PROP_BIT_NOTIFY | ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
                                    &bleControl_char_val, 
                                    &testAttrControl);

            // for (uint8_t i = 0; i < NUM_OF_PRO; i++)
            // {
            //     gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[proChars[i].instId].char_uuid.len = ESP_UUID_LEN_16;
            //     gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[proChars[i].instId].char_uuid.uuid.uuid16 = proChars[i].uuid;
            //     esp_ble_gatts_add_char(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle, 
            //                             &gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[proChars[i].instId].char_uuid,
            //                             ESP_GATT_PERM_READ, 
            //                             ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY, 
            //                             proChars[i].val, 
            //                             &testAttrControl);
            // }
            break;
        case ESP_GATTS_ADD_INCL_SRVC_EVT:
            break;
        case ESP_GATTS_ADD_CHAR_EVT:
            log_info("B:ADD_CHAR_EVT, status %d,  attr_handle %d, service_handle %d\n", param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
            if (param->add_char.status)
            {
                break;
            }
            for (uint8_t i = 0; i < gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].numberOfChar; ++i)
            {
                if (param->add_char.char_uuid.uuid.uuid16 == gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[i].char_uuid.uuid.uuid16)
                {
                    gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[i].char_handle = param->add_char.attr_handle;
                    if(i == (gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].numberOfChar -1))
                    {
                        // printf("init ble control done!\n");
                        // uartVoice_needUpdateAllParam();
                    }
                }
            }
            break;
        case ESP_GATTS_ADD_CHAR_DESCR_EVT:
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].descr_handle = param->add_char_descr.attr_handle;
            log_info("B:ADD_DESCR_EVT, status %d, attr_handle %d, service_handle %d\n", param->add_char_descr.status, param->add_char_descr.attr_handle, param->add_char_descr.service_handle);
            break;
        case ESP_GATTS_DELETE_EVT:
            break;
        case ESP_GATTS_START_EVT:
            log_info("B:SERVICE_START_EVT, status %d, service_handle %d\n", param->start.status, param->start.service_handle);
            break;
        case ESP_GATTS_STOP_EVT:
            break;
        case ESP_GATTS_CONNECT_EVT:
            log_info("B: ESP_GATTS_CONNECT_EVT, conn_id %d, remote %02x:%02x:%02x:%02x:%02x:%02x\n", param->connect.conn_id,
                                                                                                    param->connect.remote_bda[0], 
                                                                                                    param->connect.remote_bda[1], 
                                                                                                    param->connect.remote_bda[2],
                                                                                                    param->connect.remote_bda[3], 
                                                                                                    param->connect.remote_bda[4], 
                                                                                                    param->connect.remote_bda[5]);
            timeTurnOffBlinkLed = 0;
            s_bleConnectBlinkLedSwitch = true;
            uartVoice_sendMeassage(LED_SWITCH_BLINK_ON);
            if(isWifiCofg) break;
            
            esp_ble_conn_update_params_t conn_params;
            memcpy(conn_params.bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));
            memcpy(cur_bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));

            /* For the IOS system, please reference the apple official documents about the ble connection parameters restrictions. */
            conn_params.latency = 0;
            conn_params.max_int = 24; // max_int = 0x50*1.25ms = 100ms
            conn_params.min_int = 12; // min_int = 0x30*1.25ms = 60ms
            conn_params.timeout = 400;  // timeout = 400*10ms = 4000ms

            //start sent the update connection parameters to the peer device.
            esp_ble_gap_update_conn_params(&conn_params);
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].conn_id = param->connect.conn_id;
            // if (g_comMode == COM_MODE_BLE)
            // {
                s_bleControlConnected = true;
            // }
            break;
        case ESP_GATTS_CONF_EVT:
            log_info("B:ESP_GATTS_CONF_EVT status %d attr_handle %d", param->conf.status, param->conf.handle);
            if (param->conf.status != ESP_GATT_OK)
            {
                esp_log_buffer_hex(TAG, param->conf.value, param->conf.len);
            }
            break;
        case ESP_GATTS_DISCONNECT_EVT:
            s_bleConnectBlinkLedSwitch = false;
            uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
            s_bleControlConnected = false;
            log_info("B: ESP_GATTS_DISCONNECT_EVT");
            if(isWifiCofg) break;
            esp_ble_gap_start_advertising(&ble_adv_params);
            break;
        case ESP_GATTS_SET_ATTR_VAL_EVT:
        {
            log_info("B: ESP_GATTS_SET_ATTR_EVT: status %d attr_handle %d", param->set_attr_val.status, param->set_attr_val.attr_handle);
            char bufAttr[100] = "";
            const uint8_t* pAttr; uint16_t len;
            esp_ble_gatts_get_attr_value(param->set_attr_val.attr_handle, &len, &pAttr);
            memcpy(bufAttr, pAttr, len);
            bufAttr[len] = '\0';
            printf("get attr: %s\n",bufAttr);
            break;
        }
        case ESP_GATTS_OPEN_EVT:
        case ESP_GATTS_CANCEL_OPEN_EVT:
        case ESP_GATTS_CLOSE_EVT:
        case ESP_GATTS_LISTEN_EVT:
        case ESP_GATTS_CONGEST_EVT:
        default:
            break;
    }
}

static void gatts_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    /* If event is register event, store the gatts_if for each profile */
    if (event == ESP_GATTS_REG_EVT)
    {
        if (param->reg.status == ESP_GATT_OK)
        {
            gl_profile_tab[param->reg.app_id].gatts_if = gatts_if;
        }
        else
        {
            log_error("Reg app failed, app_id %04x, status %d\n", param->reg.app_id, param->reg.status);
            return;
        }
    }

    /* If the gatts_if equal to profile A, call profile A cb handler,
     * so here call each profile's callback */
    do
    {
        for (uint8_t idx = 0; idx < PROFILE_NUM; idx++)
        {
            if ((gatts_if == ESP_GATT_IF_NONE) || /* ESP_GATT_IF_NONE, not specify a certain gatt_if, need to call every profile cb function */ (gatts_if == gl_profile_tab[idx].gatts_if))
            {
                if (gl_profile_tab[idx].gatts_cb)
                {
                    gl_profile_tab[idx].gatts_cb(event, gatts_if, param);
                }
            }
        }
    } 
    while (0);
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void BLE_init()
{
    if (bleMesh_inited) 
    {
        printf("Ble Mesh Inited, Return...\n");
        return;
    }

    log_info(" Init Bluetooth \n");

    esp_err_t ret;
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret)
    {
        log_error("%s initialize controller failed: %s\n", __func__, esp_err_to_name(ret));
        return;
    }
    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret)
    {
        log_error("%s enable controller failed: %s\n", __func__, esp_err_to_name(ret));
        return;
    }
    ret = esp_bluedroid_init();
    if (ret)
    {
        log_error("%s init bluetooth failed\n", __func__);
        return;
    }
    ret = esp_bluedroid_enable();
    if (ret)
    {
        log_error("%s enable bluetooth failed\n", __func__);
        return;
    }

    esp_ble_gatts_register_callback(gatts_event_handler);
    esp_ble_gap_register_callback(gap_event_handler);
    // esp_ble_gap_set_scan_params(&ble_scan_params);
    esp_err_t local_mtu_ret = esp_ble_gatt_set_local_mtu(500);
    if (local_mtu_ret)
    {
        log_error("set local  MTU failed, error code = %x", local_mtu_ret);
    }

    char name[35] = "SMT-";
    strcat(name, g_product_Id);
    printf("BLE Name: %s\n", name);
    esp_ble_gap_set_device_name(name);
    ble_inited = true;
}

void BLE_start()
{
    if (!ble_inited)
    {
        BLE_init();
    }
    
    if(!registered_configWifiService)
    {
        wifi_list_char_val.attr_len = Wifi_ListSsidLen;
        wifi_list_char_val.attr_value = wifi_list_char_str;
        ble_adv_params.adv_type = ADV_TYPE_IND;
        esp_ble_gatts_app_register(PROFILE_CONFIG_WIFI_APP_ID);
        registered_configWifiService = true;
    }
    else
    {
        // BLE_setNewListWifi(wifiList, wifiListLen);
        printf("change advertising data config wifi\n");
        esp_ble_gap_config_adv_data(&config_wifi_adv_data);
    }
    confirmBleStart = true;
}

void BLE_StopBLE()
{
    log_info("Stop BLE");
    esp_err_t ret;
    esp_ble_gatts_close(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].gatts_if, gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].conn_id);

    ret = esp_bluedroid_disable();
    log_info("esp_bluedroid_disable done");
    if (ret)
    {
        log_error("%s esp_bluedroid_disable failed\n", __func__);
        return;
    }
    
    log_info("esp_bluedroid_deinit");
    ret = esp_bluedroid_deinit();
    if (ret)
    {
        log_error("%s esp_bluedroid_deinit failed\n", __func__);
        return;
    }
}

void BLE_releaseBle()
{
    if (ble_inited) 
    {
        esp_bluedroid_disable();
        esp_bluedroid_deinit();
    }
    esp_bt_controller_disable();
    esp_bt_controller_deinit();
    esp_bt_mem_release(ESP_BT_MODE_BTDM);
    ble_inited = false;
    s_bleControlConnected = false;
    g_bleConfigConnected = false;
    registered_configWifiService = false;
    printf("release ble done\n");
}

void BLE_getMesParamIndex(uint8_t *cmdLine, uint16_t cmdLineLen, uint16_t *indexList, uint8_t *indexNum)
{
    for (uint8_t i = 0; i < cmdLineLen; i++)
    {
        if ((cmdLine[i] == START_PARAM_CHAR) && (*indexNum == 0))
        {
            indexList[*indexNum] = i + 1;
            *indexNum += 1;
        }
        if ((cmdLine[i] == PARAM_SEPARATE) && (*indexNum > 0))
        {
            indexList[*indexNum] = i + 1;
            *indexNum += 1;
            if (*indexNum >= MAX_PARAM_NUM)
            {
                return;
            }
        }
    }
}

void BLE_startBleControlMode()
{
    if (!s_isBleControlMode)
    {
        if (!ble_inited)
        {
            BLE_init();
        }
        s_isBleControlMode = true;
        esp_ble_gatts_app_register(PROFILE_BLE_CONTROL_APP_ID);
    }
    else
    {
        printf("ble control mode inited\n");
    }
}

void processCmd(uint8_t *cmdLine, uint16_t cmdLineLen)
{
    log_info("....new command line \n");
    uint16_t paramIndexList[MAX_PARAM_NUM];
    uint8_t paramIndexNum = 0;
    BLE_getMesParamIndex(cmdLine, cmdLineLen, paramIndexList, &paramIndexNum);
    if (paramIndexNum == 0)
    {
        log_error("command have no param");
        return;
    }
    char cmdTypeStr[LEN_OF_PRE_CMD + 1];
    if (paramIndexList[0] > (LEN_OF_PRE_CMD + 1))
    {
        log_error("command type str too long");
        return;
    }
    memcpy(cmdTypeStr, cmdLine, paramIndexList[0]);
    cmdTypeStr[paramIndexList[0]] = 0;
    if (strncmp(PRE_CMD_USE_WIFI, cmdTypeStr, paramIndexList[0]) == 0)
    {
        if (isHardReset)
        {
            log_warning("hard reset is running");
            return;
        }
        if (paramIndexNum != 2)
        {
            log_error("wifi password message, syntax error");
            return;
        }
        memcpy(g_new_ssid, cmdLine + paramIndexList[0], (paramIndexList[1] - paramIndexList[0] - 1));
        g_new_ssid[paramIndexList[1] - paramIndexList[0] - 1] = '\0';
        memcpy(g_new_pwd, cmdLine + paramIndexList[1], (cmdLineLen - paramIndexList[1]));
        g_new_pwd[cmdLineLen - paramIndexList[1]] = '\0';
        if(isWifiCofg || returnConfigWifi || infoWifiRepeater.checkFactoryDefault || infoTimeoutDisconnect.confirmTimeoutDisconnect)
        {
            getInfoWifiMobileToEsp = true;
            g_haveNewSsid = true;
            // g_comMode = COM_MODE_WIFI;
            // FlashHandler_saveComMode();
        }
    }
    else if (strncmp(PRE_CMD_USER_ID, cmdTypeStr, paramIndexList[0]) == 0)
    {
        if (paramIndexNum != 1)
        {
            log_error("user id message, syntax error");
            return;
        }
        char userId[100];
        memcpy(userId, cmdLine + paramIndexList[0], (cmdLineLen - paramIndexList[0]));
        userId[cmdLineLen - paramIndexList[0]] = '\0';
        GatewayConfig_haveUserInfo(userId);
    }
    else if (strncmp(PRE_CMD_HARD_RESET, cmdTypeStr, paramIndexList[0]) == 0)
    {
        if (!isHardReset)
        {
            log_warning("hard reset invalid");
            return;
        }
        if (paramIndexNum != 1)
        {
            log_error("hard reset message, syntax error");
            return;
        }
        char hardReset[100];
        memcpy(hardReset, cmdLine + paramIndexList[0], (cmdLineLen - paramIndexList[0]));
        hardReset[cmdLineLen - paramIndexList[0]] = '\0';
        GatewayConfig_hardResetInfo(hardReset);
    }
    // else if (strncmp(PRE_CMD_LOCATION, cmdTypeStr, paramIndexList[0]) == 0)
    // {
    //     if (paramIndexNum != 2)
    //     {
    //         log_error("locaiton message, syntax error");
    //         return;
    //     }
    //     char latStr[15], lonStr[15];
    //     memcpy(latStr, cmdLine + paramIndexList[0], (paramIndexList[1] - paramIndexList[0] - 1));
    //     latStr[paramIndexList[1] - paramIndexList[0] - 1] = '\0';
    //     memcpy(lonStr, cmdLine + paramIndexList[1], (cmdLineLen - paramIndexList[1]));
    //     lonStr[cmdLineLen - paramIndexList[1]] = '\0';
    //     log_info("new locaiton %s , %s", latStr, lonStr);
    //     Http_sendDeviceLocation(latStr, lonStr);
    // }
    else if (strncmp(PRE_CMD_END, cmdTypeStr, paramIndexList[0]) == 0)
    {
        if (isHardReset) 
        {
            GatewayConfig_receivedHardResetDone();
            return;
        }
        GatewayConfig_receivedBleDone();
    }
    // else if (strncmp(PRE_CMD_USE_BLE, cmdTypeStr, paramIndexList[0]) == 0)
    // {
    //     BLE_startBleControlMode();
    //     BLE_sentToMobile(BLE_MES_BLE_CONTROL_MODE_OK);
    //     g_comMode = COM_MODE_BLE;
    //     FlashHandler_saveComMode();
    // }
}

// void BLE_setPropertyData(const char *pcode, const char *pdata)
// {
//     if(!ble_inited) return;
//     esp_err_t errRc;
//     for (uint8_t i = 0; i < NUM_OF_PRO; i++)
//     {
//         if (strcmp(pcode, proChars[i].proCode) == 0)    //ghi vao character tuong ung propertyCode
//         {
//             errRc = esp_ble_gatts_set_attr_value(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[proChars[i].instId].char_handle, strlen(pdata), (uint8_t *)pdata);
//             if (errRc != ESP_OK)
//             {
//                 log_error("set attr value false  rc=%d %s", errRc, Utils_errorToString(errRc));
//             }
//             else{
//                 log_info("set attr value ok  %s", pcode);
//             }
//             char notifyStr[20];
//             sprintf(notifyStr, "{\"id\":\"%04X\"}", proChars[i].uuid);  //notify vao char com, noi dung chua id character can update
//             BLE_sendToBleControlChar(notifyStr);                        //notify cho client to update character
//             return;
//         }
//     }
//     log_error("property code not found: %s", pcode);
// }

void BLE_setNewListWifi(uint8_t* list, uint16_t len)
{
    esp_err_t errRc;
    errRc = esp_ble_gatts_set_attr_value(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[0].char_handle, len, (uint8_t *)list);
    if (errRc != ESP_OK)
    {
        log_error("set attr list wifi value false  rc=%d %s", errRc, Utils_errorToString(errRc));
    }
    else
    {
        log_info("set attr list wifi value ok");
    }
}

void BLE_sentToMobile(const char *sentMes)
{
    if(!ble_inited) return;
    esp_err_t errRc = esp_ble_gatts_send_indicate(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].gatts_if, gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].conn_id, gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[1].char_handle, strlen(sentMes), (uint8_t *)sentMes, false);

    if (errRc != ESP_OK)
    {
        log_error("<< esp_ble_gatts_send_indicate: rc=%d %s", errRc, Utils_errorToString(errRc));
    }
    else
    {
        log_info("sent notify ok: %s", sentMes);
    }
}

void BLE_sendToBleControlChar(const char *sentMes)
{
    if(!ble_inited) return;
    if (!s_bleControlConnected && !g_bleConfigConnected)
    {
        return;
    }

    esp_err_t errRc = esp_ble_gatts_send_indicate(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].gatts_if, gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].conn_id, gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[CHAR_INST_ID_BLEC_COM].char_handle, strlen(sentMes), (uint8_t *)sentMes, false);

    if (errRc != ESP_OK)
    {
        log_error("<< esp_ble_gatts_send_indicate: rc=%d %s", errRc, Utils_errorToString(errRc));
    }
    else
    {
        log_info("sent to ble control char ok:%s", sentMes);
    }
}

void writeToComCharEvent(uint8_t len, uint8_t *data)
{
    // BLE_handler::sentToMobile("hello");
    static uint8_t cmdLine[100];
    static uint8_t cmdLineLen = 0;
    if (cmdLineLen == 0 && data[0] != BEGIN_OF_CMD)
    {
        return;
    }
    memcpy(cmdLine + cmdLineLen, data, len);
    cmdLineLen += len;
    log_info("data end: %x", data[len - 1]);
    if (data[len - 1] == END_OF_CMD)
    {
        processCmd(cmdLine, cmdLineLen - 1); // data không bao gồm ký tự kết thúc bản tin
        cmdLineLen = 0;
    }
}

void writeToBleControlComCharEvent(uint8_t len, uint8_t *data)
{
    // BLE_handler::sentToMobile("hello");
    static char cmdLine[200];
    static uint8_t cmdLineLen = 0;
    if (cmdLineLen == 0 && data[0] != BEGIN_OF_BLE_CONTROL_CMD)
    {
        return;
    }
    memcpy(cmdLine + cmdLineLen, data, len);
    cmdLineLen += len;
    if (data[len - 1] == END_OF_BLE_CONTROL_CMD)
    {
        cmdLine[cmdLineLen - 1] = '\0';
        log_info("Ble control message: %s", cmdLine + 1);
        BLEC_processMess(cmdLine + 1);
        cmdLineLen = 0;
    }
}

void BLE_reAdvertising()
{ 
    if(!ble_inited)
    {
        printf("wait BLE init...\n");
        return;
    } 
    reAdv = true;
    esp_ble_gap_stop_advertising();
    vTaskDelay(1000/portTICK_PERIOD_MS);
    char name[35] = "SMT-";
    strcat(name, g_product_Id);
    if (isHardReset) strcat(name, "-RS");
    printf("BLE Name: %s\n", name);
    esp_ble_gap_set_device_name(name);
    esp_ble_gap_config_adv_data(&config_wifi_adv_data);
}

void BLE_beaconSetBeacon(uint16_t major, uint16_t minor)
{
    if(!ble_inited)
    {
        printf("wait BLE init...\n");
        return;
    } 
    esp_ble_ibeacon_t ibeacon_adv_data;
    vendor_config.major = ENDIAN_CHANGE_U16(major);
    vendor_config.minor = ENDIAN_CHANGE_U16(minor);
    esp_err_t status = esp_ble_config_ibeacon_data (&vendor_config, &ibeacon_adv_data);
    if (status == ESP_OK)
    {
        esp_ble_gap_config_adv_data_raw((uint8_t*)&ibeacon_adv_data, sizeof(ibeacon_adv_data));
        log_info("IBEACON: Config iBeacon data %d - %d\n", major, minor);
    }
    else 
    {
        log_error("IBEACON: Config iBeacon data failed: %s\n", esp_err_to_name(status));
    }
}

void BLE_advWhenHaveConnect(bool isHaveWifi)
{
    if(!ble_inited)
    {
        printf("wait BLE init...\n");
        return;
    } 
    if(isHaveWifi)
    {
        log_warning("stop ble adv when connect");
        esp_ble_gap_stop_advertising();
    }
    else
    {
        log_warning("start ble adv when disconnect");
        ble_adv_params.adv_type = ADV_TYPE_IND;
        smt_manufacturer[0] = isHaveWifi;
        esp_ble_gap_config_adv_data(&ble_control_adv_data);
    }
}

void BLE_sendInfoWhenBleStart()
{
    log_info("send confirm blufi when have list wifi");
    MQTT_PublishDataCommon( "1", PROPERTY_CODE_UPDATE_BLUFI);
}

void BLE_startModeHardReset()
{
    BLE_startBleControlMode();
    BLE_start();
    BLE_reAdvertising();
}

void BLE_scanBeaconStart()
{ 
    esp_ble_gap_start_scanning(0);
}

void BLE_scanBeaconStop()
{ 
    esp_ble_gap_stop_scanning();
}

// void BLE_sensorActive(bool state)
// {
//     if (state) {
//         isSensorActive = true;
//         log_warning("Enable sensor mode");
//     }
//     else {
//         char data[100] = "";
//         isSensorActive = false;
//         log_warning("Disable sensor mode");
//         sprintf(data, "{\"SN\":\"%s\",\"Total\":0,\"Info\":[],\"Type\":[],\"e\":%d}", g_product_Id, isSensorActive);
//         MQTT_PublishDataCommon(data, PROPERTY_SENSOR_SCANNER);
//     }
// }

// void BLE_sendInfoSensor()
// {
//     char info_sensor[1000] = "";
//     sprintf(info_sensor, "{\"SN\":\"%s\",\"Total\":3,\"Info\":[{\"MAC\":[\"bc572900e162\",\"bc5729022580\",\"bc572901f79c\"],\"Type\":[1,2,3]}],\"e\":%d}", g_product_Id, isSensorActive);
//     MQTT_PublishDataCommon(info_sensor, PROPERTY_SENSOR_SCANNER);
// }

// void BLE_sendDataSensor()
// {
//     char data_sensor[1000] = "";
//     sprintf(data_sensor, "{\"SN\":\"%s\",\"MAC\":\"bc572900e162\",\"Type\":1,\"d\":[{\"temp\":27.34,\"humi\":54.46}]}", g_product_Id);
//     MQTT_PublishDataCommon(data_sensor, PROPERTY_SENSOR_DATA);
// }

/***********************************************/
