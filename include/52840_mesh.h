
#ifndef _52833_MESH_H_
#define _52833_MESH_H_

#include <zephyr/bluetooth/mesh.h>

#ifdef __cplusplus
extern "C" {
#endif




void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_msg_ctx *data_ctx, struct net_buf_simple *data_buf);
void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_msg_ctx *data_ctx, struct net_buf_simple *data_buf);
bool BLE_Mesh_auto_config_bind_key(uint16_t app_index);
bool BLE_Mesh_auto_config_app_key(uint16_t net_index, uint16_t app_index);
void BLE_Mesh_generic_on_off_smarthiz_cb(struct bt_mesh_msg_ctx *data_ctx, struct net_buf_simple *data_buf);
void send_to_server_0x4D_send_BH_active( uint8_t tid, uint16_t node, uint8_t end_acive, uint32_t hour_active);
void send_to_update_mesh_button(bool mobile);
void update_led_send_to_app();
void send_to_serrver_data_inint(uint8_t count_alive_static, uint16_t node, uint8_t count_timer);
void send_to_node_cli_array_0x4D(uint16_t node,uint8_t *array_4D, uint16_t len_4D);

int send_data_to_level_mobile_new(uint8_t tid, int16_t lvl, uint16_t node);
int send_data_to_server_on_off_server(uint8_t tid, int16_t lvl, uint16_t node);
int send_data_to_server_on_off_server_8203(uint8_t tid, int16_t lvl, uint16_t node);

void update_state_button_led(uint8_t button_1, uint8_t button_2,uint8_t button_3);
void update_state_button(uint8_t button_1, uint8_t button_2,uint8_t button_3);
void update_state_button_1(uint8_t button_1);
void update_state_button_2(uint8_t button_2);
void update_state_button_3(uint8_t button_3);

#ifdef __cplusplus
}
#endif

#endif /* _52833_MESH_H_ */