/**
 ******************************************************************************
 * @file    BLE_Mesh_handler.h
 * @author  Sharitek Co.,LTD.
 * @date    December 1, 2023
 ******************************************************************************/

#ifndef __BLE_MESH_HANDLER_H
#define __BLE_MESH_HANDLER_H

/* Includes ------------------------------------------------------------------*/
#include "esp_ble_mesh_defs.h"
#include "esp_ble_mesh_common_api.h"
#include "esp_ble_mesh_networking_api.h"
#include "esp_ble_mesh_provisioning_api.h"
#include "esp_ble_mesh_config_model_api.h"
#include "esp_ble_mesh_generic_model_api.h"
#include "esp_ble_mesh_sensor_model_api.h"
#include "esp_ble_mesh_local_data_operation_api.h"

/* Exported Variables --------------------------------------------------------*/
extern bool s_mobile_join_mesh;
extern bool s_proxy_conect_direct;

/* Exported types ------------------------------------------------------------*/
#define MAX_LEN_MSG_USER_SMARTHIZ       46
#define ADR_MOBILE                      0x0001
#define ADR_GATEWAY_EW3                 0x0030
#define CMD_MOBILE_CHECK_ALIVE_EW3      11

typedef struct
{
    bool checkBleMesh;
    bool bleMesh_bufHardReset;
    bool bleMesh_bufConfigWifi;
} ble_mesh_info_active;

typedef struct
{
    bool state_gateway;         /* State Gateway */
    char netKey_string[34];     /* NetKey Info */
    char appKey_string[34];     /* AppKey Info */
    uint16_t adr_gateway;       /* Address Gateway */
    uint16_t net_idx;           /* NetKey Index */
    uint16_t app_idx;           /* AppKey Index */
    uint16_t element[2];        /* Element Address */
} ble_mesh_info_provision;

typedef enum
{
    TID_NONE,                                           /*!< Command don't use */
    TID_CP_SENSOR_DETECT = 116,                         /*!< Control set check state sensor detect */ 
    TID_UP_SENSOR_DETECT,                               /*!< Update state sensor detect */ 
    TID_CP_STATE_EW3 = 126,                             /*!< Control set state ew3 */ 
    TID_UP_STATE_EW3,                                   /*!< Update state ew3 */
    TID_MAX                                             /*!< Max command */
} stateTransactionId;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define ESP_BLE_MESH_MODEL_PUB_DEFINE_SMARTHIZ(_name, _msg_len, _role)          \
    NET_BUF_SIMPLE_DEFINE_STATIC(bt_mesh_pub_msg_##_name, _msg_len);            \
    static esp_ble_mesh_model_pub_t _name = {                                   \
        .msg = &bt_mesh_pub_msg_##_name,                                        \
        .update = (uint32_t)NULL,                                               \
        .dev_role = _role,                                                      \
    }

#define ESP_BLE_MESH_ELEMENT_SMARTHIZ(_loc, _mods, _vnd_mods)                   \
{                                                                               \
    .location         = (_loc),                                                 \
    .sig_model_count  = ARRAY_SIZE(_mods),                                      \
    .vnd_model_count  = ARRAY_SIZE(_vnd_mods),                                  \
    .sig_models       = (_mods),                                                \
    .vnd_models       = (_vnd_mods),                                            \
}

#define ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(_id, _pub, _op, _user_data)             \
{                                                                               \
    .model_id = (_id),                                                          \
    .pub = _pub,                                                                \
    .op = _op,                                                                  \
    .user_data = _user_data,                                                    \
}

#define ESP_BLE_MESH_MODEL_CFG_SRV_SMARTHIZ(srv_data)                           \
        ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(ESP_BLE_MESH_MODEL_ID_CONFIG_SRV, NULL, NULL, srv_data)

#define ESP_BLE_MESH_MODEL_GEN_LEVEL_SRV_SMARTHIZ(srv_pub, srv_data)            \
        ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(ESP_BLE_MESH_MODEL_ID_GEN_LEVEL_SRV, srv_pub, NULL, srv_data)

#define ESP_BLE_MESH_MODEL_GEN_LEVEL_CLI_SMARTHIZ(cli_pub, cli_data)            \
        ESP_BLE_MESH_SIG_MODEL_SMARTHIZ(ESP_BLE_MESH_MODEL_ID_GEN_LEVEL_CLI, cli_pub, NULL, cli_data)

#define UNICAST_ADDRESS_VALID_SMARTHIZ(adr)         ((adr) > 0x0001 && (adr) < 0x8000)

#define CID_SMARTHIZ    0x6789

#define MSG_SEND_TTL    7
#define MSG_TIMEOUT     500     /* equal to 0 indicates that timeout value from menuconfig will be used, default: 4000ms */
#define MSG_SEND_REL    false
#define MSG_RSSI_REL    80

#define ALL_TO_NODE     ESP_BLE_MESH_ADDR_ALL_NODES         /* send to all node */
#define ALL_TO_PROXY    ESP_BLE_MESH_ADDR_PROXIES           /* send to all proxies node */
#define ALL_TO_FRIEND   ESP_BLE_MESH_ADDR_FRIENDS           /* send to all friends node */
#define ALL_TO_RELAY    ESP_BLE_MESH_ADDR_RELAYS            /* send to all relays node */

#define MAX_APPKEY_LIST CONFIG_BLE_MESH_MODEL_KEY_COUNT     /* equal to value from menuconfig will be used, default: 3 */
#define MAX_SUB_GROUP   CONFIG_BLE_MESH_MODEL_GROUP_COUNT   /* equal to value from menuconfig will be used, default: 3 */

/* Exported functions ------------------------------------------------------- */
void BLE_Mesh_srv_send_level_status_to_mobile(uint8_t tid, int16_t level, uint8_t repeat);
void BLE_Mesh_srv_send_level_set_to_node(uint8_t tid, int16_t level, uint16_t node, uint8_t repeat);

void BLE_Mesh_startControlMode();
void BLE_Mesh_releaseBleMesh();

void BLE_Mesh_PublishDataCommon(char* data, char* property);
bool BLE_Mesh_checkNodeProvisioned();

/* Functions callback ------------------------------------------------------- */
void BLE_Mesh_generic_on_off_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode);
void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode);
void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode);

#endif /*__BLE_MESH_HANDLER_H*/
