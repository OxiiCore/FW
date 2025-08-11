#include "oxii_tid_control.h"
#include "oxii_ble_mesh_config.h"
#include "oxii_ble_mesh_manager.h"

/***************************************************************
 *                      DÀNH CHO GATEWAY
 * ************************************************************/
void oxii_mesh_tid_control_onoff_set(uint16_t addr, uint8_t id, uint8_t state)
{
    uint8_t onoff = (id << 4) | (state & 0x0f);
    uint8_t data[] = {TID_CTRL_ONOFF_SET, OXII_MESH_FLAG_UNACK, onoff};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

void oxii_mesh_tid_control_onoff_on_off_all(uint8_t tid, uint16_t addr)
{
    uint8_t data[] = {tid, OXII_MESH_FLAG_UNACK};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

// Gửi lệnh bật/tắt theo nhãn tới tất cả các node trong mạng
void oxii_mesh_tid_control_onoff_label_sync(uint16_t addr, uint8_t label, uint8_t state)
{
    uint8_t data[] = {TID_CTRL_ONOFF_LABEL_SYNC, OXII_MESH_FLAG_UNACK, label, state};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

// Gửi lệnh cài đặt bật/tắt theo nhãn 
void oxii_mesh_tid_control_onoff_label_set(uint16_t addr, uint8_t label, uint8_t btn_id)
{
    uint8_t data[] = {TID_CTRL_ONOFF_LABEL_SET, OXII_MESH_FLAG_ACK, label, btn_id};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

// Gửi lệnh bật/tắt theo group
void oxii_mesh_tid_control_onoff_group_sync(uint16_t addr, uint16_t group, uint8_t state)
{
    uint8_t data[] = {TID_CTRL_ONOFF_GROUP_SYNC, OXII_MESH_FLAG_UNACK, group >> 8, group & 0xff, state};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

// Gửi lệnh cài đặt bật tắt theo group
void oxii_mesh_tid_control_onoff_group_set(uint16_t addr, uint16_t group, uint8_t act, uint8_t* lid)
{
    uint8_t data[] = {TID_CTRL_ONOFF_GROUP_SET, OXII_MESH_FLAG_ACK, group >> 8, group & 0xff, act, lid[0], lid[1], lid[2], lid[3]};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

// Gửi lệnh cài đặt bật tắt theo liên kết đa thiết bị
void oxii_mesh_tid_control_onoff_group_set_linked_device(uint16_t addr, uint16_t group, uint8_t act, uint8_t* lid)
{
    uint8_t data[] = {TID_CTRL_ONOFF_GROUP_SET_LINKED_DEVICE, OXII_MESH_FLAG_ACK, group >> 8, group & 0xff, act, lid[0], lid[1], lid[2], lid[3]};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

// Gửi lệnh Wifi Wakeup tới node
void oxii_mesh_tid_control_wifi_wakeup(uint16_t addr, uint8_t wifi_wakeup)
{
    uint8_t data[] = {TID_CTRL_WIFI_WAKEUP, OXII_MESH_FLAG_UNACK, wifi_wakeup};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, data, sizeof(data));
}

// Gửi lệnh IR SEND tới node
void oxii_mesh_tid_control_ir_send(uint16_t addr, uint8_t protocol, uint32_t data, uint8_t bits, uint8_t repeat)
{
    uint8_t dataBuffer[] = {TID_CTRL_IR_SEND, OXII_MESH_FLAG_UNACK, protocol, data >> 24, data >> 16, data >> 8, data, bits, repeat};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, dataBuffer, sizeof(dataBuffer));
}

// Gửi lệnh IR HVAC tới node
void oxii_mesh_tid_control_ir_hvac(uint16_t addr, uint8_t vendor, uint8_t power, uint8_t mode, uint8_t temp, uint8_t fan_speed, uint8_t swing_h, uint8_t swing_v)
{
    uint8_t dataBuffer[] = {TID_CTRL_IR_HVAC, OXII_MESH_FLAG_UNACK, vendor, power, mode, temp, fan_speed, swing_h, swing_v};
    
    oxii_ble_mesh_client_send_data(OXII_BLE_MESH_KEY_INDEX_SECONDARY, addr, 
                                    OXII_MESH_MODEL_OP_DATA_RAW, dataBuffer, sizeof(dataBuffer));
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


