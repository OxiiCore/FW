#include "oxii_ble_mesh_manager.h"
#include "esp_log.h"
#include "string.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_timer.h"

#include "esp_ble_mesh_defs.h"
#include "esp_ble_mesh_common_api.h"
#include "esp_ble_mesh_networking_api.h"
#include "esp_ble_mesh_provisioning_api.h"
#include "esp_ble_mesh_config_model_api.h"
#include "esp_ble_mesh_generic_model_api.h"
#include "esp_ble_mesh_local_data_operation_api.h"

static const char *TAG = "BLE_MESH_MANAGER";

#define CID_SMARTHIZ  0x6789

static uint8_t dev_uuid[16] = { 0xdd, 0xdd };

// Giả sử AppKey được bạn định nghĩa cứng ở đây
static const uint8_t app_key[16] = {
    1, 2, 3, 4, 5, 6, 7, 8, 9, 
    10, 11, 12, 13, 14, 15, 16
};

static esp_ble_mesh_cfg_srv_t config_server = {
    /* 3 transmissions with 20ms interval */
    .net_transmit = ESP_BLE_MESH_TRANSMIT(1, 20),
    .relay = ESP_BLE_MESH_RELAY_DISABLED,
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



static esp_ble_mesh_client_t config_client;

static esp_ble_mesh_model_t root_models[] = {
    ESP_BLE_MESH_MODEL_CFG_SRV(&config_server),
    ESP_BLE_MESH_MODEL_CFG_CLI(&config_client),  
    ESP_BLE_MESH_MODEL_GEN_LEVEL_SRV(&level_ser_pub_oxii, &level_server_oxii),
};


static esp_ble_mesh_model_t extend_model_0[] = {
    ESP_BLE_MESH_MODEL_GEN_LEVEL_CLI(&level_cli_pub_oxii, &level_client_oxii),
};

static esp_ble_mesh_elem_t elements[] = {
    ESP_BLE_MESH_ELEMENT(0, root_models, ESP_BLE_MESH_MODEL_NONE),
    ESP_BLE_MESH_ELEMENT(0, extend_model_0, ESP_BLE_MESH_MODEL_NONE),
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

static uint16_t node_addr = 0;
static uint16_t net_idx = 0;
static uint16_t app_idx = 0x0000; // Giả sử AppKey index = 0

static void send_appkey_bind_cb(void *arg)
{
    esp_ble_mesh_cfg_client_set_state_t set = {0};
    set.model_app_bind.element_addr = node_addr;
    set.model_app_bind.model_app_idx = app_idx;
    set.model_app_bind.model_id = ESP_BLE_MESH_MODEL_ID_GEN_LEVEL_SRV;
    set.model_app_bind.company_id = ESP_BLE_MESH_CID_NVAL;

    esp_ble_mesh_client_common_param_t common = {0};
    common.opcode = ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND;
    common.model = &root_models[1]; // Config Client
    common.ctx.net_idx = net_idx;
    common.ctx.app_idx = app_idx;
    common.ctx.addr = node_addr;
    common.ctx.send_ttl = 5;

    esp_err_t err = esp_ble_mesh_config_client_set_state(&common, &set);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "AppKey Bind failed: %d", err);
    } else {
        ESP_LOGI(TAG, "AppKey Bind sent successfully");
    }

    vTaskDelete(NULL);  // Clean up task
}

void oxii_ble_mesh_config_client_cb(esp_ble_mesh_cfg_client_cb_event_t event,
                                    esp_ble_mesh_cfg_client_cb_param_t *param)
{
    ESP_LOGW(TAG, "oxii_ble_mesh_config_client_cb: Event: %d", event);

    if (event == ESP_BLE_MESH_CFG_CLIENT_SET_STATE_EVT) {
        if (param->params->opcode == ESP_BLE_MESH_MODEL_OP_APP_KEY_ADD) {
            if (param->status_cb.appkey_status.status == 0) {
                ESP_LOGI(TAG, "AppKey Add thành công, tiến hành bind model...");

                // esp_ble_mesh_cfg_client_set_state_t set = {0};
                // set.model_app_bind.element_addr = node_addr;
                // set.model_app_bind.model_app_idx = app_idx;
                // set.model_app_bind.model_id = ESP_BLE_MESH_MODEL_ID_GEN_LEVEL_SRV;
                // set.model_app_bind.company_id = ESP_BLE_MESH_CID_NVAL ; // SIG model

                // esp_ble_mesh_client_common_param_t common = {0};
                // common.opcode = ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND;
                // common.model = param->params->model;
                // common.ctx.net_idx = net_idx;
                // common.ctx.app_idx = app_idx;
                // common.ctx.addr = node_addr;
                // common.ctx.send_ttl = 7;

                // esp_ble_mesh_config_client_set_state(&common, &set);
                // static esp_timer_handle_t bind_timer;
                // const esp_timer_create_args_t timer_args = {
                //     .callback = &send_appkey_bind_cb,
                //     .name = "bind_timer"
                // };
                // esp_timer_create(&timer_args, &bind_timer);
                // esp_timer_start_once(bind_timer, 500 * 1000);  // 300ms
            }
        }

        if (param->params->opcode == ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND) {
            ESP_LOGI(TAG, "Model App Bind status: 0x%02x", param->status_cb.model_app_status.status);
        }
    }
}

static void oxii_ble_mesh_provisioning_cb(esp_ble_mesh_prov_cb_event_t event,
                                          esp_ble_mesh_prov_cb_param_t *param)
{
    ESP_LOGW(TAG, "oxii_ble_mesh_provisioning_cb: Event: %d", event);

    if (event == ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT) {
        ESP_LOGI(TAG, "Provision xong! Address: 0x%04x, net_idx: 0x%04x",
                 param->node_prov_complete.addr, param->node_prov_complete.net_idx);

        ESP_LOGW(TAG, "Bước 1: tiến hành add App Key");

        node_addr = param->node_prov_complete.addr;
        net_idx = param->node_prov_complete.net_idx;

        esp_ble_mesh_cfg_client_set_state_t set = {0};
        memcpy(set.app_key_add.app_key, app_key, 16);
        set.app_key_add.net_idx = net_idx;
        set.app_key_add.app_idx = app_idx;

        esp_ble_mesh_client_common_param_t common = {0};
        common.opcode = ESP_BLE_MESH_MODEL_OP_APP_KEY_ADD;
        common.model = &root_models[1];/* gán model config client của bạn */;
        common.ctx.net_idx = net_idx;
        common.ctx.app_idx = app_idx;
        common.ctx.addr = node_addr;
        common.ctx.send_ttl = 5;

        // //vTaskDelay(pdMS_TO_TICKS(1000));
        esp_ble_mesh_config_client_set_state(&common, &set);
    }
}

void oxii_ble_mesh_init(char *device_name, bool is_provisioning)
{
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();

    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));
    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    esp_ble_mesh_register_prov_callback(oxii_ble_mesh_provisioning_cb);
    esp_ble_mesh_register_config_client_callback(oxii_ble_mesh_config_client_cb);

    // dev_uuid[0] ='f'; dev_uuid[1] = ':';
    // memcpy(dev_uuid + 2, esp_bt_dev_get_address(), BD_ADDR_LEN);
    // ESP_LOG_BUFFER_HEX("Device_UUID: ", dev_uuid, 16);

    ESP_ERROR_CHECK(esp_ble_mesh_init(&provision, &composition));

    char name[30] = "";
    sprintf(name, "SMT-%s-M2", device_name);
    esp_ble_mesh_set_unprovisioned_device_name(name);
    if (is_provisioning) {
        ESP_ERROR_CHECK(esp_ble_mesh_node_prov_enable((esp_ble_mesh_prov_bearer_t)(ESP_BLE_MESH_PROV_ADV | ESP_BLE_MESH_PROV_GATT)));
    }
}
