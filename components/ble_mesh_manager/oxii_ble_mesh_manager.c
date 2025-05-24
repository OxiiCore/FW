#include "oxii_ble_mesh_manager.h"
#include <string.h>
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_mac.h"
#include "esp_gap_ble_api.h"

#include "esp_ble_mesh_defs.h"
#include "esp_ble_mesh_common_api.h"
#include "esp_ble_mesh_networking_api.h"
#include "esP_ble_mesh_proxy_api.h"
#include "esp_ble_mesh_provisioning_api.h"
#include "esp_ble_mesh_config_model_api.h"
#include "esp_ble_mesh_generic_model_api.h"
#include "esp_ble_mesh_local_data_operation_api.h"

static const char *TAG = "BLE_MESH_MANAGER";

/* Oxii Mesh Model -------------------------------------*/
static esp_ble_mesh_model_op_t model_op_svr[] = {
    ESP_BLE_MESH_MODEL_OP(OXII_MESH_MODEL_OP_DATA_RAW, 2),
    ESP_BLE_MESH_MODEL_OP(OXII_MESH_MODEL_OP_DATA_MPACK, 10),
    ESP_BLE_MESH_MODEL_OP_END,
};

// Bởi vì client (sender) chỉ gửi nên nó nhận là status
// do đó OPCODE là status 
static esp_ble_mesh_model_op_t model_op_cli[] = {
    ESP_BLE_MESH_MODEL_OP(OXII_MESH_MODEL_OP_STATUS, 1),
    ESP_BLE_MESH_MODEL_OP_END,
};


static esp_ble_mesh_client_t model_client;

esp_ble_mesh_model_t oxii_models[] = {
    ESP_BLE_MESH_VENDOR_MODEL(CID_SMARTHIZ, OXII_MESH_MODEL_ID_SERVER,
                              model_op_svr, NULL, NULL),
    ESP_BLE_MESH_VENDOR_MODEL(CID_SMARTHIZ, OXII_MESH_MODEL_ID_CLIENT,
                              model_op_cli, NULL, &model_client),
};


/* Config Server --------------------------------------------*/
static esp_ble_mesh_cfg_srv_t config_server = {
    /* 2 transmissions with 20ms interval */
    .net_transmit = ESP_BLE_MESH_TRANSMIT(2, 20),
    .relay = ESP_BLE_MESH_RELAY_ENABLED,
    .relay_retransmit = ESP_BLE_MESH_TRANSMIT(2, 20),
    .beacon = ESP_BLE_MESH_BEACON_ENABLED,
#if defined(CONFIG_BLE_MESH_GATT_PROXY_SERVER)
    .gatt_proxy = ESP_BLE_MESH_GATT_PROXY_ENABLED,
#else
    .gatt_proxy = ESP_BLE_MESH_GATT_PROXY_NOT_SUPPORTED,
#endif
    .friend_state = ESP_BLE_MESH_FRIEND_NOT_SUPPORTED,
    .default_ttl = 3,
};
static esp_ble_mesh_model_t root_models[] = {
    ESP_BLE_MESH_MODEL_CFG_SRV(&config_server),
};
static esp_ble_mesh_elem_t elements[] = {
    ESP_BLE_MESH_ELEMENT(0, root_models, oxii_models),
};

static esp_ble_mesh_comp_t composition = {
    .cid = CID_SMARTHIZ,
    .element_count = ARRAY_SIZE(elements),
    .elements = elements,
};

static uint8_t dev_uuid[16] = {0xdd, 0xde};
static uint8_t app_key_primary[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static uint8_t app_key_secondary[16] = {'H', 'A', 'T', 'H', 'U', 'Y', 'C', 'H', 'I', 'D', 'U', 'C', 'H', 'U', 'Y', '@'};
static esp_ble_mesh_prov_t provision = {
    .uuid = dev_uuid,
};
static uint8_t model_idx_to_bind,
               key_idx_to_bind = OXII_BLE_MESH_KEY_INDEX_PRIMARY;
static oxii_onboard_process_t onboard;
static oxii_mesh_node_prov_t node_prov;
static QueueHandle_t ble_mesh_queue = NULL;

static void oxii_ble_mesh_provisioning_cb(esp_ble_mesh_prov_cb_event_t event,
                                          esp_ble_mesh_prov_cb_param_t *param)
{
    switch (event)
    {
        case ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT:
            // Các thông số đều được restore lại ở lần khởi động tiếp theo
            // 1. Net key và net index
            // 2. App key và app index
            // 3. Primary address - được gọi là node address
            // 4. Tất cả model đã bind
            if (onboard == OXII_ONBOARD_PROCESS_CFG_MESH_DONE) {
                break;
            }
            
            node_prov.addr = param->node_prov_complete.addr;
            node_prov.net_idx = param->node_prov_complete.net_idx;
            memcpy(node_prov.net_key, param->node_prov_complete.net_key, 16);
            model_idx_to_bind = 0;
            // 1. Thêm AppKey cục bộ
            memcpy(node_prov.app_key, app_key_primary, 16);
            esp_ble_mesh_node_add_local_app_key(node_prov.app_key, node_prov.net_idx, node_prov.app_idx);
            break;

        case ESP_BLE_MESH_NODE_ADD_LOCAL_APP_KEY_COMP_EVT: // Khi chạy API esp_ble_mesh_node_add_local_app_key
            if (param->node_add_app_key_comp.err_code) {
                ESP_LOGE(TAG, "Không thể thêm AppKey cục bộ");
                break;
            }
            // 2. Bind AppKey vào Model
            // Bạn cần lặp qua các model bạn muốn bind hoặc bind cụ thể.
            // Ví dụ: Bind vào Generic RAW Server model trên element chính.
            // Địa chỉ element đầu tiên là địa chỉ unicast của node.
            uint8_t index = param->node_prov_complete.net_idx;
            ESP_LOGW(TAG, "Bind AppKey vào Model với Net Index: %d", index);
            if (model_idx_to_bind == 0) {
                esp_ble_mesh_node_bind_app_key_to_local_model(node_prov.addr,
                                                            CID_SMARTHIZ,
                                                            OXII_MESH_MODEL_ID_SERVER,
                                                            key_idx_to_bind); 
            }
            break;

        case ESP_BLE_MESH_NODE_BIND_APP_KEY_TO_MODEL_COMP_EVT: {// Khi bind app key vào model thành công
            if (model_idx_to_bind == 0) {
                ESP_LOGW(TAG, "Bind AppKey vào Model với Net Index: %d", key_idx_to_bind);
                esp_ble_mesh_node_bind_app_key_to_local_model(node_prov.addr,
                                                            CID_SMARTHIZ,
                                                            OXII_MESH_MODEL_ID_CLIENT,
                                                            key_idx_to_bind);
                model_idx_to_bind++;
            } else if (model_idx_to_bind == 1) {
                if (key_idx_to_bind == OXII_BLE_MESH_KEY_INDEX_PRIMARY) {
                    ESP_LOGW(TAG, "Tiến hành thêm NetKey và AppKey cục bộ");
                    // Tạo Netkey từ Unicast của Gateway
                    uint8_t low, high;
                    if (node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY) {
                        low = node_prov.addr & 0x00FF;
                        high = (node_prov.addr >> 8) & 0x00FF;
                    } else {
                        low = node_prov.g_addr & 0x00FF;
                        high = (node_prov.g_addr >> 8) & 0x00FF;
                    }
                    uint8_t net_key_secondary[16];
                    printf("Net Key Secondary: ");
                    for (uint8_t i = 0; i < 16; i++) {
                        net_key_secondary[i] = ((i % 2) == 0) ? low : high;
                        printf("0x%02x", net_key_secondary[i]);
                    }
                    printf("\r\n");
                    esp_ble_mesh_node_add_local_net_key(net_key_secondary, OXII_BLE_MESH_KEY_INDEX_SECONDARY);
                } else {
                    // -> Hiện tại đã hoàn thành bind model -> Restart
                    onboard = OXII_ONBOARD_PROCESS_CFG_MESH_DONE;
                    oxii_database_write_onboard_process(onboard);
                    // Lưu lại thông tin để đẩy lên BE, xác nhận đây là Gateway
                    oxii_database_write_mesh_node_prov(node_prov);
                    vTaskDelay(50 / portTICK_PERIOD_MS);
                    // -> Restart để chạy đúng ROLE
                    esp_restart();
                }
            }
            break;
        }
        case ESP_BLE_MESH_NODE_ADD_LOCAL_NET_KEY_COMP_EVT:
            ESP_LOGW(TAG, "Thêm NetKey cục bộ thành công -> Add AppKey cục bộ");
            model_idx_to_bind = 0;
            key_idx_to_bind = OXII_BLE_MESH_KEY_INDEX_SECONDARY;
            esp_ble_mesh_node_add_local_app_key(app_key_secondary, 
                                                OXII_BLE_MESH_KEY_INDEX_SECONDARY, 
                                                OXII_BLE_MESH_KEY_INDEX_SECONDARY);
            break;

        default:
            break;
    }
}

// Nhận được lệnh Set/Get chính là Server; Server chỉ gửi lại lệnh Status
static void oxii_ble_mesh_callback(esp_ble_mesh_model_cb_event_t event,
                                   esp_ble_mesh_model_cb_param_t *param)
{
    ESP_LOGW(TAG, "oxii_ble_mesh_callback event %d", event);

    switch (event) {
        case ESP_BLE_MESH_MODEL_OPERATION_EVT: {
            ESP_LOGW(TAG, "Model ID %d, Opcode %ld", param->model_operation.model->model_id,
                                                    param->model_operation.opcode);
            oxii_ble_node_info_t msg = {
                                .addr = param->model_operation.ctx->addr,
                                .ttl = param->model_operation.ctx->recv_ttl,
                                .rssi = param->model_operation.ctx->recv_rssi,
                                .role = OXII_BLE_MESH_ROLE_NODE,
                                .length = (param->model_operation.length < OXII_MESH_MAX_MSG_SIZE) 
                                    ? param->model_operation.length : OXII_MESH_MAX_MSG_SIZE,
                                .opcode = param->model_operation.opcode,
                            };
            memcpy(msg.data, param->model_operation.msg, 
                    (param->model_operation.length < OXII_MESH_MAX_MSG_SIZE) 
                    ? param->model_operation.length : OXII_MESH_MAX_MSG_SIZE);

            if (ble_mesh_queue == NULL) {
                break;
            }
            if (xQueueSend(ble_mesh_queue, &msg, portMAX_DELAY) != pdTRUE) {
                ESP_LOGW(TAG, "Queue full. Message dropped.");
            }
            break;
        }
        case ESP_BLE_MESH_MODEL_SEND_COMP_EVT:
            if (param->model_send_comp.err_code) {
                ESP_LOGE(TAG, "Failed to send message 0x%06" PRIx32, param->model_send_comp.opcode);
                break;
            }
            ESP_LOGI(TAG, "Send 0x%06" PRIx32, param->model_send_comp.opcode);
            break;
        case ESP_BLE_MESH_CLIENT_MODEL_RECV_PUBLISH_MSG_EVT:
            ESP_LOGI(TAG, "Receive publish message 0x%06" PRIx32, param->client_recv_publish_msg.opcode);
            break;
        case ESP_BLE_MESH_CLIENT_MODEL_SEND_TIMEOUT_EVT:
            ESP_LOGW(TAG, "Client message 0x%06" PRIx32 " timeout", param->client_send_timeout.opcode);
            break;
        default:
            ESP_LOGE(TAG, "Unknown Generic Server event 0x%02x", event);
            break;
    }
}

void oxii_ble_mesh_init(char *device_name, oxii_onboard_process_t ob_process)
{
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();

    // Gọi từ đầu vì khi mesh_init sẽ gọi callback oxii_ble_mesh_provisioning_cb
    // ngay lặp tức nếu đã provisioned
    onboard = ob_process;

    esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
    esp_bt_controller_init(&bt_cfg);
    esp_bt_controller_enable(ESP_BT_MODE_BLE);
    esp_bluedroid_init();
    esp_bluedroid_enable();

    // Tạo Device UUID từ địa chỉ MAC
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_BT);
    memcpy(dev_uuid + 10, mac, 6); // UUID format theo tiêu chuẩn
    node_prov = oxii_database_read_mesh_node_prov();

    esp_ble_mesh_register_prov_callback(oxii_ble_mesh_provisioning_cb);
    esp_ble_mesh_register_custom_model_callback(oxii_ble_mesh_callback);

    esp_ble_mesh_init(&provision, &composition);

    esp_ble_mesh_client_model_init(&oxii_models[1]);
    
    char name[30] = "";
    if (onboard == OXII_ONBOARD_PROCESS_PROVISIONING) {
        sprintf(name, "SMT-%s-M2", device_name);
        esp_ble_mesh_set_unprovisioned_device_name(name);
        esp_ble_mesh_node_prov_enable((esp_ble_mesh_prov_bearer_t)
                                (ESP_BLE_MESH_PROV_ADV | ESP_BLE_MESH_PROV_GATT));
    } else if (onboard == OXII_ONBOARD_PROCESS_CFG_MESH_DONE) {
        if (node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY) {
            sprintf(name, "SMT-%s-%d", device_name, node_prov.addr);
            esp_ble_gap_set_device_name(name);
            esp_ble_mesh_model_subscribe_group_addr(node_prov.addr, CID_SMARTHIZ,
                                                    OXII_MESH_MODEL_ID_SERVER,
                                                    OXII_MESH_GATEWAY_G_ADDR);
            esp_ble_mesh_model_subscribe_group_addr(node_prov.addr, CID_SMARTHIZ,
                                                    OXII_MESH_MODEL_ID_CLIENT,
                                                    OXII_MESH_GATEWAY_G_ADDR);
        } else {
            esp_ble_mesh_proxy_gatt_disable();
        }
    }
}

void oxii_ble_mesh_queue_init(QueueHandle_t queue)
{
    if (ble_mesh_queue == NULL) {
        ble_mesh_queue = queue;
    }
}

void oxii_ble_mesh_client_send_data(uint8_t key_idx, uint16_t addr, uint32_t opcode, uint8_t *data, uint16_t length)
{
    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = key_idx;
    ctx.app_idx = key_idx;
    ctx.addr = addr;
    ctx.send_ttl = OXII_MESH_SEND_TTL;
    
    err = esp_ble_mesh_client_model_send_msg(model_client.model, &ctx, opcode, 
                                             length, data, 0, false, ROLE_NODE);
    ESP_LOGW(TAG, "Gửi data tới: %d", addr);                                  
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Gửi CLI msg lỗi %s", esp_err_to_name(err));
    }
}

char* oxii_ble_node_info_to_json_string(oxii_ble_node_info_t *nodes, size_t num_nodes)
{
    if (nodes == NULL || num_nodes == 0) {
        return strdup("[]");
    }

    // Tính toán kích thước cần thiết cho chuỗi JSON
    size_t buffer_size = 1024; // Kích thước ban đầu
    char* json_str = malloc(buffer_size);
    if (json_str == NULL) {
        return NULL;
    }

    // Bắt đầu chuỗi JSON
    int offset = 0;
    offset += snprintf(json_str + offset, buffer_size - offset, "[{\"addr\":[");
    
    // Thêm danh sách addr
    for (size_t i = 0; i < num_nodes; i++) {
        offset += snprintf(json_str + offset, buffer_size - offset, "%d%s", 
                         nodes[i].addr, (i < num_nodes - 1) ? "," : "");
    }
    
    // Thêm danh sách ttl
    offset += snprintf(json_str + offset, buffer_size - offset, "],\"ttl\":[");
    for (size_t i = 0; i < num_nodes; i++) {
        offset += snprintf(json_str + offset, buffer_size - offset, "%d%s", 
                         nodes[i].ttl, (i < num_nodes - 1) ? "," : "");
    }
    
    // Thêm danh sách rssi
    offset += snprintf(json_str + offset, buffer_size - offset, "],\"rssi\":[");
    for (size_t i = 0; i < num_nodes; i++) {
        offset += snprintf(json_str + offset, buffer_size - offset, "%d%s", 
                         nodes[i].rssi, (i < num_nodes - 1) ? "," : "");
    }
    
    // Thêm danh sách role
    offset += snprintf(json_str + offset, buffer_size - offset, "],\"state\":[");
    for (size_t i = 0; i < num_nodes; i++) {
        offset += snprintf(json_str + offset, buffer_size - offset, "%d%s", 
                         nodes[i].role, (i < num_nodes - 1) ? "," : "");
    }
    
    // Kết thúc chuỗi JSON
    offset += snprintf(json_str + offset, buffer_size - offset, "]}]");
    
    return json_str;
}
