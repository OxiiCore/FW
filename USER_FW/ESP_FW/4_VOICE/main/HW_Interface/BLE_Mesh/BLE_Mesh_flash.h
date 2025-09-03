/**
 ******************************************************************************
 * @file    BLE_Mesh_flash.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __BLE_MESH_FLASH_H
#define __BLE_MESH_FLASH_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define NAMESPACE_BLE_MESH_CORE         "mesh_core"

#define NAMESPACE_BLE_MESH_INFO         "mesh_info"
#define KEY_BLE_MESH_PROVISION          "prov_mesh"
#define KEY_BLE_MESH_ACTIVE             "active_mesh"
#define KEY_BLE_MESH_LIST_NODE          "list_node"
#define KEY_BLE_MESH_GROUP              "info_group"
#define KEY_BLE_MESH_CONNECT_MULTI      "connect_multi"
#define KEY_BLE_MESH_CONNECT_MS         "connect_ms"

#define NAMESPACE_BLE_MESH_SCHEDULE     "mesh_cronjob"
#define KEY_BLE_MESH_SCHEDULE           "schedule_mesh"

/* Exported functions ------------------------------------------------------- */
bool BLE_Mesh_saveInfoProvision();
bool BLE_Mesh_loadInfoProvision();
void BLE_Mesh_deleteInfoProvision();
bool BLE_Mesh_saveInfoActive();
bool BLE_Mesh_loadInfoActive();
void BLE_Mesh_deleteInfoActive();
bool BLE_Mesh_saveInfoListNode();
bool BLE_Mesh_loadInfoListNode();
void BLE_Mesh_deleteInfoListNode();
bool BLE_Mesh_saveInfoGroup();
bool BLE_Mesh_loadInfoGroup();
void BLE_Mesh_deleteInfoGroup();
bool BLE_Mesh_saveInfoConnectMulti();
bool BLE_Mesh_loadInfoConnectMulti();
void BLE_Mesh_deleteInfoConnectMulti();
bool BLE_Mesh_saveInfoConnectMasterSlave();
bool BLE_Mesh_loadInfoConnectMasterSlave();
void BLE_Mesh_deleteInfoConnectMasterSlave();
bool BLE_Mesh_saveInfoScheduleMesh();
bool BLE_Mesh_loadInfoScheduleMesh();
void BLE_Mesh_deleteInfoScheduleMesh();

void BLE_Mesh_loadAllData();
void BLE_Mesh_enableBufferHardReset();
void BLE_Mesh_disableBufferHardReset();
void BLE_Mesh_enableBufferConfigWifi();
void BLE_Mesh_disableBufferConfigWifi();
bool BLE_Mesh_comMode(bool state);
bool BLE_Mesh_setNode(uint8_t state);
void BLE_Mesh_logInfoGroup();
void BLE_Mesh_logInfoConnectMulti();
void BLE_Mesh_logInfoConnectMasterSlave();
void BLE_Mesh_logInfoScheduleMesh();
void BLE_Mesh_reportInfoGroup(char *info);
void BLE_Mesh_reportLidGroupArrToString(uint8_t act, uint8_t *arr, uint16_t group, uint8_t status, uint16_t node);
void BLE_Mesh_reportInfoGroupViaBleMesh(uint8_t *info);

uint8_t BLE_Mesh_setGroup(uint8_t list_id, uint16_t group);
uint8_t BLE_Mesh_editGroup(uint8_t list_id, uint16_t group);
uint8_t BLE_Mesh_deleteGroup(uint16_t group);
uint8_t BLE_Mesh_setConnectMulti(uint8_t id, uint16_t key);
uint8_t BLE_Mesh_deleteConnectMulti(uint8_t id, uint16_t key);
uint8_t BLE_Mesh_setConnectMasterSlave(uint8_t id, bool ms, uint16_t key);
uint8_t BLE_Mesh_deleteConnectMasterSlave(uint8_t id, bool ms, uint16_t key);
uint8_t BLE_Mesh_setScheduleMesh(uint8_t idx, uint8_t ena, uint8_t *job, uint8_t wdy, uint8_t bt_sum);
uint8_t BLE_Mesh_deleteScheduleMesh(uint8_t idx);

void BLE_Mesh_deleteAllSetting();
void BLE_Mesh_resetProgressProvisioning();

#ifdef __cplusplus
}
#endif

#endif /*__BLE_MESH_FLASH_H*/
