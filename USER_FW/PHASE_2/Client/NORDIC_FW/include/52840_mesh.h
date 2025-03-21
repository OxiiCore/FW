
#ifndef _52833_MESH_H_
#define _52833_MESH_H_

#include <zephyr/bluetooth/mesh.h>

#ifdef __cplusplus
extern "C" {
#endif

void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_msg_ctx *data_ctx, struct net_buf_simple *data_buf);
void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_msg_ctx *data_ctx, struct net_buf_simple *data_buf);
bool BLE_Mesh_auto_config_bind_key(uint16_t app_index);

#ifdef __cplusplus
}
#endif

#endif /* _52833_MESH_H_ */