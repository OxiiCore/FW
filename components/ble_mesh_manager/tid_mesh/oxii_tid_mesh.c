#include "oxii_tid_mesh.h"
#include "oxii_ble_mesh_manager.h"


void oxii_mesh_tid_mesh_remove_addr(uint16_t addr)
{
    uint8_t data[] = {TID_MESH_REMOVE_ADDR, OXII_MESH_FLAG_UNACK};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));

}


void oxii_mesh_tid_mesh_send_cmd_from_mqtt(uint16_t addr, uint8_t tid, uint8_t *buffer, uint8_t length)
{
    uint8_t data[OXII_MESH_MAX_MSG_SIZE/2];
    
    if (length + 2 > sizeof(data)) {
        return;
    }

    data[0] = tid;
    data[1] = OXII_MESH_FLAG_ACK;

    memcpy(&data[2], buffer, length);
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, length + 2);
}