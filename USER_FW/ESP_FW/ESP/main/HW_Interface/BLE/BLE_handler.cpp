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
#include "esp_bt_device.h"
#include "esp_gap_bt_api.h"
#include "Wifi_handler.h"
#include "gateway_config.h"
#include "HttpHandler.h"
#include "FlashHandler.h"
#include "SMT_Protocol.h"
#include "UartTouch.h"
#include "esp_ibeacon_api.h"
#include "gateway_config.h"
#include "wifi_repeater.h"
#include "timeCheck.h"
#include "BLE_Mesh_handler.h"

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

#define MANUFACTURER_DATA_LEN                   17
#define PREPARE_BUF_MAX_SIZE                    1024

#define PROFILE_NUM                             2
#define PROFILE_CONFIG_WIFI_APP_ID              0
#define PROFILE_BLE_CONTROL_APP_ID              1
#define MAX_INSTANCE_CHAR                       3

/*------------------------- Service for config wifi -------------------------*/
// service
#define GATTS_SERVICE_UUID_CONFIG_WIFI          0x12AB
// character
#define GATTS_CHAR_UUID_WIFI_LIST               0xAB01
#define GATTS_CHAR_UUID_CONFIG_WIFI_COM         0xAB02
#define GATTS_NUM_HANDLE_CONFIG_WIFI            8

// define for other property attr
#define WIFI_LIST_CHAR_VAL_LEN_MAX              500
#define A_CHAR_VAL_MAX_LEN                      100

/*---------------------------- Service for control ---------------------------*/
// service
#define GATTS_SERVICE_UUID_BLE_CONTROL          0x12AC
// character
#define GATTS_CHAR_UUID_CONTROL_LIST            0xAC01
#define GATTS_CHAR_UUID_BLE_CONTROL_COM         0xAC02
#define GATTS_NUM_HANDLE_BLE_CONTROL            8

// define for other property attr
#define BLE_CONTROL_CHAR_VAL_LEN_MAX            500
#define B_CHAR_VAL_MAX_LEN                      100

/*----------------------------------------------------------------------------*/
#define PRE_CMD_USE_WIFI                        "_UWF:"
#define PRE_CMD_HARD_RESET                      "_RST:"
#define PRE_CMD_USER_ID                         "_AID:"
#define PRE_CMD_END                             "_END:"
#define PRE_CMD_SET_GATEWAY                     "_SGW:"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool isWifiCofg;
extern bool isHardReset;
extern bool getInfoWifiMobileToEsp;
extern bool bleMesh_inited;
extern char g_product_Id[PRODUCT_ID_LEN];
extern uint16_t Wifi_ListSsidLen;
extern info_repeater_t info_repeater;
extern esp_ble_ibeacon_vendor_t vendor_config;

/*******************************************************************************
 * Typedef Variables
 ******************************************************************************/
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

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool registered_configWifiService = false;
bool registered_bleControlService = false;
bool s_bleConfigConnected = false;
bool s_bleControlConnected = false;
bool g_haveNewSsid = false;
bool isAdvertisingStop = false;
bool isScanBeaconStop = true;
bool ble_inited = false;
bool ble_scanning = false;
char g_new_ssid[32], g_new_pwd[32];
uint8_t *wifi_list_char_str = NULL;
ble_scan_result_cb_t scan_result_callback = NULL;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void gatts_profile_config_wifi_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);
static void gatts_profile_ble_control_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);
void execute_write_event_env(prepare_type_env_t *prepare_write_env, esp_ble_gatts_cb_param_t *param);
void processCmdConfigWifi(uint8_t *cmdLine, uint16_t cmdLineLen);
void writeToComCharEventConfigWifi(uint8_t len, uint8_t *data);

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
uint8_t ble_control_char_str[BLE_CONTROL_CHAR_VAL_LEN_MAX] = "no data";
esp_attr_value_t ble_control_char_val = {
    .attr_max_len = BLE_CONTROL_CHAR_VAL_LEN_MAX,
    .attr_len = sizeof(ble_control_char_str),
    .attr_value = ble_control_char_str,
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

    static uint8_t smt_manufacturer[MANUFACTURER_DATA_LEN] = {0};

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
        .manufacturer_len = 1,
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
// BLE Scan parameters for lock scanning
static esp_ble_scan_params_t ble_scan_params = {
    .scan_type              = BLE_SCAN_TYPE_ACTIVE,
    .own_addr_type          = BLE_ADDR_TYPE_PUBLIC,
    .scan_filter_policy     = BLE_SCAN_FILTER_ALLOW_ALL,
    .scan_interval          = 0x50,  // 0.5s
    .scan_window            = 0x30,  // 0.3s
    .scan_duplicate         = BLE_SCAN_DUPLICATE_ENABLE,  // Enable duplicate filtering to reduce memory usage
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
            if (param->adv_data_cmpl.status == ESP_BT_STATUS_SUCCESS)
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
            if (param->scan_param_cmpl.status == ESP_BT_STATUS_SUCCESS) {
                // Start scanning after parameters are set
                // Note: duration_sec is stored in ble_scan_params or managed separately
                esp_err_t ret = esp_ble_gap_start_scanning(0); // 0 = indefinite scan
                if (ret != ESP_OK) {
                    log_error("Failed to start scanning after param set: %s", esp_err_to_name(ret));
                }
            } else {
                log_error("Scan parameters set failed: %d", param->scan_param_cmpl.status);
            }
            break;
        case ESP_GAP_BLE_SCAN_START_COMPLETE_EVT:
            if (param->scan_start_cmpl.status == ESP_BT_STATUS_SUCCESS) {
                ble_scanning = true;
                log_info("BLE scanning started");
                isScanBeaconStop = false;  // Also update beacon scanning flag
            } else {
                log_error("Scan start failed: %d", param->scan_start_cmpl.status);
                ble_scanning = false;
            }
            break;
        case ESP_GAP_BLE_SCAN_STOP_COMPLETE_EVT:
            if (param->scan_stop_cmpl.status == ESP_BT_STATUS_SUCCESS) {
                ble_scanning = false;
                log_info("BLE scanning stopped");
                isScanBeaconStop = true;  // Also update beacon scanning flag
            } else {
                log_error("Scan stop failed: %d", param->scan_stop_cmpl.status);
            }
            break;
        case ESP_GAP_BLE_SCAN_RESULT_EVT:
        {
            esp_ble_gap_cb_param_t *scan_result = (esp_ble_gap_cb_param_t *)param;
            switch (scan_result->scan_rst.search_evt) {
                case ESP_GAP_SEARCH_INQ_RES_EVT:
                {
                    // Early filtering to reduce memory usage:
                    // 1. Filter by RSSI (only process devices with reasonable signal strength)
                    // 2. Call callback for all devices with good RSSI - let callback decide what to do
                    //    (callback will filter by MAC address or other criteria)
                    
                    // First, quick RSSI check (reject very weak signals early)
                    if (scan_result->scan_rst.rssi < -100) {
                        // Signal too weak, skip processing to save memory
                        break;
                    }
                    
                    // Parse advertising data to check for service UUID 0xFFF0 (BLE Lock)
                    bool is_lock_device = false;
                    if (scan_result->scan_rst.adv_data_len > 0) {
                        is_lock_device = BLE_parseServiceUUID_FFF0(
                            scan_result->scan_rst.ble_adv, 
                            scan_result->scan_rst.adv_data_len
                        );
                    }
                    
                    // Log lock devices found (for debugging)
                    if (is_lock_device && scan_result->scan_rst.rssi > -95) {
                        ble_lock_device_t lock_info;
                        BLE_parseLockDeviceInfo(scan_result, &lock_info);
                        
                        log_info("*** BLE LOCK FOUND (in gap_event_handler) ***");
                        log_info("  MAC: %02X:%02X:%02X:%02X:%02X:%02X", 
                                lock_info.mac[0], lock_info.mac[1], lock_info.mac[2],
                                lock_info.mac[3], lock_info.mac[4], lock_info.mac[5]);
                        log_info("  RSSI: %d dBm", lock_info.rssi);
                        if (strlen(lock_info.name) > 0) {
                            log_info("  Name: %s", lock_info.name);
                        }
                        log_info("  Service UUID: 0xFFF0");
                    }
                    
                    // Call user callback for all devices with reasonable RSSI
                    // Callback will filter by MAC address or other criteria
                    // This allows callback to process target MAC even if service UUID not in adv data
                    if (scan_result_callback != NULL && scan_result->scan_rst.rssi > -100) {
                        scan_result_callback(scan_result);
                    }
                    
                    // Also handle Eddystone beacons (existing functionality)
                    // Only process if RSSI is reasonable to save memory
                    if (scan_result->scan_rst.rssi > -90 && scan_result->scan_rst.adv_data_len > 0) {
                        esp_eddystone_result_t eddystone_res;
                        memset(&eddystone_res, 0, sizeof(eddystone_res));
                        esp_err_t ret = esp_eddystone_decode(scan_result->scan_rst.ble_adv, scan_result->scan_rst.adv_data_len, &eddystone_res);
                        if (ret == 0) 
                        {   
                            // The received adv data is a correct eddystone frame packet.
                            // Here, we get the eddystone infomation in eddystone_res, we can use the data in res to do other things.
                            // For example, just print them:
                            // log_warning("--------Eddystone Found----------");
                            // esp_log_buffer_hex("BLE_HANDLER: Device address:", scan_result->scan_rst.bda, ESP_BD_ADDR_LEN);
                            // log_info("RSSI of packet:%d dbm", scan_result->scan_rst.rssi);
                            // esp_eddystone_show_inform(&eddystone_res);
                        }
                    }
                    break;
                }
                case ESP_GAP_SEARCH_INQ_CMPL_EVT:
                    log_info("BLE scan complete");
                    ble_scanning = false;
                    break;
                default:
                    break;
            }
            break;
        }
        case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
            if (param->adv_data_raw_cmpl.status == ESP_BT_STATUS_SUCCESS)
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
        case ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT:
            log_info("update connetion params status = %d, min_int = %d, max_int = %d,conn_int = %d,latency = %d, timeout = %d", param->update_conn_params.status,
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

void execute_write_event_env(prepare_type_env_t *prepare_write_env, esp_ble_gatts_cb_param_t *param)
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
            log_info("config_wifi: ESP_GATTS_REG_EVT, status %d, app_id %d\n", param->reg.status, param->reg.app_id);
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
            log_warning("config_wifi: ESP_GATTS_READ_EVT");
            break;
        }
        case ESP_GATTS_WRITE_EVT:
        {
            log_warning("config_wifi: ESP_GATTS_WRITE_EVT, value len %d, value %s\n", param->write.len, (char*)param->write.value);
            if (param->write.handle == gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[1].char_handle)
            {
                writeToComCharEventConfigWifi(param->write.len, param->write.value);
            }
            break;
        }
        case ESP_GATTS_EXEC_WRITE_EVT:
            log_info("config_wifi: ESP_GATTS_EXEC_WRITE_EVT");
            esp_ble_gatts_send_response(gatts_if, param->write.conn_id, param->write.trans_id, ESP_GATT_OK, NULL);
            execute_write_event_env(&a_prepare_write_env, param);
            break;
        case ESP_GATTS_MTU_EVT:
        case ESP_GATTS_CONF_EVT:
        case ESP_GATTS_UNREG_EVT:
            break;
        case ESP_GATTS_CREATE_EVT:
            log_info("config_wifi: ESP_GATTS_CREATE_EVT, status %d, service_handle %d\n", param->create.status, param->create.service_handle);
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
            break;
        case ESP_GATTS_ADD_INCL_SRVC_EVT:
            break;
        case ESP_GATTS_ADD_CHAR_EVT:
        {
            log_info("config_wifi: ESP_GATTS_ADD_CHAR_EVT, status %d, attr_handle %d, service_handle %d\n", param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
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
                        // không xử lý
                    }
                    if (i == (gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].numberOfChar - 1))
                    {
                        // không xử lý
                    }
                }
            }

            uint16_t length = 0;
            const uint8_t *prf_char;
            esp_ble_gatts_get_attr_value(param->add_char.attr_handle, &length, &prf_char);
            break;
        }
        case ESP_GATTS_ADD_CHAR_DESCR_EVT:
            log_info("config_wifi: ESP_GATTS_ADD_CHAR_DESCR_EVT, status %d, attr_handle %d, service_handle %d\n", param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
            break;
        case ESP_GATTS_DELETE_EVT:
            break;
        case ESP_GATTS_START_EVT:
            log_info("config_wifi: ESP_GATTS_START_EVT, status %d, service_handle %d\n", param->start.status, param->start.service_handle);
            break;
        case ESP_GATTS_STOP_EVT:
            break;
        case ESP_GATTS_CONNECT_EVT:
        {
            log_info("config_wifi: ESP_GATTS_CONNECT_EVT, conn_id %d, remote %02x:%02x:%02x:%02x:%02x:%02x\n", param->connect.conn_id,
                                                                                                            param->connect.remote_bda[0], 
                                                                                                            param->connect.remote_bda[1], 
                                                                                                            param->connect.remote_bda[2],
                                                                                                            param->connect.remote_bda[3], 
                                                                                                            param->connect.remote_bda[4], 
                                                                                                            param->connect.remote_bda[5]);
            if (registered_bleControlService && !isWifiCofg) break;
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
            s_bleConfigConnected = true;
            break;
        }
        case ESP_GATTS_DISCONNECT_EVT:
            log_info("config_wifi: ESP_GATTS_DISCONNECT_EVT");
            s_bleConfigConnected = false;
            if (!isWifiCofg) break;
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
            log_info("ble_control: ESP_GATTS_REG_EVT, status %d, app_id %d\n", param->reg.status, param->reg.app_id);
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id.is_primary = true;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id.id.inst_id = 0x00;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id.id.uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id.id.uuid.uuid.uuid16 = GATTS_SERVICE_UUID_BLE_CONTROL;
            esp_ble_gatts_create_service(gatts_if, &gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_id, GATTS_NUM_HANDLE_BLE_CONTROL);
            break;
        case ESP_GATTS_READ_EVT:
        {
            log_warning("ble_control: ESP_GATTS_READ_EVT");
            break;
        }
        case ESP_GATTS_WRITE_EVT:
        {
            log_warning("ble_control: ESP_GATTS_WRITE_EVT, value len %d, value %s\n", param->write.len, (char *)param->write.value);
            if (param->write.handle == gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[0].char_handle)
            {
                // không xử lý
            }
            break;
        }
        case ESP_GATTS_EXEC_WRITE_EVT:
            log_info("ble_control: ESP_GATTS_EXEC_WRITE_EVT");
            esp_ble_gatts_send_response(gatts_if, param->write.conn_id, param->write.trans_id, ESP_GATT_OK, NULL);
            execute_write_event_env(&b_prepare_write_env, param);
            break;
        case ESP_GATTS_MTU_EVT:
            log_info("ble_control: ESP_GATTS_MTU_EVT, MTU %d", param->mtu.mtu);
            break;
        case ESP_GATTS_UNREG_EVT:
            break;
        case ESP_GATTS_CREATE_EVT:
            log_info("ble_control: ESP_GATTS_CREATE_EVT, status %d, service_handle %d\n", param->create.status, param->create.service_handle);
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle = param->create.service_handle;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].numberOfChar = 1;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[0].char_uuid.len = ESP_UUID_LEN_16;
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[0].char_uuid.uuid.uuid16 = GATTS_CHAR_UUID_BLE_CONTROL_COM;

            esp_ble_gatts_start_service(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle);
            esp_attr_control_t testAttrControl;
            testAttrControl.auto_rsp = ESP_GATT_AUTO_RSP;

            // add com char
            esp_ble_gatts_add_char(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].service_handle, 
                                    &gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].charInsts[0].char_uuid,
                                    ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, 
                                    ESP_GATT_CHAR_PROP_BIT_READ /*| ESP_GATT_CHAR_PROP_BIT_WRITE*/ | ESP_GATT_CHAR_PROP_BIT_NOTIFY | ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
                                    &ble_control_char_val, 
                                    &testAttrControl);
            break;
        case ESP_GATTS_ADD_INCL_SRVC_EVT:
            break;
        case ESP_GATTS_ADD_CHAR_EVT:
            log_info("ble_control: ESP_GATTS_ADD_CHAR_EVT, status %d, attr_handle %d, service_handle %d\n", param->add_char.status, param->add_char.attr_handle, param->add_char.service_handle);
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
                        // không xử lý
                    }
                }
            }
            break;
        case ESP_GATTS_ADD_CHAR_DESCR_EVT:
            gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].descr_handle = param->add_char_descr.attr_handle;
            log_info("ble_control: ESP_GATTS_ADD_CHAR_DESCR_EVT, status %d, attr_handle %d, service_handle %d\n", param->add_char_descr.status, param->add_char_descr.attr_handle, param->add_char_descr.service_handle);
            break;
        case ESP_GATTS_DELETE_EVT:
            break;
        case ESP_GATTS_START_EVT:
            log_info("ble_control: ESP_GATTS_START_EVT, status %d, service_handle %d\n", param->start.status, param->start.service_handle);
            break;
        case ESP_GATTS_STOP_EVT:
            break;
        case ESP_GATTS_CONNECT_EVT:
            log_error("BLE_connected");
            // log_error("bt_gatts_addr: %s", bt_hex(param->connect.remote_bda, 6));
            uartTouch_sendCallSwitch(BLINK_ON);
            if (isWifiCofg) break;
            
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
            log_error("BLE_disconnected");
            uartTouch_sendCallSwitch(BLINK_OFF);
            s_bleControlConnected = false;
            if (isWifiCofg) break;
            esp_ble_gap_start_advertising(&ble_adv_params);
            break;
        case ESP_GATTS_SET_ATTR_VAL_EVT:
        {
            log_info("ble_control: ESP_GATTS_SET_ATTR_VAL_EVT: status %d attr_handle %d", param->set_attr_val.status, param->set_attr_val.attr_handle);
            char bufAttr[100] = "";
            const uint8_t* pAttr; uint16_t len;
            esp_ble_gatts_get_attr_value(param->set_attr_val.attr_handle, &len, &pAttr);
            memcpy(bufAttr, pAttr, len);
            bufAttr[len] = '\0';
            printf("get attr: %s\n", bufAttr);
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
    // Nếu BLE Mesh đã khởi tạo, BLE controller và bluedroid đã được khởi tạo
    // Chỉ cần đăng ký callback và set ble_inited = true
    if (bleMesh_inited) 
    {
        log_info("BLE Mesh already initialized, registering BLE callbacks...\n");
        
        // Đăng ký callback cho BLE GAP (cần cho scanning)
        esp_ble_gap_register_callback(gap_event_handler);
        
        // Đăng ký callback cho BLE GATTS (nếu cần)
        esp_ble_gatts_register_callback(gatts_event_handler);
        
        // Set MTU
        esp_err_t local_mtu_ret = esp_ble_gatt_set_local_mtu(500);
        if (local_mtu_ret)
        {
            log_error("set local MTU failed, error code = %x", local_mtu_ret);
        }
        
        // Set device name
        char name[35] = "SMT-";
        strcat(name, g_product_Id);
        printf("BLE Name: %s\n", name);
        esp_ble_gap_set_device_name(name);
        
        ble_inited = true;
        log_info("BLE initialized (BLE Mesh mode)");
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
    log_info("BLE initialized (normal mode)");
}

void BLE_startConfigMode()
{
    if (!ble_inited)
    {
        BLE_init();
    }
    
    if (!registered_configWifiService)
    {
        wifi_list_char_val.attr_len = Wifi_ListSsidLen;
        wifi_list_char_val.attr_value = wifi_list_char_str;
        ble_adv_params.adv_type = ADV_TYPE_IND;
        esp_ble_gatts_app_register(PROFILE_CONFIG_WIFI_APP_ID);
        registered_configWifiService = true;
    }
    else
    {
        printf("change advertising data config wifi\n");
        esp_ble_gap_config_adv_data(&config_wifi_adv_data);
    }
}

void BLE_stopBle()
{
    log_info("Stop BLE");
    esp_err_t ret;
    esp_ble_gatts_close(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].gatts_if, gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].conn_id);
    esp_ble_gatts_close(gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].gatts_if, gl_profile_tab[PROFILE_BLE_CONTROL_APP_ID].conn_id);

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
    s_bleConfigConnected = false;
    s_bleControlConnected = false;
    registered_configWifiService = false;
    registered_bleControlService = false;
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

void BLE_startControlMode()
{
    if (!registered_bleControlService)
    {
        if (!ble_inited)
        {
            BLE_init();
        }
        registered_bleControlService = true;
        esp_ble_gatts_app_register(PROFILE_BLE_CONTROL_APP_ID);
    }
    else
    {
        printf("ble control mode inited\n");
    }
}

void processCmdConfigWifi(uint8_t *cmdLine, uint16_t cmdLineLen)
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
        if (isWifiCofg || info_repeater.checkFactoryDefault)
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
    else if (strncmp(PRE_CMD_SET_GATEWAY, cmdTypeStr, paramIndexList[0]) == 0)
    {
        if (paramIndexNum != 1)
        {
            log_error("set gateway message, syntax error");
            return;
        }
        char setGateway[100];
        memcpy(setGateway, cmdLine + paramIndexList[0], (cmdLineLen - paramIndexList[0]));
        setGateway[cmdLineLen - paramIndexList[0]] = '\0';
        GatewayConfig_haveStateGateway(setGateway);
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

void BLE_sentToMobile(const char *sentMes)
{
    if (!ble_inited) return;
    esp_err_t errRc = esp_ble_gatts_send_indicate(gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].gatts_if, gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].conn_id, gl_profile_tab[PROFILE_CONFIG_WIFI_APP_ID].charInsts[1].char_handle, strlen(sentMes), (uint8_t *)sentMes, false);

    if (errRc != ESP_OK)
    {
        log_error("<< esp_ble_gatts_send_indicate: rc=%d %s", errRc, Error_To_String(errRc));
    }
    else
    {
        log_info("sent notify ok: %s", sentMes);
    }
}

void writeToComCharEventConfigWifi(uint8_t len, uint8_t *data)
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
        processCmdConfigWifi(cmdLine, cmdLineLen - 1); // data không bao gồm ký tự kết thúc bản tin
        cmdLineLen = 0;
    }
}

void BLE_reAdvertising()
{ 
    if (!ble_inited)
    {
        printf("wait BLE init...\n");
        return;
    } 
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
    if (!ble_inited)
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
    if (!ble_inited)
    {
        printf("wait BLE init...\n");
        return;
    } 
    if (isHaveWifi)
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

void BLE_startModeHardReset()
{
    BLE_startControlMode();
    BLE_startConfigMode();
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

void BLE_sensorActive(bool state)
{

}

void BLE_sendInfoSensor()
{

}

void BLE_sendDataSensor()
{

}

/*******************************************************************************
 * BLE Lock Scanning Functions
 ******************************************************************************/
void BLE_startScanning(uint32_t duration_sec)
{
    if (!ble_inited) {
        log_error("BLE not initialized, cannot start scanning");
        return;
    }
    
    if (ble_scanning) {
        log_warning("Scanning already in progress");
        return;
    }
    
    // Stop any existing scanning first (in case BLE Mesh or other component is scanning)
    // This is important when BLE Mesh is active
    esp_ble_gap_stop_scanning();
    vTaskDelay(100 / portTICK_PERIOD_MS);  // Small delay to ensure stop completes
    
    // Retry logic for setting scan parameters (BLE Mesh might be using the stack)
    esp_err_t ret = ESP_FAIL;
    int retry_count = 0;
    const int max_retries = 5;
    
    while (ret != ESP_OK && retry_count < max_retries) {
        ret = esp_ble_gap_set_scan_params(&ble_scan_params);
        if (ret != ESP_OK) {
            retry_count++;
            if (retry_count < max_retries) {
                log_warning("Set scan parameters failed (attempt %d/%d): %s, retrying...", 
                           retry_count, max_retries, esp_err_to_name(ret));
                vTaskDelay(200 / portTICK_PERIOD_MS);  // Wait 200ms before retry
            } else {
                log_error("Set scan parameters failed after %d attempts: %s", 
                         max_retries, esp_err_to_name(ret));
                return;
            }
        }
    }
    
    log_info("Scan parameters set successfully (attempt %d/%d)", retry_count + 1, max_retries);
    // Note: Actual scan start will happen in ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT event
}

void BLE_stopScanning(void)
{
    if (!ble_scanning) {
        log_warning("Scanning not in progress");
        return;
    }
    
    esp_err_t ret = esp_ble_gap_stop_scanning();
    if (ret != ESP_OK) {
        log_error("Stop scanning failed: %s", esp_err_to_name(ret));
    } else {
        log_info("BLE scanning stopped");
        ble_scanning = false;
    }
}

void BLE_setScanResultCallback(ble_scan_result_cb_t callback)
{
    scan_result_callback = callback;
    log_info("Scan result callback %s", callback ? "set" : "cleared");
}

bool BLE_isScanning(void)
{
    return ble_scanning;
}

bool BLE_isInitialized(void)
{
    return ble_inited;
}

/*******************************************************************************
 * BLE Lock Scanning Helper Functions
 ******************************************************************************/
bool BLE_parseServiceUUID_FFF0(uint8_t *adv_data, uint16_t adv_data_len)
{
    if (adv_data == NULL || adv_data_len == 0) {
        return false;
    }
    
    uint8_t *p = adv_data;
    uint8_t *end = adv_data + adv_data_len;
    
    while (p < end) {
        uint8_t len = *p++;
        if (len == 0 || p + len > end) break;
        
        uint8_t type = *p++;
        len--;
        
        // Type 0x02 = Incomplete List of 16-bit Service UUIDs
        // Type 0x03 = Complete List of 16-bit Service UUIDs
        if (type == 0x02 || type == 0x03) {
            // Parse 16-bit UUIDs (each UUID is 2 bytes, little-endian in BLE)
            for (uint8_t i = 0; i < len; i += 2) {
                if (i + 1 < len) {
                    // BLE stores UUIDs in little-endian
                    uint16_t uuid = (p[i + 1] << 8) | p[i];
                    if (uuid == 0xFFF0) {
                        return true; // Found service UUID 0xFFF0
                    }
                }
            }
        }
        // Type 0x06 = Incomplete List of 128-bit Service UUIDs
        // Type 0x07 = Complete List of 128-bit Service UUIDs
        else if (type == 0x06 || type == 0x07) {
            // Parse 128-bit UUIDs (each UUID is 16 bytes)
            // For 16-bit UUID in 128-bit format: 0000FFF0-0000-1000-8000-00805F9B34FB
            // Bytes 2-3 contain the 16-bit UUID in little-endian
            for (uint8_t i = 0; i < len; i += 16) {
                if (i + 3 < len) {
                    // Check if it's a 16-bit UUID in 128-bit format
                    // Format: 00 00 XX XX 00 00 10 00 80 00 00 80 5F 9B 34 FB
                    if (p[i] == 0x00 && p[i+1] == 0x00 && 
                        p[i+4] == 0x00 && p[i+5] == 0x00 &&
                        p[i+6] == 0x10 && p[i+7] == 0x00) {
                        // Extract 16-bit UUID from bytes 2-3 (little-endian)
                        uint16_t uuid = (p[i + 3] << 8) | p[i + 2];
                        if (uuid == 0xFFF0) {
                            return true; // Found service UUID 0xFFF0
                        }
                    }
                }
            }
        }
        
        p += len;
    }
    
    return false;
}

void BLE_parseLockDeviceInfo(esp_ble_gap_cb_param_t *scan_result, ble_lock_device_t *lock_info)
{
    if (scan_result == NULL || lock_info == NULL) {
        return;
    }
    
    // Copy MAC address
    memcpy(lock_info->mac, scan_result->scan_rst.bda, 6);
    lock_info->rssi = scan_result->scan_rst.rssi;
    lock_info->name[0] = '\0';
    lock_info->has_service_fff0 = false;
    
    if (scan_result->scan_rst.adv_data_len > 0) {
        uint8_t *adv_data = scan_result->scan_rst.ble_adv;
        uint16_t adv_data_len = scan_result->scan_rst.adv_data_len;
        uint8_t *p = adv_data;
        uint8_t *end = adv_data + adv_data_len;
        
        // Check for service UUID 0xFFF0
        lock_info->has_service_fff0 = BLE_parseServiceUUID_FFF0(adv_data, adv_data_len);
        
        // Parse device name
        p = adv_data;
        while (p < end) {
            uint8_t len = *p++;
            if (len == 0 || p + len > end) break;
            
            uint8_t type = *p++;
            len--;
            
            // Type 0x08 = Shortened Local Name, 0x09 = Complete Local Name
            if ((type == 0x08 || type == 0x09) && len > 0) {
                uint8_t name_len = len < 31 ? len : 31;
                memcpy(lock_info->name, p, name_len);
                lock_info->name[name_len] = '\0';
                break; // Found name, stop parsing
            }
            
            p += len;
        }
    }
}

/***********************************************/
