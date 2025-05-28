#include "oxii_tid_system.h"
#include "oxii_ble_mesh_manager.h"

/***************************************************************
 *                      DÀNH CHO GATEWAY
 * ************************************************************/
void oxii_mesh_tid_system_set_timestamp(uint16_t addr, uint32_t timestamp)
{
    uint8_t data[] = {TID_SYSTEM_TIMESTAMP_SET, OXII_MESH_FLAG_UNACK,
                        timestamp >> 24, timestamp >> 16, timestamp >> 8, timestamp};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

void oxii_mesh_tid_system_confirm_ack(uint16_t addr, uint8_t tid)
{
    uint8_t data[] = {tid, OXII_MESH_FLAG_CONFRM_ACK};

    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

void oxii_mesh_tid_system_send_cronjob(uint16_t addr, uint8_t *buffer, uint8_t len)
{
    uint8_t data[len+2];
    data[0] = TID_SYSTEM_CRONJOB_SET;
    data[1] = OXII_MESH_FLAG_ACK;

    for (uint8_t i = 0; i < len; i++) {
        data[i + 2] = buffer[i];
    }

    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_MPACK, data, sizeof(data));
}


/***************************************************************
 *                      DÀNH CHO NODE
 * ************************************************************/
void oxii_mesh_tid_system_report_alive(uint16_t addr, uint8_t role, uint8_t button_state)
{
    uint8_t data[] = {TID_SYSTEM_ALIVE, OXII_MESH_FLAG_UNACK, role, button_state};

    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

void oxii_mesh_tid_system_get_timestamp(uint16_t addr)
{
    uint8_t data[] = {TID_SYSTEM_TIMESTAMP_GET, OXII_MESH_FLAG_UNACK};

    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

void oxii_mesh_tid_system_sync_device_info(uint16_t addr, uint8_t *buffer, uint8_t len)
{
    uint8_t data[len+2];

    data[0] = TID_SYSTEM_DEVICE_INFO;
    data[1] = OXII_MESH_FLAG_ACK;
    for (uint8_t i = 0; i < len; i++) {
        data[i + 2] = buffer[i];
    }

    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_MPACK, data, sizeof(data));
}




