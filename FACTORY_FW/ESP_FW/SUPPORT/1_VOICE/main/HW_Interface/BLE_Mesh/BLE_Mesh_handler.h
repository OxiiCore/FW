
#ifndef __BLE_MESH_HANDLER_H
#define __BLE_MESH_HANDLER_H

#include "BLE_Mesh_flash.h"
#include "esp_ble_mesh_sensor_model_api.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CID_ESP 0x02E5
#define MSG_SEND_TTL 7
#define MSG_SEND_REL false
#define MSG_TIMEOUT 0   // 0 indicates that timeout value from menuconfig will be used
#define ALL_TO_NODE 0xFFFF  // send to all node
#define MAX_ELEMENT 5
#define MAX_GROUP 5

void BLE_Mesh_info_store();
void BLE_Mesh_info_restore();
void BLE_Mesh_set_msg_common(esp_ble_mesh_client_common_param_t *common, esp_ble_mesh_model_t *model, uint32_t opcode, uint16_t node);
void BLE_Mesh_send_gen_onoff_set(uint8_t state, uint16_t node);
void BLE_Mesh_send_sensor_message_get(uint16_t node);
void BLE_Mesh_prov_complete(uint16_t net_idx, uint16_t addr, uint8_t flags, uint32_t iv_index);
void BLE_Mesh_bluetoothInit();
void BLE_Mesh_getDeviceUUID(uint8_t *dev_uuid);
void BLE_Mesh_Init();
void BLE_Mesh_start();
void BLE_Mesh_startBLEMeshControlMode();

#ifdef __cplusplus
}
#endif

#endif /* __BLE_MESH_HANDLER_H */
