#include "oxii_ble_mesh_manager.h"
#include <string.h>
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"

#include "esp_ble_mesh_defs.h"
#include "esp_ble_mesh_common_api.h"
#include "esp_ble_mesh_networking_api.h"
#include "esp_ble_mesh_provisioning_api.h"
#include "esp_ble_mesh_config_model_api.h"
#include "esp_ble_mesh_generic_model_api.h"
#include "esp_ble_mesh_local_data_operation_api.h"

static const char *TAG = "BLE_MESH_MANAGER";

#define CID_SMARTHIZ  0xFFFF

static uint8_t dev_uuid[16];

// Giả sử AppKey được bạn định nghĩa cứng ở đây
static const uint8_t app_key[16] = {
    1, 2, 3, 4, 5, 6, 7, 8, 9, 
    10, 11, 12, 13, 14, 15, 16
};

static esp_ble_mesh_cfg_srv_t config_server = {
    /* 3 transmissions with 20ms interval */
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
    .default_ttl = 5,
};

ESP_BLE_MESH_MODEL_PUB_DEFINE(level_ser_pub_oxii, 2 + 3, ROLE_NODE);
static esp_ble_mesh_gen_level_srv_t level_server_oxii = {
    .rsp_ctrl = {
        .get_auto_rsp = ESP_BLE_MESH_SERVER_RSP_BY_APP,
        .set_auto_rsp = ESP_BLE_MESH_SERVER_RSP_BY_APP,
    },
};

ESP_BLE_MESH_MODEL_PUB_DEFINE(level_cli_pub_oxii, 2 + 3, ROLE_NODE);
static esp_ble_mesh_client_t level_client_oxii;

static esp_ble_mesh_model_t root_models[] = {
    ESP_BLE_MESH_MODEL_CFG_SRV(&config_server),
    ESP_BLE_MESH_MODEL_GEN_LEVEL_SRV(&level_ser_pub_oxii, &level_server_oxii),
};


static esp_ble_mesh_model_t extend_models[] = {
    ESP_BLE_MESH_MODEL_GEN_LEVEL_CLI(&level_cli_pub_oxii, &level_client_oxii),
};

static esp_ble_mesh_elem_t elements[] = {
    ESP_BLE_MESH_ELEMENT(0, root_models, ESP_BLE_MESH_MODEL_NONE),
    ESP_BLE_MESH_ELEMENT(0, extend_models, ESP_BLE_MESH_MODEL_NONE),
};

static esp_ble_mesh_comp_t composition = {
    .cid = CID_SMARTHIZ,
    .element_count = ARRAY_SIZE(elements),
    .elements = elements,
};

/* Disable OOB security for SILabs Android app */
static esp_ble_mesh_prov_t provision = {
    .uuid = dev_uuid,
    .output_size = 0,
    .output_actions = 0,
};

static uint8_t model_idx_to_bind;
static oxii_onboard_process_t onboard;
static oxii_mesh_node_prov_t node_prov;

void oxii_ble_mesh_config_client_cb(esp_ble_mesh_cfg_client_cb_event_t event,
                      esp_ble_mesh_cfg_client_cb_param_t *param)
{
    ESP_LOGI(TAG, "Config Client CB, event %d", event);

    if (event == ESP_BLE_MESH_CFG_CLIENT_SET_STATE_EVT) {
        if (param->params->opcode == ESP_BLE_MESH_MODEL_OP_APP_KEY_ADD &&
            param->status_cb.appkey_status.status == 0) {
            ESP_LOGI(TAG, "AppKey Add thành công! Tiến hành bind model...");
        } else if (param->params->opcode == ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND) {
            ESP_LOGI(TAG, "Model App Bind status: 0x%02x",
                     param->status_cb.model_app_status.status);
        }
    }
}

static void oxii_ble_mesh_provisioning_cb(esp_ble_mesh_prov_cb_event_t event,
                                          esp_ble_mesh_prov_cb_param_t *param)
{
    ESP_LOGW(TAG, "oxii_ble_mesh_provisioning_cb: Event: %d", event);
    switch (event)
    {
        case ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT:
            ESP_LOGI(TAG, "Provision xong! Address: 0x%04x, net_idx: 0x%04x",
                 param->node_prov_complete.addr, param->node_prov_complete.net_idx);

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
            // Hàm này sẽ thêm AppKey vào danh sách AppKey của node và liên kết nó với NetKey đã nhận.
            memcpy(node_prov.app_key, app_key, 16);
            esp_ble_mesh_node_add_local_app_key(app_key, node_prov.net_idx, node_prov.app_idx);
            break;

        case ESP_BLE_MESH_NODE_ADD_LOCAL_APP_KEY_COMP_EVT: // Khi chạy API esp_ble_mesh_node_add_local_app_key
            if (param->node_add_app_key_comp.err_code) {
                ESP_LOGE(TAG, "Không thể thêm AppKey cục bộ");
                break;
            }
            ESP_LOGW(TAG, "Thêm AppKey cục bộ thành công -> bind appkey vào root_model");
            // 2. Bind AppKey vào Model
            // Bạn cần lặp qua các model bạn muốn bind hoặc bind cụ thể.
            // Ví dụ: Bind vào Generic OnOff Server model trên element chính.
            // Địa chỉ element chính thường là địa chỉ unicast của node.
            if (model_idx_to_bind == 0) {
                esp_ble_mesh_node_bind_app_key_to_local_model(node_prov.addr,
                                                            CID_SMARTHIZ,
                                                            ESP_BLE_MESH_MODEL_ID_GEN_LEVEL_SRV,
                                                            node_prov.app_idx);
            }
            break;

        case ESP_BLE_MESH_NODE_BIND_APP_KEY_TO_MODEL_COMP_EVT: // Khi bind app key vào model thành công
            if (model_idx_to_bind == 0) {
                esp_ble_mesh_node_bind_app_key_to_local_model(node_prov.addr + 1,
                                                            CID_SMARTHIZ,
                                                            ESP_BLE_MESH_MODEL_ID_GEN_LEVEL_CLI,
                                                            node_prov.app_idx);
                model_idx_to_bind++;
                ESP_LOGW(TAG, "Thêm AppKey cục bộ thành công -> bind appkey vào extend_model");
            } else if (model_idx_to_bind == 1) {
                // -> Hiện tại đã hoàn thành bind model -> Restart nếu quá trình onboard chưa done
                if (onboard != OXII_ONBOARD_PROCESS_CFG_MESH_DONE) {
                    onboard = OXII_ONBOARD_PROCESS_CFG_MESH_DONE;
                    oxii_database_write_onboard_process(onboard);
                    // Lưu lại thông tin để đẩy lên BE, xác nhận đây là Gateway
                    oxii_database_write_mesh_node_prov(node_prov);
                    vTaskDelay(200 / portTICK_PERIOD_MS);
                    // -> Restart để chạy đúng ROLE
                    esp_restart();
                }
            }
            break;

        default:
            break;
    }
}

void oxii_ble_mesh_init(char *device_name)
{
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();

    // Gọi từ đầu vì khi mesh_init sẽ gọi callback oxii_ble_mesh_provisioning_cb
    // ngay lặp tức nếu đã provisioned
    onboard = oxii_database_read_onboard_process();

    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));
    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    memcpy(dev_uuid + 2, esp_bt_dev_get_address(), BD_ADDR_LEN);

    esp_ble_mesh_register_prov_callback(oxii_ble_mesh_provisioning_cb);
    esp_ble_mesh_register_config_client_callback(oxii_ble_mesh_config_client_cb);

    ESP_ERROR_CHECK(esp_ble_mesh_init(&provision, &composition));

    if (onboard == OXII_ONBOARD_PROCESS_PROVISIONING) {
        char name[30] = "";
        sprintf(name, "SMT-%s-M2", device_name);
        ESP_LOGW(TAG, "%s chưa được cấp phát, khởi tạo provisioning...", name);
        node_prov = oxii_database_read_mesh_node_prov();
        esp_ble_mesh_set_unprovisioned_device_name(name);
        esp_ble_mesh_node_prov_enable((esp_ble_mesh_prov_bearer_t)
                                (ESP_BLE_MESH_PROV_ADV | ESP_BLE_MESH_PROV_GATT));
    } else if (onboard == OXII_ONBOARD_PROCESS_CFG_MESH_DONE) {
        ESP_LOGW(TAG, "Thiết bị ĐÃ được cấp phát, tự động thêm các thông số");
    }
}


char* oxii_ble_node_info_to_json_string(oxii_ble_node_info_t* nodes, size_t num_nodes)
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
