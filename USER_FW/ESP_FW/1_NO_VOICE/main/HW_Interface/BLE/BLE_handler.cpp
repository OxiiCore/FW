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
#include "esp_bt_main.h"
#include "esp_gatt_common_api.h"
#include "UART_Handler.h"
#include "Wifi_handler.h"
#include "gateway_config.h"
#include "HttpHandler.h"
#include "FlashHandler.h"
#include "BleControl.h"
#include "MKP_W_Protocol.h"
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

#define MAX_LEN_PROPERTY_CODE 20
#define TEST_DEVICE_NAME DEVICE_NAME
#define TEST_MANUFACTURER_DATA_LEN 17
#define PREPARE_BUF_MAX_SIZE 1024

#define PROFILE_NUM 2
#define PROFILE_A_APP_ID 0
#define PROFILE_BLE_CONTROL_APP_ID 1
#define MAX_INSTANCE_CHAR 3

/*------------------------- Service for config wifi -------------------------*/
//service
#define GATTS_SERVICE_UUID_TEST_A 0x12AB
//character
#define GATTS_CHAR_UUID_WIFI_LIST 0xAB01
#define GATTS_CHAR_UUID_COM 0xAB02
#define GATTS_DESCR_UUID_TEST_A 0x3333

#define GATTS_NUM_HANDLE_TEST_A 8
//define for other property attr
#define WIFI_LIST_CHAR_VAL_LEN_MAX 500
#define COM_CHAR_VAL_MAX_LEN 100

/*---------------------------- Service for control ---------------------------*/
//service
#define GATTS_SERVICE_UUID_BLE_CONTROL 0x12AC
//character
<<<<<<< HEAD
#define GATTS_CHAR_UUID_CONTROL_LIST        0xAB01
#define GATTS_CHAR_UUID_BLE_CONTROL_COM     0xAC02

#define GATTS_NUM_HANDLE_BLE_CONTROL        8
=======
#define GATTS_CHAR_UUID_BLE_CONTROL_COM 0xAC02
#define GATTS_CHAR_UUID_PRO_W_SWITCH    0xAC05
#define GATTS_CHAR_UUID_PRO_LOCK_TOUCH 0xAC06

#define GATTS_DESCR_UUID_TEST_B 0x2222
#define GATTS_NUM_HANDLE_TEST_B 10
>>>>>>> parent of ea105209 (edit ble)
//define for other property attr
#define BLE_CONTROL_CHAR_VAL_LEN_MAX 500
#define MAX_LEN_IO_CHAR 100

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
extern bool g_enTest;
extern bool isWifiCofg;
extern bool getInfoWifiMobileToEsp;
extern bool returnConfigWifi;
extern bool isHardReset;
extern bool advertising_special;
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint16_t Wifi_ListSsidLen;
extern uint32_t timeTurnOffBlinkLed;
extern dataInfoWifiRepeater_t infoWifiRepeater;
extern dataTimeoutDisconnect infoTimeoutDisconnect;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
typedef struct
{
    uint16_t char_handle;
    esp_bt_uuid_t char_uuid;
} gatts_char_inst;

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

typedef struct
{
    uint8_t *prepare_buf;
    int prepare_len;
} prepare_type_env_t;

<<<<<<< HEAD
=======
typedef enum
{
    CHAR_INST_ID_BLEC_COM = 0,
    CHAR_INST_ID_BLEC_W_SWITCH,
    CHAR_INST_ID_BLEC_LOCK_TOUCH,
   
    CHAR_INST_ID_NUM,
} CharInstId_t;

typedef struct bleProChar
{
    CharInstId_t instId;
    uint16_t uuid;
    esp_attr_value_t *val;
    char proCode[MAX_LEN_PROPERTY_CODE];
} BleProChar_t;

>>>>>>> parent of ea105209 (edit ble)
/*******************************************************************************
 * Variables
 ******************************************************************************/
bool registeredConfigService = false;
bool registeredControlService = false;
bool s_bleConfigConnected = false;
bool s_bleControlConnected = false;
bool s_bleConnectBlinkLedSwitch = false;
bool g_haveNewSsid = false;
bool confirmBleStart = false;
bool ble_inited = false;
char g_new_ssid[32], g_new_pwd[32];
<<<<<<< HEAD
uint8_t *wifi_list_char_str = NULL;
=======
uint8_t *wifi_list_char_str = NULL;     //chuyen sang malloc de vao config wifi moi cap phat
uint32_t lastWriteTranID;
>>>>>>> parent of ea105209 (edit ble)
ComMode_t g_comMode = COM_MODE_WIFI_BLE;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void gatts_profile_a_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);
static void gatts_profile_ble_control_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);
static void esp_gap_cb(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param);
void processCmd(uint8_t *cmdLine, uint16_t cmdLineLen);
void example_exec_write_event_env(prepare_type_env_t *prepare_write_env, esp_ble_gatts_cb_param_t *param);
void writeToComCharEvent(uint8_t len, uint8_t *data);
void writeToBleControlComCharEvent(uint8_t len, uint8_t *data);
void BLE_setNewListWifi(uint8_t* list, uint16_t len);

/*******************************************************************************
 * Declare Properties BLE
 ******************************************************************************/
/*-------------------------- Service for config wifi -------------------------*/
esp_attr_value_t wifi_list_char_val =
{
    .attr_max_len = WIFI_LIST_CHAR_VAL_LEN_MAX,
    .attr_len = WIFI_LIST_CHAR_VAL_LEN_MAX,
    .attr_value = NULL,
};

uint8_t com_str[COM_CHAR_VAL_MAX_LEN] = "no data";
esp_attr_value_t com_char_val =
{
    .attr_max_len = COM_CHAR_VAL_MAX_LEN,
    .attr_len = COM_CHAR_VAL_MAX_LEN,
    .attr_value = com_str,
};

/*-------------------------- Service for control -----------------------------*/
uint8_t ble_control_char_str[BLE_CONTROL_CHAR_VAL_LEN_MAX] = "no data";
esp_attr_value_t ble_control_char_val =
{
    .attr_max_len = BLE_CONTROL_CHAR_VAL_LEN_MAX,
<<<<<<< HEAD
    .attr_len = sizeof(ble_control_char_str),
    .attr_value = ble_control_char_str,
=======
    .attr_len = sizeof(blecontrol_char_str),
    .attr_value = blecontrol_char_str,
};

uint8_t pro_wSwitch_char_str[MAX_LEN_IO_CHAR] = "no data";
esp_attr_value_t pro_wSwitch_char_val =
{
    .attr_max_len = MAX_LEN_IO_CHAR,
    .attr_len = sizeof(pro_wSwitch_char_str),
    .attr_value = pro_wSwitch_char_str,
};

uint8_t pro_lockTouch_char_str[MAX_LEN_IO_CHAR] = "no data";
esp_attr_value_t pro_lockTouch_char_val =
{
    .attr_max_len = MAX_LEN_IO_CHAR,
    .attr_len = sizeof(pro_lockTouch_char_str),
    .attr_value = pro_lockTouch_char_str,
>>>>>>> parent of ea105209 (edit ble)
};

/*----------------------------------------------------------------------------*/
#ifdef CONFIG_SET_RAW_ADV_DATA
    static uint8_t raw_adv_data[] = {
        0x02, 0x01, 0x06,
        0x02, 0x0a, 0xeb, 0x03, 0x03, 0xab, 0xcd};
    static uint8_t raw_scan_rsp_data[] = {
        0x0f, 0x09, 0x45, 0x53, 0x50, 0x5f, 0x47, 0x41, 0x54, 0x54, 0x53, 0x5f, 0x44,
        0x45, 0x4d, 0x4f};
#else /* CONFIG_SET_RAW_ADV_DATA */
    static uint8_t config_service_uuid128[32] = {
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

<<<<<<< HEAD
    static uint8_t oxii_special_service_uuid128[16] = {
        /* LSB <--------------------------------------------------------------------------------> MSB */
        //first uuid, 16bit, [12],[13] is the value
        0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0xAD, 0x12, 0x00, 0x00};

    static uint8_t manufacturer_default[MANUFACTURER_DATA_LEN] = {0x00};
=======
    static uint8_t test_manufacturer[TEST_MANUFACTURER_DATA_LEN] = {0x00};
>>>>>>> parent of ea105209 (edit ble)
    
    static esp_ble_adv_data_t config_adv_data = {
        .set_scan_rsp = false,
        .include_name = true,
        .include_txpower = true,
        .min_interval = 80,
        .max_interval = 160,
        .appearance = 0x00,
        .manufacturer_len = 0,
        .p_manufacturer_data = NULL,
        .service_data_len = 0,
        .p_service_data = NULL,
        .service_uuid_len = 32,
        .p_service_uuid = config_service_uuid128,
        .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
    };
    static esp_ble_adv_data_t bleControl_adv_data = {
        .set_scan_rsp = false,
        .include_name = true,
        .include_txpower = true,
        .min_interval = 80,
        .max_interval = 160,
        .appearance = 0x00,
        .manufacturer_len = 1,   //TEST_MANUFACTURER_DATA_LEN,
        .p_manufacturer_data = &test_manufacturer[0],
        .service_data_len = 0,
        .p_service_data = NULL,
        .service_uuid_len = 16,
        .p_service_uuid = ble_control_service_uuid128,
        .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
    };
    static esp_ble_adv_data_t oxii_special_adv_data = {
        .set_scan_rsp = false,
        .include_name = true,
        .include_txpower = true,
        .min_interval = 80,
        .max_interval = 160,
        .appearance = 0x00,
        .manufacturer_len = 0,
        .p_manufacturer_data = NULL,
        .service_data_len = 0,
        .p_service_data = NULL,
        .service_uuid_len = 16,
        .p_service_uuid = oxii_special_service_uuid128,
        .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
    };
#endif /* CONFIG_SET_RAW_ADV_DATA */

/* One gatt-based profile one app_id and one gatts_if, this array will store the gatts_if returned by ESP_GATTS_REG_EVT */
static struct gatts_profile_inst gl_profile_tab[PROFILE_NUM] = {
    [PROFILE_A_APP_ID] = {
        .gatts_cb = gatts_profile_a_event_handler,
        .gatts_if = ESP_GATT_IF_NONE, /* Not get the gatt_if, so initial is ESP_GATT_IF_NONE */
    },
    [PROFILE_BLE_CONTROL_APP_ID] = {
        .gatts_cb = gatts_profile_ble_control_event_handler, /* This demo does not implement, similar as profile A */
        .gatts_if = ESP_GATT_IF_NONE,                        /* Not get the gatt_if, so initial is ESP_GATT_IF_NONE */
    }
};

static prepare_type_env_t a_prepare_write_env;
static prepare_type_env_t b_prepare_write_env;
static esp_ble_adv_params_t test_adv_params;
static esp_ble_adv_params_t ble_adv_params = {
<<<<<<< HEAD
    .adv_int_min        = 80,
    .adv_int_max        = 160,
    .adv_type           = ADV_TYPE_IND,
=======
    .adv_int_min        = 0x20,
    .adv_int_max        = 0x40,
    .adv_type           = ADV_TYPE_NONCONN_IND,
>>>>>>> parent of ea105209 (edit ble)
    .own_addr_type      = BLE_ADDR_TYPE_PUBLIC,
    .channel_map        = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

/*******************************************************************************
 * BLE Event
 ******************************************************************************/
static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    switch (event)
    {
    case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
        if(param->adv_data_cmpl.status == ESP_BT_STATUS_SUCCESS)
        {
            log_info("set adv successfully\n");
            esp_ble_gap_start_advertising(&test_adv_params);
        }
        else{
            log_error("set adv fail\n");
        }
        break;
    case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
         if(param->adv_data_raw_cmpl.status == ESP_BT_STATUS_SUCCESS)
        {
            log_info("set adv raw successfully\n");
            esp_ble_gap_start_advertising(&test_adv_params);
        }
        else{
            log_error("set adv raw fail\n");
        }
        break;
    case ESP_GAP_BLE_SCAN_RSP_DATA_RAW_SET_COMPLETE_EVT:
        esp_ble_gap_start_advertising(&test_adv_params);
        break;
    case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
        //advertising start complete event to indicate advertising start successfully or failed
        if (param->adv_start_cmpl.status != ESP_BT_STATUS_SUCCESS)
        {
            log_error("Advertising start failed\n");
        } 
        else{
            log_info("Advertising start ok\n");
            // if(g_enTest && reAdv)
            // {
            //     reAdv = false;
            //     char buf[50];
            //     sprintf(buf,"[BLE_NAME,SMT-%s,]",g_product_Id);
            //     UART_sendRightNow(buf);
            // }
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
        }
        break;
    case ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT:
        log_info("update connetion params status = %d, min_int = %d, max_int = %d,conn_int = %d,latency = %d, timeout = %d",
                 param->update_conn_params.status,
                 param->update_conn_params.min_int,
                 param->update_conn_params.max_int,
                 param->update_conn_params.conn_int,
                 param->update_conn_params.latency,
                 param->update_conn_params.timeout);
        break;
    default:
        break;
    }
}

void example_exec_write_event_env(prepare_type_env_t *prepare_write_env, esp_ble_gatts_cb_param_t *param)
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

static void gatts_profile_a_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    switch (event)
    {
    case ESP_GATTS_REG_EVT:
        log_info("A:REGISTER_APP_EVT, status %d, app_id %d\n", param->reg.status, param->reg.app_id);
        gl_profile_tab[PROFILE_A_APP_ID].service_id.is_primary = true;
        gl_profile_tab[PROFILE_A_APP_ID].service_id.id.inst_id = 0x00;
        gl_profile_tab[PROFILE_A_APP_ID].service_id.id.uuid.len = ESP_UUID_LEN_16;
        gl_profile_tab[PROFILE_A_APP_ID].service_id.id.uuid.uuid.uuid16 = GATTS_SERVICE_UUID_TEST_A;
        //esp_ble_gap_set_device_name(TEST_DEVICE_NAME);

#ifdef CONFIG_SET_RAW_ADV_DATA
        esp_ble_gap_config_adv_data_raw(raw_adv_data, sizeof(raw_adv_data));
        esp_ble_gap_config_scan_rsp_data_raw(raw_scan_rsp_data, sizeof(raw_scan_rsp_data));
#else
        esp_ble_gap_config_adv_data(&config_adv_data);
#endif
        esp_ble_gatts_create_service(gatts_if, &gl_profile_tab[PROFILE_A_APP_ID].service_id, GATTS_NUM_HANDLE_TEST_A);
        break;
    case ESP_GATTS_READ_EVT:
    {
        log_info("A:GATT_READ_EVT");
        break;
    }
    case ESP_GATTS_WRITE_EVT:
    {
        // log_info( "GATT_WRITE_EVT, conn_id %d, trans_id %d, handle %d\n", param->write.conn_id, param->write.trans_id, param->write.handle);
        log_warning("A:GATT_WRITE_EVT, value len %d, value %s\n", param->write.len, (char *)param->write.value);

        if (param->write.handle == gl_profile_tab[PROFILE_A_APP_ID].charInsts[1].char_handle)
        {
            writeToComCharEvent(param->write.len, param->write.value);
        }
        break;
    }
    case ESP_GATTS_EXEC_WRITE_EVT:
        log_info("A:ESP_GATTS_EXEC_WRITE_EVT");
        esp_ble_gatts_send_response(gatts_if, param->write.conn_id, param->write.trans_id, ESP_GATT_OK, NULL);
        example_exec_write_event_env(&a_prepare_write_env, param);

        break;
    case ESP_GATTS_MTU_EVT:
    case ESP_GATTS_CONF_EVT:
    case ESP_GATTS_UNREG_EVT:
        break;
    case ESP_GATTS_CREATE_EVT:
        log_info("A:CREATE_SERVICE_EVT, status %d,  service_handle %d\n", param->create.status, param->create.service_handle);
        gl_profile_tab[PROFILE_A_APP_ID].service_handle = param->create.service_handle;
        gl_profile_tab[PROFILE_A_APP_ID].charInsts[0].char_uuid.len = ESP_UUID_LEN_16;
        gl_profile_tab[PROFILE_A_APP_ID].charInsts[0].char_uuid.uuid.uuid16 = GATTS_CHAR_UUID_WIFI_LIST;

        gl_profile_tab[PROFILE_A_APP_ID].charInsts[1].char_uuid.len = ESP_UUID_LEN_16;
        gl_profile_tab[PROFILE_A_APP_ID].charInsts[1].char_uuid.uuid.uuid16 = GATTS_CHAR_UUID_COM;

        gl_profile_tab[PROFILE_A_APP_ID].numberOfChar = 2;

        esp_ble_gatts_start_service(gl_profile_tab[PROFILE_A_APP_ID].service_handle);

        esp_attr_control_t testAttrControl;
        testAttrControl.auto_rsp = ESP_GATT_AUTO_RSP;
        // add wifi list char
        esp_ble_gatts_add_char(gl_profile_tab[PROFILE_A_APP_ID].service_handle, &gl_profile_tab[PROFILE_A_APP_ID].charInsts[0].char_uuid,
                               ESP_GATT_PERM_READ,
                               ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
                               &wifi_list_char_val, &testAttrControl);
        // add com char
        esp_ble_gatts_add_char(gl_profile_tab[PROFILE_A_APP_ID].service_handle, &gl_profile_tab[PROFILE_A_APP_ID].charInsts[1].char_uuid,
                               ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                               ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE_NR | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
                               &com_char_val, &testAttrControl);
        // add descriptor for com char
        // gl_profile_tab[PROFILE_A_APP_ID].descr_uuid.len = ESP_UUID_LEN_16;
        // gl_profile_tab[PROFILE_A_APP_ID].descr_uuid.uuid.uuid16 = ESP_GATT_UUID_CHAR_CLIENT_CONFIG;
        // esp_ble_gatts_add_char_descr(gl_profile_tab[PROFILE_A_APP_ID].service_handle, &gl_profile_tab[PROFILE_A_APP_ID].descr_uuid,
        //                                         ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, NULL, NULL);


        break;
    case ESP_GATTS_ADD_INCL_SRVC_EVT:
        break;
    case ESP_GATTS_ADD_CHAR_EVT:
    {
        uint16_t length = 0;
        const uint8_t *prf_char;

        log_info("A:ADD_CHAR_EVT, status %d,  attr_handle %d, service_handle %d\n",
                 param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
        if (param->add_char.status)
            break;
<<<<<<< HEAD
        case ESP_GATTS_READ_EVT:
            log_warning("config_wifi: ESP_GATTS_READ_EVT");
            break;
        case ESP_GATTS_WRITE_EVT:
            log_warning("config_wifi: GATT_WRITE_EVT, value len %d, value %s\n", param->write.len, (char *)param->write.value);
            if (param->write.handle == gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[1].char_handle)
=======
        for (int i = 0; i < gl_profile_tab[PROFILE_A_APP_ID].numberOfChar; i++)
        {
            if (param->add_char.char_uuid.uuid.uuid16 == gl_profile_tab[PROFILE_A_APP_ID].charInsts[i].char_uuid.uuid.uuid16)
>>>>>>> parent of ea105209 (edit ble)
            {
                gl_profile_tab[PROFILE_A_APP_ID].charInsts[i].char_handle = param->add_char.attr_handle;
                if (gl_profile_tab[PROFILE_A_APP_ID].charInsts[i].char_uuid.uuid.uuid16 == GATTS_CHAR_UUID_COM)
                {
                    // gl_profile_tab[PROFILE_A_APP_ID].descr_uuid.len = ESP_UUID_LEN_16;
                    // gl_profile_tab[PROFILE_A_APP_ID].descr_uuid.uuid.uuid16 = ESP_GATT_UUID_CHAR_CLIENT_CONFIG;
                    // esp_ble_gatts_add_char_descr(gl_profile_tab[PROFILE_A_APP_ID].service_handle, &gl_profile_tab[PROFILE_A_APP_ID].descr_uuid,
                    //                             ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, NULL, NULL);
                }
                 if(i == (gl_profile_tab[PROFILE_A_APP_ID].numberOfChar -1))
                {
                    // if(g_enTest)
                    // {
                    //     char name[35] = "SMT-";
                    //     strcat(name, g_product_Id);
                    //     char buf[60] = "";
                    //     sprintf(buf,"[BLE_NAME,%s,]",name);
                    //     UART_sendRightNow(buf);
                    // }
                }
            }
<<<<<<< HEAD
            
            esp_ble_gatts_get_attr_value(param->add_char.attr_handle, &length_config_wifi, &prf_char_config_wifi);
            break;
        case ESP_GATTS_ADD_CHAR_DESCR_EVT:
            log_info("config_wifi: ESP_GATTS_ADD_CHAR_DESCR_EVT, status %d, attr_handle %d, service_handle %d\n",
                            param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
            break;
        case ESP_GATTS_DELETE_EVT:
            break;
        case ESP_GATTS_START_EVT:
            log_info("config_wifi: ESP_GATTS_START_EVT, status %d, service_handle %d\n",
                                        param->start.status, param->start.service_handle);
            break;
        case ESP_GATTS_STOP_EVT:
            break;
        case ESP_GATTS_CONNECT_EVT:
        {
            if(registeredControlService && !isWifiCofg) break;
            esp_ble_conn_update_params_t conn_params;
            memcpy(conn_params.bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));
            /* For the IOS system, please reference the apple official documents about the ble connection parameters restrictions. */
            conn_params.latency = 0;
            conn_params.max_int = 0x50; // max_int = 0x50*1.25ms = 100ms
            conn_params.min_int = 0x30; // min_int = 0x30*1.25ms = 60ms
            conn_params.timeout = 400;  // timeout = 400*10ms = 4000ms
            log_warning("config_wifi: ESP_GATTS_CONNECT_EVT, conn_id %d, remote %02x:%02x:%02x:%02x:%02x:%02x\n", param->connect.conn_id,
                                                                                                                param->connect.remote_bda[0], 
                                                                                                                param->connect.remote_bda[1], 
                                                                                                                param->connect.remote_bda[2],
                                                                                                                param->connect.remote_bda[3], 
                                                                                                                param->connect.remote_bda[4], 
                                                                                                                param->connect.remote_bda[5]);
            gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].conn_id = param->connect.conn_id;
            //start sent the update connection parameters to the peer device.
            esp_ble_gap_update_conn_params(&conn_params);

            s_bleConfigConnected = true;
            break;
        }
        case ESP_GATTS_DISCONNECT_EVT:
            log_warning("config_wifi: ESP_GATTS_DISCONNECT_EVT");
            s_bleConfigConnected = false;
            if(!isWifiCofg) break;
            esp_ble_gap_start_advertising(&ble_adv_params);
            break;
        case ESP_GATTS_OPEN_EVT:
            break;
        case ESP_GATTS_CANCEL_OPEN_EVT:
            break;
        case ESP_GATTS_CLOSE_EVT:
            break;
        case ESP_GATTS_LISTEN_EVT:
            break;
        case ESP_GATTS_CONGEST_EVT:
            break;
        default:
            break;
=======
        }

        

        esp_ble_gatts_get_attr_value(param->add_char.attr_handle, &length, &prf_char);
        
        log_info("A:the gatts demo char length = %x\n", length);
        // for (int i = 0; i < length; i++) {
        //     log_info( "prf_char[%x] =%x\n", i, prf_char[i]);
        // }
        // esp_ble_gatts_add_char_descr(gl_profile_tab[PROFILE_A_APP_ID].service_handle, &gl_profile_tab[PROFILE_A_APP_ID].descr_uuid,
        //                              ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, NULL, NULL);
        break;
    }
    case ESP_GATTS_ADD_CHAR_DESCR_EVT:
        log_info("A:ADD_DESCR_EVT, status %d, attr_handle %d, service_handle %d\n",
                 param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
        break;
    case ESP_GATTS_DELETE_EVT:
        break;
    case ESP_GATTS_START_EVT:
        log_info("A:SERVICE_START_EVT, status %d, service_handle %d\n",
                 param->start.status, param->start.service_handle);
        break;
    case ESP_GATTS_STOP_EVT:
        break;
    case ESP_GATTS_CONNECT_EVT:
    {
        if(s_isBleControlMode && !isWifiCofg) break;
        esp_ble_conn_update_params_t conn_params;
        memcpy(conn_params.bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));
        /* For the IOS system, please reference the apple official documents about the ble connection parameters restrictions. */
        conn_params.latency = 0;
        conn_params.max_int = 0x50; // max_int = 0x50*1.25ms = 100ms
        conn_params.min_int = 0x30; // min_int = 0x30*1.25ms = 60ms
        conn_params.timeout = 400;  // timeout = 400*10ms = 4000ms
        log_info("A: ESP_GATTS_CONNECT_EVT, conn_id %d, remote %02x:%02x:%02x:%02x:%02x:%02x:, is_conn \n",
                 param->connect.conn_id,
                 param->connect.remote_bda[0], param->connect.remote_bda[1], param->connect.remote_bda[2],
                 param->connect.remote_bda[3], param->connect.remote_bda[4], param->connect.remote_bda[5]);
        gl_profile_tab[PROFILE_A_APP_ID].conn_id = param->connect.conn_id;
        //start sent the update connection parameters to the peer device.
        esp_ble_gap_update_conn_params(&conn_params);

        g_bleConfigConnected = true;

        break;
    }
    case ESP_GATTS_DISCONNECT_EVT:
        log_info("A: ESP_GATTS_DISCONNECT_EVT");
        g_bleConfigConnected = false;
        if(!isWifiCofg) break;
        esp_ble_gap_start_advertising(&test_adv_params);

        break;
    case ESP_GATTS_OPEN_EVT:
    case ESP_GATTS_CANCEL_OPEN_EVT:
    case ESP_GATTS_CLOSE_EVT:
    case ESP_GATTS_LISTEN_EVT:
    case ESP_GATTS_CONGEST_EVT:
    default:
        break;
>>>>>>> parent of ea105209 (edit ble)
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

        // esp_ble_gap_config_adv_data(&bleControl_adv_data);
        // BLE_beaconSetBeacon(20,50);
        esp_ble_gatts_create_service(gatts_if, &gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id, GATTS_NUM_HANDLE_TEST_B);
        break;
    case ESP_GATTS_READ_EVT:
    {
        log_info("B:GATT_READ_EVT");
        break;
    }
    case ESP_GATTS_WRITE_EVT:
    {
        log_warning("B:GATT_WRITE_EVT, value len %d, value %s\n", param->write.len, (char *)param->write.value);

        if (param->write.handle == gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[CHAR_INST_ID_BLEC_COM].char_handle)
        {
<<<<<<< HEAD
            log_warning("ble_control: ESP_GATTS_READ_EVT");
            break;
=======
            writeToBleControlComCharEvent(param->write.len, param->write.value);
>>>>>>> parent of ea105209 (edit ble)
        }
        break;
    }
    case ESP_GATTS_EXEC_WRITE_EVT:
        log_info("B:ESP_GATTS_EXEC_WRITE_EVT");
        esp_ble_gatts_send_response(gatts_if, param->write.conn_id, param->write.trans_id, ESP_GATT_OK, NULL);
        example_exec_write_event_env(&b_prepare_write_env, param);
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

        esp_ble_gatts_start_service(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle);
        esp_attr_control_t testAttrControl;
        testAttrControl.auto_rsp = ESP_GATT_AUTO_RSP;
        gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[CHAR_INST_ID_BLEC_COM].char_uuid.len = ESP_UUID_LEN_16;
        gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[CHAR_INST_ID_BLEC_COM].char_uuid.uuid.uuid16 = GATTS_CHAR_UUID_BLE_CONTROL_COM;
        esp_ble_gatts_add_char(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle, &gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[CHAR_INST_ID_BLEC_COM].char_uuid,
                               ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                               ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_NOTIFY | ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
                               &bleControl_char_val, &testAttrControl);

        for (uint8_t i = 0; i < NUM_OF_PRO; i++)
        {
<<<<<<< HEAD
            log_warning("ble_control: ESP_GATTS_WRITE_EVT, value len %d, value %s\n", param->write.len, (char *)param->write.value);

            if (param->write.handle == gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[0].char_handle)
            {
                writeToBleControlComCharEvent(param->write.len, param->write.value);
            }
            break;
=======
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[proChars[i].instId].char_uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[proChars[i].instId].char_uuid.uuid.uuid16 = proChars[i].uuid;
            esp_ble_gatts_add_char(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle, &gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[proChars[i].instId].char_uuid,
                                   ESP_GATT_PERM_READ,
                                   ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
                                   proChars[i].val, &testAttrControl);
>>>>>>> parent of ea105209 (edit ble)
        }
        break;
    case ESP_GATTS_ADD_INCL_SRVC_EVT:
        break;
    case ESP_GATTS_ADD_CHAR_EVT:
        log_info("B:ADD_CHAR_EVT, status %d,  attr_handle %d, service_handle %d\n",
                 param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
        if (param->add_char.status)
            break;
<<<<<<< HEAD
        case ESP_GATTS_MTU_EVT:
            log_info("ble_control: ESP_GATTS_MTU_EVT, MTU %d", param->mtu.mtu);
            break;
        case ESP_GATTS_UNREG_EVT:
            break;
        case ESP_GATTS_CREATE_EVT:
            log_info("ble_control: ESP_GATTS_CREATE_EVT, status %d, service_handle %d\n", param->create.status, param->create.service_handle);
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle = param->create.service_handle;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].numberOfChar = 1;

            esp_ble_gatts_start_service(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle);
            esp_attr_control_t testAttrControl;
            testAttrControl.auto_rsp = ESP_GATT_AUTO_RSP;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[0].char_uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[0].char_uuid.uuid.uuid16 = GATTS_CHAR_UUID_BLE_CONTROL_COM;
            esp_ble_gatts_add_char(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle, &gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[0].char_uuid,
                                    ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_NOTIFY | ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
                                    &ble_control_char_val, &testAttrControl);

            break;
        case ESP_GATTS_ADD_INCL_SRVC_EVT:
            break;
        case ESP_GATTS_ADD_CHAR_EVT:
            log_info("ble_control: ESP_GATTS_ADD_CHAR_EVT, status %d, attr_handle %d, service_handle %d\n",
                        param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
            
            if (param->add_char.status) break;
            for (int i = 0; i < gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].numberOfChar; ++i)
            {
                if (param->add_char.char_uuid.uuid.uuid16 == gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[i].char_uuid.uuid.uuid16)
=======
        int i;
        for (i = 0; i < gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].numberOfChar; ++i)
        {
            if (param->add_char.char_uuid.uuid.uuid16 == gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[i].char_uuid.uuid.uuid16)
            {
                gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[i].char_handle = param->add_char.attr_handle;
                if(i == (gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].numberOfChar -1))
>>>>>>> parent of ea105209 (edit ble)
                {
                    printf("init ble control done!\n");
                    // uartVoice_needUpdateAllParam();
                }
            }
<<<<<<< HEAD
            break;
        case ESP_GATTS_ADD_CHAR_DESCR_EVT:
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].descr_handle = param->add_char_descr.attr_handle;
            log_info("ble_control: ESP_GATTS_ADD_CHAR_DESCR_EVT, status %d, attr_handle %d, service_handle %d\n",
                        param->add_char_descr.status, param->add_char_descr.attr_handle, param->add_char_descr.service_handle);
            break;
        case ESP_GATTS_DELETE_EVT:
            break;
        case ESP_GATTS_START_EVT:
            log_info("ble_control: ESP_GATTS_START_EVT, status %d, service_handle %d\n",
                                        param->start.status, param->start.service_handle);
            break;
        case ESP_GATTS_STOP_EVT:
            break;
        case ESP_GATTS_CONNECT_EVT:
            timeTurnOffBlinkLed = 0;
            s_bleConnectBlinkLedSwitch = true;
            uartVoice_sendMeassage(LED_SWITCH_BLINK_ON);
            if(isWifiCofg) break;
            log_warning("ble_control: ESP_GATTS_CONNECT_EVT, conn_id %d, remote %02x:%02x:%02x:%02x:%02x:%02x", param->connect.conn_id,
                                                                                                            param->connect.remote_bda[0], 
                                                                                                            param->connect.remote_bda[1], 
                                                                                                            param->connect.remote_bda[2],
                                                                                                            param->connect.remote_bda[3], 
                                                                                                            param->connect.remote_bda[4], 
                                                                                                            param->connect.remote_bda[5]);
            esp_ble_conn_update_params_t conn_params;
            memcpy(conn_params.bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));
            /* For the IOS system, please reference the apple official documents about the ble connection parameters restrictions. */
            conn_params.latency = 0;
            conn_params.max_int = 24;       // max_int = 0x50*1.25ms = 100ms
            conn_params.min_int = 12;       // min_int = 0x30*1.25ms = 60ms
            conn_params.timeout = 400;      // timeout = 400*10ms = 4000ms
            //start sent the update connection parameters to the peer device.
            esp_ble_gap_update_conn_params(&conn_params);

            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].conn_id = param->connect.conn_id;
            s_bleControlConnected = true;
            break;
        case ESP_GATTS_CONF_EVT:
            log_info("ble_control: ESP_GATTS_CONF_EVT status %d attr_handle %d", param->conf.status, param->conf.handle);
            if (param->conf.status != ESP_GATT_OK)
            {
                esp_log_buffer_hex(TAG, param->conf.value, param->conf.len);
            }
            break;
        case ESP_GATTS_DISCONNECT_EVT:
            s_bleConnectBlinkLedSwitch = false;
            uartVoice_sendMeassage(LED_SWITCH_BLINK_OFF);
            s_bleControlConnected = false;
            log_warning("ble_control: ESP_GATTS_DISCONNECT_EVT");
            if (isWifiCofg) break;
            esp_ble_gap_start_advertising(&ble_adv_params);
            break;
        case ESP_GATTS_SET_ATTR_VAL_EVT:
        {
            log_info("ble_control: ESP_GATTS_SET_ATTR_EVT: status %d attr_handle %d", param->set_attr_val.status, param->set_attr_val.attr_handle);
            char bufAttr[100] = "";
            const uint8_t* pAttr; uint16_t len;
            esp_ble_gatts_get_attr_value(param->set_attr_val.attr_handle, &len, &pAttr);
            memcpy(bufAttr, pAttr, len);
            bufAttr[len] = '\0';
            printf("get attr: %s\n",bufAttr);
            break;
=======
>>>>>>> parent of ea105209 (edit ble)
        }
        break;
    case ESP_GATTS_ADD_CHAR_DESCR_EVT:
        gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].descr_handle = param->add_char_descr.attr_handle;
        log_info("B:ADD_DESCR_EVT, status %d, attr_handle %d, service_handle %d\n",
                 param->add_char_descr.status, param->add_char_descr.attr_handle, param->add_char_descr.service_handle);
        break;
    case ESP_GATTS_DELETE_EVT:
        break;
    case ESP_GATTS_START_EVT:
        log_info("B:SERVICE_START_EVT, status %d, service_handle %d\n",
                 param->start.status, param->start.service_handle);
        break;
    case ESP_GATTS_STOP_EVT:
        break;
    case ESP_GATTS_CONNECT_EVT:
        timeTurnOffBlinkLed = 0;
        s_bleConnectBlinkLedSwitch = true;
        uartVoice_sendMeassage(LED_SWITCH_BLINK_ON);
        if(isWifiCofg) break;
        log_info("B:CONNECT_EVT, conn_id %d, remote %02x:%02x:%02x:%02x:%02x:%02x:",
                 param->connect.conn_id,
                 param->connect.remote_bda[0], param->connect.remote_bda[1], param->connect.remote_bda[2],
                 param->connect.remote_bda[3], param->connect.remote_bda[4], param->connect.remote_bda[5]);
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
        esp_ble_gap_start_advertising(&test_adv_params);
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
            log_info("Reg app failed, app_id %04x, status %d\n",
                     param->reg.app_id,
                     param->reg.status);
            return;
        }
    }

    /* If the gatts_if equal to profile A, call profile A cb handler,
     * so here call each profile's callback */
    do
    {
        int idx;
        for (idx = 0; idx < PROFILE_NUM; idx++)
        {
            if (gatts_if == ESP_GATT_IF_NONE || /* ESP_GATT_IF_NONE, not specify a certain gatt_if, need to call every profile cb function */
                gatts_if == gl_profile_tab[idx].gatts_if)
            {
                if (gl_profile_tab[idx].gatts_cb)
                {
                    gl_profile_tab[idx].gatts_cb(event, gatts_if, param);
                }
            }
        }
    } while (0);
}

/*******************************************************************************
 * Application Functions
 ******************************************************************************/
void BLE_init()
{
    log_info(" init bluetooth \n");
    test_adv_params.adv_int_min = 0x20;
    test_adv_params.adv_int_max = 0x40;
    test_adv_params.adv_type = ADV_TYPE_IND;
    test_adv_params.own_addr_type = BLE_ADDR_TYPE_PUBLIC;
    test_adv_params.channel_map = ADV_CHNL_ALL;
    test_adv_params.adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY;

    // gl_profile_tab[PROFILE_A_APP_ID].gatts_cb = gatts_profile_a_event_handler;
    // gl_profile_tab[PROFILE_A_APP_ID].gatts_if = ESP_GATT_IF_NONE;
    // gl_profile_tab[PROFILE_A_APP_ID].numberOfChar = 0;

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

void BLE_startConfigMode()
{
    if (!ble_inited)
    {
        BLE_init();
    }
    
    if(!registeredConfigService)
    {
        wifi_list_char_val.attr_len = Wifi_ListSsidLen;
        wifi_list_char_val.attr_value = wifi_list_char_str;
        test_adv_params.adv_type = ADV_TYPE_IND;
        esp_ble_gatts_app_register(PROFILE_A_APP_ID);
        registeredConfigService = true;
    }
    else
    {
        // BLE_setNewListWifi(wifiList, wifiListLen);
        printf("change advertising data config wifi\n");
        esp_ble_gap_config_adv_data(&config_adv_data);
    }
    confirmBleStart = true;
}

void BLE_startControlMode()
{
    if (!registeredControlService)
    {
        if (!ble_inited)
        {
            BLE_init();
        }
        registeredControlService = true;
        esp_ble_gatts_app_register(PROFILE_BLE_CONTROL_APP_ID);
    }
    else
    {
        if (!ble_inited) return;
        printf("change advertising data BLE\n");
    }
}

void BLE_stopBle()
{
    log_info("Stop ble");
    esp_err_t ret;
<<<<<<< HEAD
    esp_ble_gatts_close(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].gatts_if, gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].conn_id);
    esp_ble_gatts_close(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].gatts_if, gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].conn_id);

=======
    esp_ble_gatts_close(gl_profile_tab[PROFILE_A_APP_ID].gatts_if, gl_profile_tab[PROFILE_A_APP_ID].conn_id);
    // esp_ble_gatts_delete_service(gl_profile_tab[PROFILE_A_APP_ID].service_handle );
    // ret = esp_ble_gatts_app_unregister(gl_profile_tab[PROFILE_A_APP_ID].gatts_if);
    // if (ret) {
    //     log_error( "%s esp_ble_gatts_app_unregister failed\n", __func__);
    //     return;
    // }
    // log_info( "esp_bluedroid_disable");
>>>>>>> parent of ea105209 (edit ble)
    ret = esp_bluedroid_disable();
    log_info("esp_bluedroid_disable done");
    if (ret)
    {
        log_error(" esp_bluedroid_disable failed\n");
        return;
    }
    log_info("esp_bluedroid_deinit");
    ret = esp_bluedroid_deinit();
    if (ret)
    {
        log_error("%s esp_bluedroid_deinit failed\n", __func__);
        return;
    }
    // ret = esp_bt_controller_disable();
    // if (ret) {
    //     log_error( "%s esp_bt_controller_disable failed\n", __func__);
    //     return;
    // }
    // log_info( "esp_bt_controller_deinit");
    // ret = esp_bt_controller_deinit();
    // if (ret) {
    //     log_error( "%s esp_bt_controller_deinit failed\n", __func__);
    //     return;
    // }
}

void BLE_releaseBle()
{
<<<<<<< HEAD
    if (ble_inited) 
    {
=======
    if (inited) {
>>>>>>> parent of ea105209 (edit ble)
        esp_bluedroid_disable();
        esp_bluedroid_deinit();
    }
    esp_bt_controller_disable();
    esp_bt_controller_deinit();
    esp_bt_mem_release(ESP_BT_MODE_BTDM);

    ble_inited = false;
    s_bleControlConnected = false;
    s_bleConfigConnected = false;
    registeredConfigService = false;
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

<<<<<<< HEAD
void processCmd(uint8_t *cmdLine, uint16_t cmdLineLen)
{
    printf("...new command line\n");
=======
void BLE_startBleControlMode()
{
    if (!s_isBleControlMode)
    {
        if (!inited)
        {
            BLE_init();
        }
        s_isBleControlMode = true;
        esp_ble_gatts_app_register(PROFILE_BLE_CONTROL_APP_ID);
        //set beacon
    }
    else{
        if(!inited) return;
        printf("change advertising data BLE\n");
        //set beacon
    }
}

void processCmd(uint8_t *cmdLine, uint16_t cmdLineLen)
{
    log_info("....new command line \n");
>>>>>>> parent of ea105209 (edit ble)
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
    else if (strncmp(PRE_CMD_END, cmdTypeStr, paramIndexList[0]) == 0)
    {
        if (isHardReset) 
        {
            GatewayConfig_receivedHardResetDone();
            return;
        }
        GatewayConfig_receivedBleDone();
    }
}

<<<<<<< HEAD
void BLE_sentToMobile(const char *sentMes)
{
    if (!ble_inited) return;
    esp_err_t errRc = esp_ble_gatts_send_indicate(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].gatts_if, gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].conn_id, gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[1].char_handle, strlen(sentMes), (uint8_t *)sentMes, false);
=======
void BLE_setPropertyData(const char *pcode, const char *pdata)
{
    if(!inited) return;
    esp_err_t errRc;
    for (uint8_t i = 0; i < NUM_OF_PRO; i++)
    {
        if (strcmp(pcode, proChars[i].proCode) == 0)    //ghi vao character tuong ung propertyCode
        {
            errRc = esp_ble_gatts_set_attr_value(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[proChars[i].instId].char_handle, strlen(pdata), (uint8_t *)pdata);
            if (errRc != ESP_OK)
            {
                log_error("set attr value false  rc=%d %s", errRc, Utils_errorToString(errRc));
            }
            else{
                log_info("set attr value ok  %s", pcode);
            }
            char notifyStr[20];
            sprintf(notifyStr, "{\"id\":\"%04X\"}", proChars[i].uuid); //notify vao char com, noi dung chua id character can update
            BLE_sendToBleControlChar(notifyStr);        //notify cho client to update character
            return;
        }
    }
    log_error("property code not found: %s", pcode);
}

void BLE_setNewListWifi(uint8_t* list, uint16_t len)
{
    esp_err_t errRc;
    errRc = esp_ble_gatts_set_attr_value(gl_profile_tab[PROFILE_A_APP_ID].charInsts[0].char_handle, len, (uint8_t *)list);
    if (errRc != ESP_OK)
    {
        log_error("set attr list wifi value false  rc=%d %s", errRc, Utils_errorToString(errRc));
    }
    else{
        log_info("set attr list wifi value ok");
    }
}

void BLE_sentToMobile(const char *sentMes)
{
    if(!inited) return;
    esp_err_t errRc = esp_ble_gatts_send_indicate(gl_profile_tab[PROFILE_A_APP_ID].gatts_if, gl_profile_tab[PROFILE_A_APP_ID].conn_id, gl_profile_tab[PROFILE_A_APP_ID].charInsts[1].char_handle, strlen(sentMes), (uint8_t *)sentMes, false);
>>>>>>> parent of ea105209 (edit ble)

    if (errRc != ESP_OK)
    {
        log_error("<< esp_ble_gatts_send_indicate: rc=%d %s", errRc, Error_To_String(errRc));
    }
    else
    {
        log_info("sen notify ok: %s", sentMes);
    }
}

void BLE_sendToBleControlChar(const char *sentMes)
{
<<<<<<< HEAD
    if (!ble_inited) return;
    if (!s_bleControlConnected && !s_bleConfigConnected)
=======
    if(!inited) return;
    if (!s_bleControlConnected && !g_bleConfigConnected)
>>>>>>> parent of ea105209 (edit ble)
    {
        return;
    }

    esp_err_t errRc = esp_ble_gatts_send_indicate(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].gatts_if, gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].conn_id, gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[0].char_handle, strlen(sentMes), (uint8_t *)sentMes, false);

    if (errRc != ESP_OK)
    {
        log_error("<< esp_ble_gatts_send_indicate: rc=%d %s", errRc, Error_To_String(errRc));
    }
    else
    {
        log_info("sen to ble control char ok:%s", sentMes);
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
    printf("data end: %x\n", data[len - 1]);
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
    printf("data end: %x\n", data[len - 1]);
    if (data[len - 1] == END_OF_BLE_CONTROL_CMD)
    {
        cmdLine[cmdLineLen - 1] = '\0';
        // BLEC_processMess(cmdLine + 1);
        cmdLineLen = 0;
    }
}

void BLE_reAdvertising()
{ 
<<<<<<< HEAD
    if (!ble_inited)
    {
        log_error("wait BLE init...\n");
=======
    if(!inited){
        printf("wait BLE init...\n");
>>>>>>> parent of ea105209 (edit ble)
        return;
    } 
    esp_ble_gap_stop_advertising();
    vTaskDelay(1000/portTICK_PERIOD_MS);
    char name[35] = "SMT-";
    strcat(name, g_product_Id);
    if (isHardReset) strcat(name, "-RS");
    printf("BLE Name: %s\n", name);
    esp_ble_gap_set_device_name(name);
    esp_ble_gap_config_adv_data(&config_adv_data);
}

void BLE_advertisingSpecial(uint32_t otp)
{ 
    if (!ble_inited)
    {
        log_error("wait BLE init...\n");
        return;
    } 

    esp_ble_gap_stop_advertising();
    vTaskDelay(1000/portTICK_PERIOD_MS);

    log_warning(" -> set advertising oxii special");
    char name[50] = "";
    sprintf(name, "%s-%06d", g_product_Id, otp);
    printf("Oxii Special Name: %s\n", name);
    
    esp_ble_gap_set_device_name(name);
    ble_adv_params.adv_type = ADV_TYPE_NONCONN_IND;
    esp_ble_gap_config_adv_data(&oxii_special_adv_data);
}

void BLE_iBeaconSetSpecial(uint16_t cid, uint16_t major, uint16_t minor)
{
<<<<<<< HEAD
    if (!ble_inited)
    {
        printf("wait BLE init...\n");
        return;
    } 

    uint8_t raw_ibeacon_data[ESP_BLE_ADV_DATA_LEN_MAX] = {
        0x02, 0x01, 0x1A, 
        0x1A, 0xFF, 
        0x59, 0x00, 
        0x02, 0x15, 
        0xFC, 0x34, 0x9B, 0x5A, 0x80, 0x00, 0x05, 0x80, 0x00, 0x10, 0x00, 0x00, 0xAD, 0x12, 0x00, 0x00, 
        0xFF, 0x0C, 
        0x24, 0x6E, 
        0xC5
    };
    raw_ibeacon_data[5] = (cid) & 0xff;
    raw_ibeacon_data[6] = (cid>>8) & 0xff;

    raw_ibeacon_data[25] = (major>>8) & 0xff;
    raw_ibeacon_data[26] = (major) & 0xff;

    raw_ibeacon_data[27] = (minor>>8) & 0xff;
    raw_ibeacon_data[28] = (minor) & 0xff;

    ble_adv_params.adv_type = ADV_TYPE_NONCONN_IND;
    esp_err_t status = esp_ble_gap_config_adv_data_raw(raw_ibeacon_data, sizeof(raw_ibeacon_data));
    if (status == ESP_OK)
    {
        
        log_warning("Config iBeacon Data: Cid[0x%04x] Major[%d] Minor[%d]\n", cid, major, minor);
    }
    else 
    {
        log_error("Config iBeacon Data Failed: %s\n", esp_err_to_name(status));
=======
    if(!inited){
        printf("wait BLE init...\n");
        return;
    } 
    esp_ble_ibeacon_t ibeacon_adv_data;
    vendor_config.major = ENDIAN_CHANGE_U16(major);
    vendor_config.minor = ENDIAN_CHANGE_U16(minor);
    esp_err_t status = esp_ble_config_ibeacon_data (&vendor_config, &ibeacon_adv_data);
    if (status == ESP_OK){
        esp_ble_gap_config_adv_data_raw((uint8_t*)&ibeacon_adv_data, sizeof(ibeacon_adv_data));
        log_info("IBEACON: Config iBeacon data %d - %d\n", major, minor);
    }
    else {
        log_info("IBEACON: Config iBeacon data failed: %s\n", esp_err_to_name(status));
    }
}

void BLE_advWhenHaveConnect(bool isHaveWifi)
{
    if(!inited){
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
        test_adv_params.adv_type = ADV_TYPE_IND;
        test_manufacturer[0] = isHaveWifi;
        esp_ble_gap_config_adv_data(&bleControl_adv_data);
>>>>>>> parent of ea105209 (edit ble)
    }
}

void BLE_sendInfoWhenBleStart()
{
    log_info("send confirm blufi when have list wifi");
    MQTT_PublishBlufi(1, 1);
}

void BLE_startModeHardReset()
{
    BLE_startControlMode();
    BLE_startConfigMode();
    BLE_reAdvertising();
}

void BLE_configAdvOxiiSpecical(bool state)
{
    if (advertising_special && state)
    {
        log_error(" -> state advertising oxii special is running");
        MQTT_PublishDataCommon("1", PROPERTY_CODE_ACT_LOCATE);
        return;
    }
    else if (!advertising_special && !state) 
    {
        log_error(" -> state advertising oxii special is not running");
        MQTT_PublishDataCommon("0", PROPERTY_CODE_ACT_LOCATE);
        return;
    }
    else if (!advertising_special && state) 
    {
        log_warning(" -> enable advertising oxii special");
        MQTT_PublishDataCommon("1", PROPERTY_CODE_ACT_LOCATE);
        advertising_special = true;
        FlashHandler_saveOxiiLocateInStore();
    }
    else if (advertising_special && !state) 
    {
        log_warning(" -> disable advertising oxii special");
        MQTT_PublishDataCommon("0", PROPERTY_CODE_ACT_LOCATE);
        advertising_special = false;
        FlashHandler_saveOxiiLocateInStore();
    }
    return;
}

/***********************************************/
