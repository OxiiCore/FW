#include "oxii_mesh_data_control.h"
#include "oxii_ble_mesh_manager.h"




void oxii_mesh_system_cmd_report_alive(uint16_t addr, uint8_t role)
{
    uint8_t data[3] = {TID_SYSTEM_ALIVE, OXII_MESH_FLAG_UNACK, role};

    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

void oxii_mesh_system_cmd_get_timestamp(uint16_t addr)
{
    uint8_t data[2] = {TID_SYSTEM_GET_TIMESTAMP, OXII_MESH_FLAG_UNACK};

    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

void oxii_mesh_system_cmd_set_timestamp(uint16_t addr, uint32_t timestamp)
{
    uint8_t data[6] = {TID_SYSTEM_SET_TIMESTAMP, OXII_MESH_FLAG_UNACK,
                        timestamp >> 24, timestamp >> 16, timestamp >> 8, timestamp};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}





