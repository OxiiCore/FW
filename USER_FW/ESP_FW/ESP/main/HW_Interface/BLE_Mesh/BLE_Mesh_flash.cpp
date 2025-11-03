/**
 ******************************************************************************
 * @file    BLE_Mesh_flash.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "FlashHandler.h"
#include "WatchDog.h"
#include "wifi_repeater.h"
#include "voiceAuto.h"
#include "HTG_Utility.h"
#include "timeCheck.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "BLE_Mesh_flash"

#ifndef DISABLE_LOG_ALL
#define BLE_MESH_FLASH_LOG_INFO_ON
#endif

#ifdef BLE_MESH_FLASH_LOG_INFO_ON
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
extern uint8_t stateReportNodeAlive;
extern uint32_t timeCheckNodeAlive;

extern bool bleMesh_wifiWakeUp;
extern bool needSendStatusWifiWakeUp;
extern uint32_t timeCheckWifiWakeUp;

extern bool checkUpdateInfoNormalNode;
extern uint32_t timeUpdateInfoNormalNode;
extern uint32_t timeCheckGatewayAlive;

extern ble_mesh_info_active info_active;
extern ble_mesh_info_provision info_provision;
extern info_repeater_t info_repeater;
extern activeVoice_t active_voice;
extern info_gateway_node gateway_node, gateway_node_old;
extern info_normal_node normal_node;
extern ble_mesh_info_group info_group[MAX_GROUP_ONE_NODE];
extern ble_mesh_connect_multi info_conn_multi[MAX_STATE_CONNECT_MULTI];
extern ble_mesh_connect_master_slave info_conn_ms[MAX_STATE_CONNECT_MS];
extern schedule_ble_mesh_t mySchedule_mesh[MAX_SCHEDULE_SETTING];

/*******************************************************************************
 * Ble Mesh Application Functions
 ******************************************************************************/
void BLE_Mesh_initializeParamBleMeshOxii()
{
    // khởi tạo thông tin gateway
    gateway_node.state_connect = true;
    gateway_node.total_node = 0;

    gateway_node_old.state_connect = true;
    gateway_node_old.total_node = 0;

    for (uint8_t i = 0; i < MAX_NODE_IN_ONE_MESH_LOCAL; i++)
    {
        gateway_node.state_common[i].count_disconnect = 0;
        gateway_node.state_common[i].ttl_node = 0;
        gateway_node.state_common[i].rssi_node = 0;
        gateway_node.state_common[i].type_node = 0;
        gateway_node.state_common[i].mqtt_node = 0;
        gateway_node.state_common[i].unicast_node = 0;

        gateway_node_old.state_common[i].count_disconnect = 0;
        gateway_node_old.state_common[i].ttl_node = 0;
        gateway_node_old.state_common[i].rssi_node = 0;
        gateway_node_old.state_common[i].type_node = 0;
        gateway_node_old.state_common[i].mqtt_node = 0;
        gateway_node_old.state_common[i].unicast_node = 0;
    }

    // khởi tạo thông tin node normal
    normal_node.state_connect = false;
    normal_node.count_connect = 0;
}

void BLE_Mesh_resetParamGatewayNode()
{
    stateReportNodeAlive = 0;
    timeCheckNodeAlive = 0;

    gateway_node.state_connect = true;
    gateway_node.total_node = 0;

    gateway_node_old.state_connect = true;
    gateway_node_old.total_node = 0;

    for (uint8_t i = 0; i < MAX_NODE_IN_ONE_MESH_LOCAL; i++)
    {
        gateway_node.state_common[i].count_disconnect = 0;
        gateway_node.state_common[i].ttl_node = 0;
        gateway_node.state_common[i].rssi_node = 0;
        gateway_node.state_common[i].type_node = 0;
        gateway_node.state_common[i].mqtt_node = 0;
        gateway_node.state_common[i].unicast_node = 0;

        gateway_node_old.state_common[i].count_disconnect = 0;
        gateway_node_old.state_common[i].ttl_node = 0;
        gateway_node_old.state_common[i].rssi_node = 0;
        gateway_node_old.state_common[i].type_node = 0;
        gateway_node_old.state_common[i].mqtt_node = 0;
        gateway_node_old.state_common[i].unicast_node = 0;
    }
}

void BLE_Mesh_resetParamNormalNode()
{
    bleMesh_wifiWakeUp = false;
    needSendStatusWifiWakeUp = true;
    timeCheckWifiWakeUp = 0;

    checkUpdateInfoNormalNode = true;
    timeUpdateInfoNormalNode = 0;

    normal_node.state_connect = false;
    normal_node.count_connect = 0;
    timeCheckGatewayAlive = 0;
}

void BLE_Mesh_resetAllParamBleMeshOxii()
{
    BLE_Mesh_resetParamGatewayNode();
    BLE_Mesh_resetParamNormalNode();
}

/*******************************************************************************
 * Ble Mesh Info Provision Functions
 ******************************************************************************/
bool BLE_Mesh_saveInfoProvision()
{
    if (FlashHandler_setData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_PROVISION, &info_provision, sizeof(info_provision)))
    {
        log_info("Set info provision ble mesh ok");
        return true;
    }
    else
    {
        log_error("Set info provision ble mesh fail");
        return false;
    }
}

bool BLE_Mesh_loadInfoProvision()
{
    if (FlashHandler_getData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_PROVISION, &info_provision))
    {
        printf("Get info provision ble mesh ok\n");
        log_warning("net_idx: %d, app_idx %d, element_server: %d, element_client: %d\n", info_provision.net_idx, info_provision.app_idx, 
                                                                                        info_provision.element[0], info_provision.element[1]);
        log_warning("state_gateway: %d, adr_gateway: %d\n", info_provision.state_gateway, info_provision.adr_gateway);
        return true;
    }
    else
    {
        log_error("Get info provision ble mesh: no data\n");
        return false;
    }
}

void BLE_Mesh_deleteInfoProvision()
{
    FlashHandler_eraseData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_PROVISION);
}

/*******************************************************************************
 * Ble Mesh Info Active Functions
 ******************************************************************************/
bool BLE_Mesh_saveInfoActive()
{
    if (FlashHandler_setData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_ACTIVE, &info_active, sizeof(info_active)))
    {
        log_info("Set info active ble mesh ok");
        return true;
    }
    else
    {
        log_error("Set info active ble mesh fail");
        return false;
    }
}

bool BLE_Mesh_loadInfoActive()
{
    if (FlashHandler_getData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_ACTIVE, &info_active))
    {
        printf("Get info active ble mesh ok\n");
        log_warning("State Ble Mesh: %d, Buffer Hard Reset: %d, Buffer Config Wifi: %d\n", info_active.checkBleMesh, info_active.bleMesh_bufHardReset, info_active.bleMesh_bufConfigWifi);
        return true;
    }
    else
    {
        log_error("Get info active ble mesh: no data");
        if (BLE_Mesh_saveInfoActive()) printf("Set Info Active Ble Mesh Default Success\n");
        else printf("Set Info Active Ble Mesh Default Failures\n");
        return false;
    }
}

void BLE_Mesh_deleteInfoActive()
{
    FlashHandler_eraseData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_ACTIVE);
}

/*******************************************************************************
 * Ble Mesh Info List Node Functions
 ******************************************************************************/
bool BLE_Mesh_saveInfoListNode()
{
    if (FlashHandler_setData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_LIST_NODE, &gateway_node_old, sizeof(gateway_node_old)))
    {
        log_info("Set info list node ble mesh ok");
        return true;
    }
    else
    {
        log_error("Set info list node ble mesh fail");
        return false;
    }
}

bool BLE_Mesh_loadInfoListNode()
{
    if (FlashHandler_getData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_LIST_NODE, &gateway_node_old))
    {
        log_info("Get info list node ble mesh ok\n");
        log_info(" State_Connect: %d, Total_Node: %d", gateway_node_old.state_connect, gateway_node_old.total_node);
        for (uint8_t i = 0; i < gateway_node_old.total_node; i++)
        {
            log_info(" Count: %d, TTL: %d, Rssi: %d, Type: %d, Mqtt: %d, Unicast: %d\n", gateway_node_old.state_common[i].count_disconnect, 
                                                                                    gateway_node_old.state_common[i].ttl_node, 
                                                                                    gateway_node_old.state_common[i].rssi_node, 
                                                                                    gateway_node_old.state_common[i].type_node, 
                                                                                    gateway_node_old.state_common[i].mqtt_node, 
                                                                                    gateway_node_old.state_common[i].unicast_node);
        }
        
        // Copy từ gateway_node_old sang gateway_node để khôi phục danh sách node hiện tại
        if (gateway_node_old.total_node > 0)
        {
            gateway_node.state_connect = gateway_node_old.state_connect;
            gateway_node.total_node = gateway_node_old.total_node;
            for (uint8_t i = 0; i < gateway_node_old.total_node; i++)
            {
                gateway_node.state_common[i].count_disconnect = 0; // Reset count disconnect
                gateway_node.state_common[i].ttl_node = gateway_node_old.state_common[i].ttl_node;
                gateway_node.state_common[i].rssi_node = gateway_node_old.state_common[i].rssi_node;
                gateway_node.state_common[i].type_node = gateway_node_old.state_common[i].type_node;
                gateway_node.state_common[i].mqtt_node = gateway_node_old.state_common[i].mqtt_node;
                gateway_node.state_common[i].unicast_node = gateway_node_old.state_common[i].unicast_node;
            }
            // Đánh dấu tất cả node vừa được thấy để bộ dọn stale có thể xóa nếu im lặng quá 30 phút kể từ boot
            BLE_Mesh_markAllNodesSeenNow();
            log_warning("Restored %d nodes from flash to current gateway_node", gateway_node.total_node);
        }
        
        return true;
    }
    else
    {
        log_error("Get info list node ble mesh: no data\n");
        return false;
    }
}

void BLE_Mesh_deleteInfoListNode()
{
    FlashHandler_eraseData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_LIST_NODE);
}

/*******************************************************************************
 * Ble Mesh Info Group Functions
 ******************************************************************************/
bool BLE_Mesh_saveInfoGroup()
{
    if (FlashHandler_setData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_GROUP, &info_group, sizeof(info_group)))
    {
        log_info("Set info group ble mesh ok");
        return true;
    }
    else
    {
        log_error("Set info group ble mesh fail");
        return false;
    }
}

bool BLE_Mesh_loadInfoGroup()
{
    if (FlashHandler_getData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_GROUP, &info_group))
    {
        printf("Get info group ble mesh ok\n");
        BLE_Mesh_logInfoGroup();
        return true;
    }
    else
    {
        log_error("Get info group ble mesh: no data\n");
        return false;
    }
}

void BLE_Mesh_deleteInfoGroup()
{
    FlashHandler_eraseData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_GROUP);
}

/*******************************************************************************
 * Ble Mesh Info Connect Multi Functions
 ******************************************************************************/
bool BLE_Mesh_saveInfoConnectMulti()
{
    if (FlashHandler_setData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_CONNECT_MULTI, &info_conn_multi, sizeof(info_conn_multi)))
    {
        log_info("Set info connect multi ble mesh ok");
        return true;
    }
    else
    {
        log_error("Set info connect multi ble mesh fail");
        return false;
    }
}

bool BLE_Mesh_loadInfoConnectMulti()
{
    if (FlashHandler_getData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_CONNECT_MULTI, &info_conn_multi))
    {
        printf("Get info connect multi ble mesh ok\n");
        BLE_Mesh_logInfoConnectMulti();
        return true;
    }
    else
    {
        log_error("Get info connect multi ble mesh: no data\n");
        return false;
    }
}

void BLE_Mesh_deleteInfoConnectMulti()
{
    FlashHandler_eraseData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_CONNECT_MULTI);
}

/*******************************************************************************
 * Ble Mesh Info Connect Master Slave Functions
 ******************************************************************************/
bool BLE_Mesh_saveInfoConnectMasterSlave()
{
    if (FlashHandler_setData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_CONNECT_MS, &info_conn_ms, sizeof(info_conn_ms)))
    {
        log_info("Set info connect master slave ble mesh ok");
        return true;
    }
    else
    {
        log_error("Set info connect master slave ble mesh fail");
        return false;
    }
}

bool BLE_Mesh_loadInfoConnectMasterSlave()
{
    if (FlashHandler_getData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_CONNECT_MS, &info_conn_ms))
    {
        printf("Get info connect master slave ble mesh ok\n");
        BLE_Mesh_logInfoConnectMasterSlave();
        return true;
    }
    else
    {
        log_error("Get info connect master slave ble mesh: no data\n");
        return false;
    }
}

void BLE_Mesh_deleteInfoConnectMasterSlave()
{
    FlashHandler_eraseData(NAMESPACE_BLE_MESH_INFO, KEY_BLE_MESH_CONNECT_MS);
}

/*******************************************************************************
 * Ble Mesh Info Schedule Mesh Functions
 ******************************************************************************/
bool BLE_Mesh_saveInfoScheduleMesh()
{
    if (FlashHandler_setData(NAMESPACE_BLE_MESH_SCHEDULE, KEY_BLE_MESH_SCHEDULE, &mySchedule_mesh, sizeof(mySchedule_mesh)))
    {
        log_info("Set info schedule ble mesh ok");
        return true;
    }
    else
    {
        log_error("Set info schedule ble mesh fail");
        return false;
    }
}

bool BLE_Mesh_loadInfoScheduleMesh()
{
    if (FlashHandler_getData(NAMESPACE_BLE_MESH_SCHEDULE, KEY_BLE_MESH_SCHEDULE, &mySchedule_mesh))
    {
        printf("Get info schedule ble mesh ok\n");
        return true;
    }
    else
    {
        log_error("Get info schedule ble mesh: no data\n");
        return false;
    }
}

void BLE_Mesh_deleteInfoScheduleMesh()
{
    FlashHandler_eraseData(NAMESPACE_BLE_MESH_SCHEDULE, KEY_BLE_MESH_SCHEDULE);
}

/*******************************************************************************
 * Ble Mesh Other Functions
 ******************************************************************************/
void BLE_Mesh_loadAllData()
{
    BLE_Mesh_initializeParamBleMeshOxii();
    BLE_Mesh_loadInfoActive();
    BLE_Mesh_loadInfoProvision();
    BLE_Mesh_loadInfoListNode();  // Đọc danh sách node từ flash
    BLE_Mesh_loadInfoGroup();
    BLE_Mesh_loadInfoConnectMulti();
    BLE_Mesh_loadInfoConnectMasterSlave();
}

void BLE_Mesh_enableBufferHardReset()
{
    info_active.checkBleMesh = false;
	info_active.bleMesh_bufHardReset = true;
	BLE_Mesh_saveInfoActive();
}

void BLE_Mesh_disableBufferHardReset()
{
    info_active.checkBleMesh = true;
	info_active.bleMesh_bufHardReset = false;
	BLE_Mesh_saveInfoActive();
}

void BLE_Mesh_enableBufferConfigWifi()
{
    info_active.checkBleMesh = false;
	info_active.bleMesh_bufConfigWifi = true;
	BLE_Mesh_saveInfoActive();
}

void BLE_Mesh_disableBufferConfigWifi()
{
    info_active.checkBleMesh = true;
	info_active.bleMesh_bufConfigWifi = false;
	BLE_Mesh_saveInfoActive();
    // khi hủy bộ đệm để cấu hình wifi thì hủy tất cả những bộ đệm liên quan
    info_repeater.changeWifi_Buffer = false;
    Flash_saveInfoRepeater();
    // Voice feature removed
    // active_voice.bufConfigWifi = false;
    // FlashHandler_saveActiveVoice();
}

bool BLE_Mesh_comMode(bool state)
{
    // kiểm tra trạng thái hiện tại
    if (state && info_active.checkBleMesh) 
    {
        log_error("Mode Ble Mesh is running");
        BLE_Mesh_reportAllSetting();
        vTaskDelay(100/portTICK_PERIOD_MS);
        return false;
    }
    else if (state && !info_active.checkBleMesh) 
    {
        info_active.checkBleMesh = true;
        BLE_Mesh_saveInfoActive();
        log_warning("Enable Mode Ble Mesh -> Disable Mode Ble");
    }
    if (!state && !info_active.checkBleMesh) 
    {
        log_error("Mode Ble is running");
        BLE_Mesh_reportAllSetting();
        vTaskDelay(100/portTICK_PERIOD_MS);
        return false;
    }
    else if (!state && info_active.checkBleMesh)
    {
        info_active.checkBleMesh = false;
        BLE_Mesh_saveInfoActive();
        log_warning("Disable Mode Ble Mesh -> Enable Mode Ble");
    }
    BLE_Mesh_reportAllSetting();
    vTaskDelay(100/portTICK_PERIOD_MS);
    return true;
}

bool BLE_Mesh_setNode(uint8_t state)
{
    switch (state)
    {
        case NODE_GATEWAY:
            if (info_provision.state_gateway == NODE_GATEWAY) 
            {
                log_error("State gateway is running");
                BLE_Mesh_reportStatusSetNode(state);
                BLE_Mesh_reportAllSetting();
                return false;
            }
            else if (info_provision.state_gateway == NODE_SUB_GATEWAY) 
            {
                log_warning(" --> Change Sub Gateway -> Gateway Ok");
                info_provision.state_gateway = state;
                BLE_Mesh_saveInfoProvision();
                // khi chuyển từ sub gateway sang gateway thì không cần khởi động lại
                BLE_Mesh_resetAllParamBleMeshOxii();
                BLE_Mesh_reportStatusSetNode(state);
                BLE_Mesh_reportAllSetting();
                return false;
            }
            else if (info_provision.state_gateway == NODE_NORMAL) 
            {
                log_warning(" --> Change Normal Node -> Gateway Ok");
                info_provision.state_gateway = state;
                BLE_Mesh_saveInfoProvision();
                // khi chuyển từ normal node sang gateway thì cần khởi động lại
                BLE_Mesh_resetAllParamBleMeshOxii();
                BLE_Mesh_reportStatusSetNode(state);
                BLE_Mesh_reportAllSetting();
                return true;
            }
            return false;
        case NODE_SUB_GATEWAY:
            if (info_provision.state_gateway == NODE_SUB_GATEWAY) 
            {
                log_error("State sub gateway is running");
                BLE_Mesh_reportStatusSetNode(state);
                BLE_Mesh_reportAllSetting();
                return false;
            }
            else if (info_provision.state_gateway == NODE_GATEWAY) 
            {
                log_warning(" --> Change Gateway -> Sub Gateway Ok");
                info_provision.state_gateway = state;
                BLE_Mesh_saveInfoProvision();
                // khi chuyển từ gateway sang sub gateway thì không cần khởi động lại
                BLE_Mesh_resetAllParamBleMeshOxii();
                BLE_Mesh_reportStatusSetNode(state);
                BLE_Mesh_reportAllSetting();
                return false;
            }
            else if (info_provision.state_gateway == NODE_NORMAL) 
            {
                log_warning(" --> Change Normal Node -> Sub Gateway Ok");
                info_provision.state_gateway = state;
                BLE_Mesh_saveInfoProvision();
                // khi chuyển từ normal node sang sub gateway thì cần khởi động lại
                BLE_Mesh_resetAllParamBleMeshOxii();
                BLE_Mesh_reportStatusSetNode(state);
                BLE_Mesh_reportAllSetting();
                return true;
            }
            return false;
        case NODE_NORMAL:
            if (info_provision.state_gateway == NODE_NORMAL) 
            {
                log_error("State node normal is running");
                BLE_Mesh_reportStatusSetNode(state);
                BLE_Mesh_reportAllSetting();
                return false;
            }
            else if ((info_provision.state_gateway == NODE_GATEWAY) || (info_provision.state_gateway == NODE_SUB_GATEWAY))
            {
                log_warning(" --> Change %s -> Normal Node Invalid", info_provision.state_gateway == NODE_GATEWAY ? "Gateway" : "Sub Gateway");
                // info_provision.state_gateway = state;
                // BLE_Mesh_saveInfoProvision();
                // // khi chuyển từ gateway or sub gateway sang normal node thì không cần khởi động lại
                // BLE_Mesh_resetAllParamBleMeshOxii();
                // BLE_Mesh_reportStatusSetNode(state);
                // BLE_Mesh_reportAllSetting();
                return false;
            }
            return false;
        default:
            log_error("Set State Node Invalid");
            BLE_Mesh_reportStatusSetNode(0);
            vTaskDelay(100/portTICK_PERIOD_MS);
            return false;
    }
}

void BLE_Mesh_logInfoGroup()
{
    for (uint8_t i = 0; i < MAX_GROUP_ONE_NODE; i++)
    {
        printf(" Group_%d: %d, Info: ID_1 %s, ID_2 %s, ID_3 %s, ID_4 %s\n", i+1, info_group[i].group, info_group[i].lid[0] == 0 ? "-" : "Yes", 
                                                                                        info_group[i].lid[1] == 0 ? "-" : "Yes", 
                                                                                        info_group[i].lid[2] == 0 ? "-" : "Yes", 
                                                                                        info_group[i].lid[3] == 0 ? "-" : "Yes");
    }
}

void BLE_Mesh_logInfoConnectMulti()
{
    for (uint8_t i = 0; i < MAX_STATE_CONNECT_MULTI; i++)
    {
        printf(" Id: %d, State: %s, Key: %d\n", i+1, info_conn_multi[i].state == true ? "Yes" : "No", info_conn_multi[i].key);
    }
}

void BLE_Mesh_logInfoConnectMasterSlave()
{
    for (uint8_t i = 0; i < MAX_STATE_CONNECT_MS; i++)
    {
        printf(" Id: %d, State: %s, Master: %d, Key: %d\n", i+1, info_conn_ms[i].state == true ? "Yes" : "No", info_conn_ms[i].master, info_conn_ms[i].key);
    }
}

void BLE_Mesh_logInfoScheduleMesh()
{
    for (uint8_t i = 0; i < MAX_SCHEDULE_SETTING; i++)
    {
        printf(" %d. Enable: %s, No_Repeat: %d, Type: %d, Bt_Sum: %d, Job: %d %d %d %d, Weekday: [%d-%d-%d-%d-%d-%d-%d]\n", i+1, 
                                                                                                                            mySchedule_mesh[i].enable == true ? "Yes" : "No", 
                                                                                                                            mySchedule_mesh[i].no_repeat, 
                                                                                                                            mySchedule_mesh[i].type, 
                                                                                                                            mySchedule_mesh[i].bt_sum, 
                                                                                                                            mySchedule_mesh[i].job.day, 
                                                                                                                            mySchedule_mesh[i].job.month, 
                                                                                                                            mySchedule_mesh[i].job.hour, 
                                                                                                                            mySchedule_mesh[i].job.minute, 
                                                                                                                            mySchedule_mesh[i].weekday[0], 
                                                                                                                            mySchedule_mesh[i].weekday[1], 
                                                                                                                            mySchedule_mesh[i].weekday[2], 
                                                                                                                            mySchedule_mesh[i].weekday[3], 
                                                                                                                            mySchedule_mesh[i].weekday[4], 
                                                                                                                            mySchedule_mesh[i].weekday[5], 
                                                                                                                            mySchedule_mesh[i].weekday[6]);
    }
}

void BLE_Mesh_reportInfoGroup(char *info)
{
    sprintf(info, "[");
    char buf[50] = "";
    for (uint8_t i = 0; i < MAX_GROUP_ONE_NODE; i++)
    {
        if (info_group[i].group != 0) 
        {
            sprintf(buf, "{\"g\":%d,\"l\":[", info_group[i].group);
            char buf_sub[10] = "";
            for (uint8_t j = 0; j < 4; j++)
            {
                if (info_group[i].lid[j] == 1) {
                    sprintf(buf_sub, "%d,", j+1);
                    strcat(buf, buf_sub);
                }
            }
            buf[strlen(buf) - 1] = '\0'; //remove ','
            strcat(buf, "]},");
            strcat(info, buf);
        }
    }
    *(info + strlen(info) - 1) = ']'; //replace ',' -> ']'
}

void BLE_Mesh_reportLidGroupArrToString(uint8_t act, uint8_t *arr, uint16_t group, uint8_t status, uint16_t node)
{
    ble_mesh_info_group info_temp[MAX_GROUP_ONE_NODE] = {0};
    for (uint8_t i = 0; i < MAX_GROUP_ONE_NODE; i++)
    {
        info_temp[i].group = oxii_read_uint16_t(arr, i*3);
        uint8_t lid_temp = oxii_read_uint8_t(arr, i*3+2);
        for (uint8_t j = 0; j < 4; j++)
        {
            if (OXII_GET_BIT(lid_temp, j) == 1) info_temp[i].lid[j] = 1;
            else info_temp[i].lid[j] = 0;
        }            
    }

    char *data_temp = (char*) heap_caps_malloc(500, MALLOC_CAP_SPIRAM);
    sprintf(data_temp, "[");
    char buf[50] = "";
    for (uint8_t k = 0; k < MAX_GROUP_ONE_NODE; k++)
    {
        if (info_temp[k].group != 0) 
        {
            sprintf(buf, "{\"g\":%d,\"l\":[", info_temp[k].group);
            char buf_sub[10] = "";
            for (uint8_t t = 0; t < 4; t++)
            {
                if (info_temp[k].lid[t] == 1) {
                    sprintf(buf_sub, "%d,", t+1);
                    strcat(buf, buf_sub);
                }
            }
            buf[strlen(buf) - 1] = '\0'; //remove ','
            strcat(buf, "]},");
            strcat(data_temp, buf);
        }
    }
    *(data_temp + strlen(data_temp) - 1) = ']'; //replace ',' -> ']'

    BLE_Mesh_reportStatusConfigGroup(act, group, status, data_temp, node);
    heap_caps_free(data_temp);
}

void BLE_Mesh_reportInfoGroupViaBleMesh(uint8_t *info)
{
    for (uint8_t i = 0; i < MAX_GROUP_ONE_NODE; i++)
    {
        if (info_group[i].group != 0) 
        {
            info[i*3] = (info_group[i].group) & 0xff;
            info[i*3+1] = (info_group[i].group>>8) & 0xff;
            info[i*3+2] = 0;
            for (uint8_t j = 0; j < 4; j++)
            {
                if (info_group[i].lid[j] == 1) OXII_SET_BIT(info[i*3+2], j);
                else OXII_CLEAR_BIT(info[i*3+2], j);
            }
        }
    }
}

uint8_t BLE_Mesh_setGroup(uint8_t list_id, uint16_t group)
{
    // kiểm tra group trùng lặp
    for (uint8_t find = 0; find < MAX_GROUP_ONE_NODE; find++)
    {
        if (group == info_group[find].group) 
        {
            log_error(" -> group: %d duplicate, locate %d", group, find+1);
            return CONFIG_GROUP_DUPLICATE;
        }
    }
    // kiểm tra bộ nhớ group
    for (uint8_t i = 0; i < MAX_GROUP_ONE_NODE; i++)
    {
        if (info_group[i].group == 0) 
        {
            Oxii_Print_Binary(list_id);
            info_group[i].group = group;
            uint8_t list_id_t = list_id & 0x0F;
            for (uint8_t j = 0; j < 4; j++)
            {
                if (OXII_GET_BIT(list_id_t, j) == 1) info_group[i].lid[j] = 1;
                else info_group[i].lid[j] = 0;
            }
            BLE_Mesh_saveInfoGroup();
            BLE_Mesh_logInfoGroup();
            return CONFIG_GROUP_SUCCESS;
        }
    }
    log_error(" -> full memory group");
    return CONFIG_GROUP_FULL;
}

uint8_t BLE_Mesh_editGroup(uint8_t list_id, uint16_t group)
{
    // kiểm tra group có trong bộ nhớ không
    for (uint8_t find = 0; find < MAX_GROUP_ONE_NODE; find++)
    {
        if (group == info_group[find].group) 
        {
            Oxii_Print_Binary(list_id);
            uint8_t list_id_t = list_id & 0x0F;
            for (uint8_t i = 0; i < 4; i++)
            {
                if (OXII_GET_BIT(list_id_t, i) == 1) info_group[find].lid[i] = 1;
                else info_group[find].lid[i] = 0;
            }
            BLE_Mesh_saveInfoGroup();
            BLE_Mesh_logInfoGroup();
            return CONFIG_GROUP_SUCCESS;
        }
    }

    log_error(" -> not find group %d in memory", group);
    return CONFIG_GROUP_UNDUPLICATE;
}

uint8_t BLE_Mesh_deleteGroup(uint16_t group)
{
    for (uint8_t find = 0; find < MAX_GROUP_ONE_NODE; find++)
    {
        if (group == info_group[find].group) 
        {
            log_warning(" -> find group: %d locate %d", group, find+1);
            info_group[find].group = 0;
            info_group[find].lid[0] = 0;
            info_group[find].lid[1] = 0;
            info_group[find].lid[2] = 0;
            info_group[find].lid[3] = 0;

            BLE_Mesh_saveInfoGroup();
            BLE_Mesh_logInfoGroup();
            return CONFIG_GROUP_SUCCESS;
        }
    }

    log_error(" -> not find group %d in memory", group);
    return CONFIG_GROUP_UNDUPLICATE;
}

uint8_t BLE_Mesh_setConnectMulti(uint8_t id, uint16_t key)
{
    info_conn_multi[id-1].state = true;
    info_conn_multi[id-1].key = key;
    BLE_Mesh_saveInfoConnectMulti();
    BLE_Mesh_logInfoConnectMulti();
    return CONN_MUL_SUCCESS;
}

uint8_t BLE_Mesh_deleteConnectMulti(uint8_t id, uint16_t key)
{
    info_conn_multi[id-1].state = false;
    info_conn_multi[id-1].key = 0;
    BLE_Mesh_saveInfoConnectMulti();
    BLE_Mesh_logInfoConnectMulti();
    return CONN_MUL_SUCCESS;
}

uint8_t BLE_Mesh_setConnectMasterSlave(uint8_t id, bool ms, uint16_t key)
{
    info_conn_ms[id-1].state = true;
    info_conn_ms[id-1].master = ms;
    info_conn_ms[id-1].key = key;
    BLE_Mesh_saveInfoConnectMasterSlave();
    BLE_Mesh_logInfoConnectMasterSlave();
    return CONN_MS_SUCCESS;
}

uint8_t BLE_Mesh_deleteConnectMasterSlave(uint8_t id, bool ms, uint16_t key)
{
    info_conn_ms[id-1].state = false;
    info_conn_ms[id-1].master = false;
    info_conn_ms[id-1].key = 0;
    BLE_Mesh_saveInfoConnectMasterSlave();
    BLE_Mesh_logInfoConnectMasterSlave();
    return CONN_MS_SUCCESS;
}

uint8_t BLE_Mesh_setScheduleMesh(uint8_t idx, uint8_t ena, uint8_t *job, uint8_t wdy, uint8_t bt_sum)
{
    if ((job[0] != 0) && (job[1] != 0) && (wdy == 0) && (bt_sum >= 16)) 
    {
        mySchedule_mesh[idx].type = SCH_TYPE_NO_REPEAT;
        mySchedule_mesh[idx].enable = (bool)ena;
        mySchedule_mesh[idx].no_repeat = false;
        mySchedule_mesh[idx].job.day = job[0];
        mySchedule_mesh[idx].job.month = job[1];
        mySchedule_mesh[idx].job.hour = job[2];
        mySchedule_mesh[idx].job.minute = job[3];

        for (uint8_t i = 0; i < 7; i++)
        {
            mySchedule_mesh[idx].weekday[i] = 0;
        }

        mySchedule_mesh[idx].bt_sum = bt_sum;

        BLE_Mesh_logInfoScheduleMesh();
        BLE_Mesh_saveInfoScheduleMesh();
        return SCH_SUCCESS;
    }
    else if ((job[0] == 0) && (job[1] == 0) && (wdy != 0) && (bt_sum >= 16)) 
    {
        if ((wdy == 0x7F) || (wdy == 0xFF)) mySchedule_mesh[idx].type = SCH_TYPE_ALWAY;
        else mySchedule_mesh[idx].type = SCH_TYPE_CONDITION;

        mySchedule_mesh[idx].enable = (bool)ena;
        mySchedule_mesh[idx].no_repeat = false;
        mySchedule_mesh[idx].job.day = 0;
        mySchedule_mesh[idx].job.month = 0;
        mySchedule_mesh[idx].job.hour = job[2];
        mySchedule_mesh[idx].job.minute = job[3];

        for (uint8_t i = 0; i < 7; i++)
        {
            if (OXII_GET_BIT(wdy, i) == 1) mySchedule_mesh[idx].weekday[i] = 1;
            else mySchedule_mesh[idx].weekday[i] = 0;
        }

        mySchedule_mesh[idx].bt_sum = bt_sum;

        BLE_Mesh_logInfoScheduleMesh();
        BLE_Mesh_saveInfoScheduleMesh();
        return SCH_SUCCESS;
    }
    
    log_error("Setting Schedule Ble Mesh Invalid");
    return SCH_INVALID;
}

uint8_t BLE_Mesh_deleteScheduleMesh(uint8_t idx)
{
    mySchedule_mesh[idx].type = SCH_TYPE_NONE;
    mySchedule_mesh[idx].enable = false;
    mySchedule_mesh[idx].no_repeat = false;
    mySchedule_mesh[idx].job.day = 0;
    mySchedule_mesh[idx].job.month = 0;
    mySchedule_mesh[idx].job.hour = 0;
    mySchedule_mesh[idx].job.minute = 0;

    for (uint8_t i = 0; i < 7; i++)
    {
        mySchedule_mesh[idx].weekday[i] = 0;
    }

    mySchedule_mesh[idx].bt_sum = 0;

    BLE_Mesh_logInfoScheduleMesh();
    BLE_Mesh_saveInfoScheduleMesh();
    return SCH_SUCCESS;
}

void BLE_Mesh_deleteAllSetting()
{
    FlashHandler_eraseAllData(NAMESPACE_BLE_MESH_CORE);
    FlashHandler_eraseAllData(NAMESPACE_BLE_MESH_INFO);
    FlashHandler_eraseAllData(NAMESPACE_BLE_MESH_SCHEDULE);
    BLE_Mesh_reportStateProvisioning("", "", false);
}

void BLE_Mesh_resetProgressProvisioning()
{
    FlashHandler_eraseAllData(NAMESPACE_BLE_MESH_CORE);
    BLE_Mesh_deleteInfoProvision();
    BLE_Mesh_deleteInfoListNode();
    BLE_Mesh_deleteInfoGroup();
    BLE_Mesh_deleteInfoConnectMulti();
    BLE_Mesh_deleteInfoConnectMasterSlave();
    BLE_Mesh_reportStateProvisioning("", "", false);
    ESP_resetChip();
}

/***********************************************/