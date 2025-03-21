/**
 ******************************************************************************
 * @file    BLE_Mesh_flash.h
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/

#ifndef __BLE_MESH_FLASH_H
#define __BLE_MESH_FLASH_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define NAMESPACE_BLE_MESH_CORE     "mesh_core"

#define NAMESPACE_BLE_MESH_INFO     "mesh_info"
#define KEY_BLE_MESH_PROVISION      "prov_mesh"
#define KEY_BLE_MESH_ACTIVE         "active_mesh"

/* Exported functions ------------------------------------------------------- */
bool BLE_Mesh_saveInfoProvision();
bool BLE_Mesh_loadInfoProvision();
void BLE_Mesh_deleteInfoProvision();
bool BLE_Mesh_saveInfoActive();
bool BLE_Mesh_loadInfoActive();
void BLE_Mesh_deleteInfoActive();
void BLE_Mesh_enableBufferHardReset();
void BLE_Mesh_disableBufferHardReset();
void BLE_Mesh_enableBufferConfigWifi();
void BLE_Mesh_disableBufferConfigWifi();
bool BLE_Mesh_comMode(bool state);
void BLE_Mesh_deleteAllSetting();
void BLE_Mesh_resetProgressProvisioning();

#endif /*__BLE_MESH_FLASH_H*/
