#include "oxii_tid_control.h"
#include "oxii_ble_mesh_manager.h"

/***************************************************************
 *                      DÀNH CHO GATEWAY
 * ************************************************************/
void oxii_mesh_tid_control_onoff_set(uint16_t addr, uint8_t id, uint8_t state)
{
    uint8_t onoff = (id << 4) | (state & 0x0f);
    uint8_t data[3] = {TID_CTRL_ONOFF_SET, OXII_MESH_FLAG_UNACK, onoff};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

void oxii_mesh_tid_control_onoff_on_all(uint16_t addr)
{
    uint8_t data[2] = {TID_CTRL_ONOFF_ON_ALL, OXII_MESH_FLAG_UNACK};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

void oxii_mesh_tid_control_onoff_off_all(uint16_t addr)
{
    uint8_t data[2] = {TID_CTRL_ONOFF_OFF_ALL, OXII_MESH_FLAG_UNACK};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}


/***************************************************************
 *                      DÀNH CHO NODE
 * ************************************************************/
void oxii_mesh_tid_control_onoff_sync(uint16_t addr, uint8_t id, uint8_t state)
{
    uint8_t onoff = (id << 4) | (state & 0x0f);
    uint8_t data[] = {TID_CTRL_ONOFF_SYNC, OXII_MESH_FLAG_UNACK, onoff};

    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}




void oxii_mesh_tid_control_onoff_sync_to_mobile(uint16_t addr, uint8_t id, uint8_t state)
{
    uint8_t data[] = {TID_CTRL_ONOFF_SYNC, OXII_MESH_FLAG_UNACK, id, state};

    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_PRIMARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}



