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
    uint8_t data[OXII_MESH_MAX_MSG_SIZE] = {0};

    data[0] = tid;
    data[1] = OXII_MESH_FLAG_ACK;

    for (size_t i = 0; i < length; i++) {   
        data[i+2] = buffer[i];
    }
    
    ESP_LOGI("TID_MESH", "🔍 DEBUG: Gửi cronjob đến node %d, TID=0x%02X, length=%d", addr, tid, length + 2);
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, length + 2);
}