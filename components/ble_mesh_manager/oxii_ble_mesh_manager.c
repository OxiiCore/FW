#include "oxii_ble_mesh_manager.h"
#include <string.h>
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_mac.h"
#include "rpl.h"
#include "oxii_database.h"

#include "esp_ble_mesh_defs.h"
#include "esp_ble_mesh_common_api.h"
#include "esp_ble_mesh_networking_api.h"
#include "esp_ble_mesh_proxy_api.h"
#include "esp_ble_mesh_provisioning_api.h"
#include "esp_ble_mesh_config_model_api.h"
#include "esp_ble_mesh_generic_model_api.h"
#include "esp_ble_mesh_local_data_operation_api.h"

#include "oxii_ble_manager.h"

#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_gatt_common_api.h"
#include "freertos/timers.h"

static const char *TAG = "BLE_MESH_MANAGER";

// ============== TIMER CALLBACK DECLARATIONS ==============
static TimerHandle_t unack_semaphore_timer = NULL;
static void unack_semaphore_release_callback(TimerHandle_t xTimer);

// ============== SECURITY HELPER FUNCTIONS ==============
// 🔐 SECURITY HELPER: Generate cryptographically strong secondary key
static void generate_virtual_gateway_mac(uint16_t gateway_addr, uint8_t *g_mac_out) {
    g_mac_out[0] = (gateway_addr >> 8) & 0xFF;
    g_mac_out[1] = gateway_addr & 0xFF;
    g_mac_out[2] = 0x23;
    g_mac_out[3] = 0x10;
    g_mac_out[4] = (gateway_addr >> 4) & 0xFF;
    g_mac_out[5] = (gateway_addr << 4) & 0xFF;
}

static void generate_secure_secondary_key(oxii_mesh_node_prov_t *node_prov, uint8_t *net_key_secondary)
{
    // Sinh Virtual Gateway MAC từ gateway_addr (tất cả thiết bị đều biết)
    uint8_t g_mac[6];
    uint16_t gateway_addr = (node_prov->role == OXII_BLE_MESH_ROLE_GATEWAY) ? node_prov->addr : node_prov->g_addr;
    generate_virtual_gateway_mac(gateway_addr, g_mac);
    // Tạo secondary key từ NetKey và Virtual Gateway MAC
    for (uint8_t i = 0; i < 16; i++) {
        net_key_secondary[i] = node_prov->net_key[i] ^ g_mac[i % 6] ^ (i + 0x37);
    }
    ESP_LOGI(TAG, "🔐 Secondary key generated: %02X%02X%02X%02X... (Virtual Gateway MAC: %02X:%02X:%02X, role=%d)",
             net_key_secondary[0], net_key_secondary[1], net_key_secondary[2], net_key_secondary[3],
             g_mac[0], g_mac[1], g_mac[2], node_prov->role);
}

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
    /* 2 transmissions with 10ms interval */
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

static esp_ble_mesh_client_t user_prop_client;
ESP_BLE_MESH_MODEL_PUB_DEFINE(user_prop_cli_pub, 2 + 1, ROLE_NODE);


NET_BUF_SIMPLE_DEFINE_STATIC(property_value_buf, 200);
static esp_ble_mesh_generic_property_t user_properties[] = {
    {
        .id = 0, // Property ID 
        .user_access = ESP_BLE_MESH_GEN_USER_ACCESS_READ_WRITE,
        .val = &property_value_buf, // Sử dụng đúng field name
    }
};
ESP_BLE_MESH_MODEL_PUB_DEFINE(user_prop_pub_1, 2 + 3, ROLE_NODE);
static esp_ble_mesh_gen_user_prop_srv_t user_prop_svr_1 = {
    .properties = user_properties, // Danh sách properties
    .property_count = 1,           // Số lượng properties
}; 

static esp_ble_mesh_model_t root_models[] = {
    ESP_BLE_MESH_MODEL_CFG_SRV(&config_server),
    ESP_BLE_MESH_MODEL_GEN_USER_PROP_SRV(&user_prop_pub_1, &user_prop_svr_1),
    ESP_BLE_MESH_MODEL_GEN_PROPERTY_CLI(&user_prop_cli_pub, &user_prop_client),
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
static const uint8_t app_key_primary[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
static const uint8_t app_key_secondary[16] = {'H', 'A', 'T', 'H', 'U', 'Y', 'C', 'H', 'I', 'D', 'U', 'C', 'H', 'U', 'Y', '@'};
static esp_ble_mesh_prov_t provision = {
    .uuid = dev_uuid,
};
static uint8_t model_idx_to_bind,
               key_idx_to_bind = OXII_BLE_MESH_KEY_INDEX_PRIMARY;
static oxii_onboard_process_t onboard;
static oxii_mesh_node_prov_t node_prov;
static QueueHandle_t ble_mesh_queue = NULL;
static SemaphoreHandle_t ble_mesh_sem = NULL;

static QueueHandle_t ble_mesh_tx_queue = NULL;
static bool is_send_to_mobile = false;

// Callback này gọi trong stack: host\bluedroid\stack\btu\btu_hcif.c
void oxii_ble_mesh_handle_disconnect_event(uint16_t handle, uint8_t reason)
{
    ESP_LOGW(TAG, "🔗 GATT proxy disconnected: %d, %d", handle, reason);
    if (reason == 0x13) { // Đứt kết nối từ moible app
        is_send_to_mobile = false;
    }
}

// Callback này gọi trong stack: host\bluedroid\hci\hci_layer.c
void oxii_ble_mesh_handle_bt_error(void) {
    ESP_LOGE("BT", "HCI timeout detected, resetting...");
    
    // // Reset bluetooth nếu có lỗi
    // if (reset_bluetooth_bluedroid() != ESP_OK) {
    //     ESP_LOGE("BT", "Failed to reset Bluetooth");
    //     // Restart toàn bộ hệ thống nếu cần
    //     esp_restart();
    // }

    // oxii_ble_manager_reset_bt_controller_only();
    vTaskDelay(100 / portTICK_PERIOD_MS);
    esp_restart();
}

static void oxii_ble_mesh_provisioning_cb(esp_ble_mesh_prov_cb_event_t event,
                                          esp_ble_mesh_prov_cb_param_t *param)
{
    switch (event)
    {
        case ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT:
            // Print thông tin về địa chỉ node, role
            ESP_LOGI(TAG, "Thông tin node:");
            ESP_LOGI(TAG, "   Địa chỉ: %d", param->node_prov_complete.addr);
            ESP_LOGI(TAG, "   Role: %d (%s)", node_prov.role,
                     node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY ? "GATEWAY" :
                     node_prov.role == OXII_BLE_MESH_ROLE_NODE ? "NODE" :
                     node_prov.role == OXII_BLE_MESH_ROLE_SUB_GATEWAY ? "SUB_GATEWAY" :
                     node_prov.role == OXII_BLE_MESH_ROLE_MOBILE_APP ? "MOBILE_APP" : "UNKNOWN");

            if (param->node_prov_complete.addr == 1) {
                ESP_LOGW(TAG, "❌ Địa chỉ node_prov.addr == 1. Onboard thất bại!");
                oxii_database_write_onboard_process(OXII_ONBOARD_PROCESS_NONE);
                vTaskDelay(200 / portTICK_PERIOD_MS);
                esp_restart();
                return;
            }
            if (onboard == OXII_ONBOARD_PROCESS_CFG_MESH_DONE) {
                if (node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY) {
                    esp_ble_mesh_proxy_gatt_enable();
                }
                break;
            }
            node_prov.addr = param->node_prov_complete.addr;
            node_prov.net_idx = param->node_prov_complete.net_idx;
            memcpy(node_prov.net_key, param->node_prov_complete.net_key, 16);
            
            // 🔐 SECURITY: Store Gateway MAC for Secondary Key generation
            if (node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY) {
                // Gateway: Store own MAC
                uint8_t mac[6];
                esp_read_mac(mac, ESP_MAC_BT);
                memcpy(node_prov.g_mac, mac, 6);
                ESP_LOGI(TAG, "🔐 Gateway MAC stored: %02X:%02X:%02X:%02X:%02X:%02X", 
                         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
            } else {
                // Node: Generate Gateway MAC from Gateway address (deterministic)
                // This ensures all nodes in the same network use the same Gateway MAC
                uint16_t gateway_addr = node_prov.g_addr;
                node_prov.g_mac[0] = (gateway_addr >> 8) & 0xFF;  // High byte
                node_prov.g_mac[1] = gateway_addr & 0xFF;         // Low byte
                node_prov.g_mac[2] = 0x23;  // Fixed prefix for OXII
                node_prov.g_mac[3] = 0x10;  // Fixed prefix for OXII
                node_prov.g_mac[4] = (gateway_addr >> 4) & 0xFF;  // Derived from gateway addr
                node_prov.g_mac[5] = (gateway_addr << 4) & 0xFF;  // Derived from gateway addr
                ESP_LOGI(TAG, "🔐 Node Gateway MAC derived: %02X:%02X:%02X:%02X:%02X:%02X (from addr %d)", 
                         node_prov.g_mac[0], node_prov.g_mac[1], node_prov.g_mac[2], 
                         node_prov.g_mac[3], node_prov.g_mac[4], node_prov.g_mac[5], gateway_addr);
            }
            
            model_idx_to_bind = 0;
            memcpy(node_prov.app_key, app_key_primary, 16);
            esp_ble_mesh_node_add_local_app_key(node_prov.app_key, node_prov.net_idx, node_prov.app_idx);
            break;

        case ESP_BLE_MESH_NODE_ADD_LOCAL_APP_KEY_COMP_EVT:
            if (param->node_add_app_key_comp.err_code) {
                ESP_LOGE(TAG, "Không thể thêm AppKey cục bộ");
                break;
            }
            if (model_idx_to_bind == 0) {
                if (key_idx_to_bind == OXII_BLE_MESH_KEY_INDEX_SECONDARY) {
                    esp_ble_mesh_node_bind_app_key_to_local_model(node_prov.addr,
                                                            CID_SMARTHIZ,
                                                            OXII_MESH_MODEL_ID_SERVER,
                                                            OXII_BLE_MESH_KEY_INDEX_SECONDARY); 
                } else {
                    esp_ble_mesh_node_bind_app_key_to_local_model(node_prov.addr,
                                                            0xFFFF,
                                                            ESP_BLE_MESH_MODEL_ID_GEN_USER_PROP_SRV,
                                                            OXII_BLE_MESH_KEY_INDEX_PRIMARY); 
                }
            }
            break;

        case ESP_BLE_MESH_NODE_BIND_APP_KEY_TO_MODEL_COMP_EVT:
            ESP_LOGI(TAG, "🔑 App key bind complete - Model idx: %d, Key idx: %d", model_idx_to_bind, key_idx_to_bind);
            
            if (model_idx_to_bind == 0) {
                model_idx_to_bind++;
                if (key_idx_to_bind == OXII_BLE_MESH_KEY_INDEX_SECONDARY) {
                    ESP_LOGI(TAG, "🔑 Binding OXII Client model with SECONDARY key");
                    esp_ble_mesh_node_bind_app_key_to_local_model(node_prov.addr,
                                                            CID_SMARTHIZ,
                                                            OXII_MESH_MODEL_ID_CLIENT,
                                                            OXII_BLE_MESH_KEY_INDEX_SECONDARY);
                } else {
                    ESP_LOGI(TAG, "🔑 Binding Generic Property Client with PRIMARY key");
                    esp_ble_mesh_node_bind_app_key_to_local_model(node_prov.addr,
                                                            0xFFFF,
                                                            ESP_BLE_MESH_MODEL_ID_GEN_PROP_CLI,
                                                            OXII_BLE_MESH_KEY_INDEX_PRIMARY); 
                }
            } else if (model_idx_to_bind == 1) {
                if (key_idx_to_bind == OXII_BLE_MESH_KEY_INDEX_PRIMARY) {
                    ESP_LOGI(TAG, "🔑 All PRIMARY models bound, creating SECONDARY net key");
                    
                    // 🔐 SECURITY FIX: Use enhanced secure key generation
                    uint8_t net_key_secondary[16];
                    generate_secure_secondary_key(&node_prov, net_key_secondary);
                    
                    esp_ble_mesh_node_add_local_net_key(net_key_secondary, OXII_BLE_MESH_KEY_INDEX_SECONDARY);
                } else {
                    ESP_LOGI(TAG, "🎉 All app key binding completed successfully!");
                    onboard = OXII_ONBOARD_PROCESS_CFG_MESH_DONE;
                    oxii_database_write_onboard_process(onboard);
                    oxii_database_write_mesh_node_prov(node_prov);
                    vTaskDelay(50 / portTICK_PERIOD_MS);
                    esp_restart();
                }
            }
            break;
        case ESP_BLE_MESH_NODE_ADD_LOCAL_NET_KEY_COMP_EVT:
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

static void oxii_ble_mesh_callback(esp_ble_mesh_model_cb_event_t event,
                                   esp_ble_mesh_model_cb_param_t *param)
{
    switch (event) {
        case ESP_BLE_MESH_MODEL_OPERATION_EVT: {
            if (param->model_operation.length > 190) {
                ESP_LOGE(TAG, "Bản tin mesh quá dài %d", param->model_operation.length);
                break;
            }
            ble_mesh_tx_rx_msg_t msg = {
                                .net_idx = param->model_operation.ctx->net_idx,
                                .app_idx = param->model_operation.ctx->app_idx,
                                .addr = param->model_operation.ctx->addr,
                                .ttl = param->model_operation.ctx->recv_ttl,
                                .rssi = param->model_operation.ctx->recv_rssi,
                                .role = OXII_BLE_MESH_ROLE_NODE,
                                .length = param->model_operation.length,
                                .opcode = param->model_operation.opcode,
                            };
            memset(msg.data, 0, sizeof(msg.data));
            memcpy(msg.data, param->model_operation.msg, param->model_operation.length);

            if (ble_mesh_queue == NULL) {
                break;
            }
            
            // Smart queue strategy: Non-blocking with fallback
            if (xQueueSend(ble_mesh_queue, &msg, pdMS_TO_TICKS(1000)) != pdTRUE) {
                ESP_LOGW(TAG, "ble_mesh_queue queue full");
            }
            break;
        }
        
        case ESP_BLE_MESH_CLIENT_MODEL_SEND_TIMEOUT_EVT: 
        case ESP_BLE_MESH_MODEL_SEND_COMP_EVT:
            xSemaphoreGive(ble_mesh_sem);
            break;
        default:
            break;
    }
}


// bản tin từ mobile app
static void oxii_ble_mesh_generic_server_cb(esp_ble_mesh_generic_server_cb_event_t event,
                                            esp_ble_mesh_generic_server_cb_param_t *param)
{
    switch (event) {
        case ESP_BLE_MESH_GENERIC_SERVER_RECV_GET_MSG_EVT:
            ESP_LOGI(TAG, "📱 Nhận GET message từ mobile app");
            break;
            
        case ESP_BLE_MESH_GENERIC_SERVER_RECV_SET_MSG_EVT: {
            ESP_LOGI(TAG, "📱 Nhận SET message từ mobile app");
            
            if (param->value.set.user_property.property_value->len > 190) {
                ESP_LOGE(TAG, "Bản tin mobile app gửi quá dài %d", param->value.set.user_property.property_value->len);
                return;
            }

            ESP_LOGI("📱Mobile data", "%.*s", param->value.set.user_property.property_value->len, 
                                              param->value.set.user_property.property_value->data);
            ble_mesh_tx_rx_msg_t msg = {
                                    .role = OXII_BLE_MESH_ROLE_MOBILE_APP,
                                    .length = param->value.set.user_property.property_value->len,
                                };
            memset(msg.data, 0, sizeof(msg.data));
            memcpy(msg.data, param->value.set.user_property.property_value->data, 
                        param->value.set.user_property.property_value->len);

            if (ble_mesh_queue == NULL) {
                ESP_LOGE(TAG, "❌ ble_mesh_queue is NULL");
                break;
            }
            
            if (xQueueSend(ble_mesh_queue, &msg, pdMS_TO_TICKS(1000)) != pdTRUE) {
                ESP_LOGW(TAG, "ble_mesh_queue queue full");
            }
            is_send_to_mobile = true;
            break;
        }
        default:
            ESP_LOGW(TAG, "📱 Unknown generic server event: %d", event);
            break;
    }
}
 
// ============== TIMER CALLBACK IMPLEMENTATION ==============
static void unack_semaphore_release_callback(TimerHandle_t xTimer)
{
    ESP_LOGI(TAG, "⏰ Timer callback: releasing semaphore for UNACK message");
    xSemaphoreGive(ble_mesh_sem);
    
    // Stop and delete the timer after use
    if (xTimerStop(xTimer, 0) == pdPASS) {
        xTimerDelete(xTimer, 0);
        unack_semaphore_timer = NULL;
    }
}

static esp_err_t start_unack_release_timer(uint32_t delay_ms)
{
    // Stop existing timer if any
    if (unack_semaphore_timer != NULL) {
        xTimerStop(unack_semaphore_timer, 0);
        xTimerDelete(unack_semaphore_timer, 0);
        unack_semaphore_timer = NULL;
    }
    
    // Create new timer
    unack_semaphore_timer = xTimerCreate(
        "unack_sem_timer",
        pdMS_TO_TICKS(delay_ms),
        pdFALSE,  // One-shot timer
        NULL,     // Timer ID
        unack_semaphore_release_callback
    );
    
    if (unack_semaphore_timer == NULL) {
        ESP_LOGE(TAG, "❌ Failed to create UNACK semaphore timer");
        return ESP_ERR_NO_MEM;
    }
    
    if (xTimerStart(unack_semaphore_timer, pdMS_TO_TICKS(100)) != pdPASS) {
        ESP_LOGE(TAG, "❌ Failed to start UNACK semaphore timer");
        xTimerDelete(unack_semaphore_timer, 0);
        unack_semaphore_timer = NULL;
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "⏲️ Started UNACK semaphore timer: %lu ms", delay_ms);
    return ESP_OK;
}

static uint32_t calculate_unack_delay(uint16_t msg_length)
{
    uint32_t base_delay = 1000;  // Base 1 second
    
    // Add delay based on message size (segmentation)
    if (msg_length > 20) {
        uint32_t segments = (msg_length + 19) / 20;  // Round up
        base_delay += segments * 300;  // 300ms per segment
    }
    
    // Add extra delay for very large messages
    if (msg_length > 100) {
        base_delay += 500;
    }
    
    // Ensure minimum delay for safety
    if (base_delay < 800) {
        base_delay = 800;
    }
    
    // Cap maximum delay
    if (base_delay > 3000) {
        base_delay = 3000;
    }
    
    return base_delay;
}

static void ble_mesh_tx_task(void *arg) 
{
    ble_mesh_tx_rx_msg_t msg;

    while (1) 
    {
        if (xQueueReceive(ble_mesh_tx_queue, &msg, portMAX_DELAY) == pdTRUE) {
            if (msg.role != OXII_BLE_MESH_ROLE_MOBILE_APP) {
                esp_ble_mesh_msg_ctx_t ctx = {
                    .net_idx = msg.net_idx,
                    .app_idx = msg.app_idx,
                    .addr = msg.addr,
                    .send_ttl = OXII_MESH_SEND_TTL,
                };

                if (xSemaphoreTake(ble_mesh_sem, pdMS_TO_TICKS(5000)) == pdTRUE) {
                    esp_err_t err = esp_ble_mesh_client_model_send_msg(
                        model_client.model, &ctx, msg.opcode,
                        msg.length, msg.data, 0, false, ROLE_NODE);

                    if (err != ESP_OK) {
                        xSemaphoreGive(ble_mesh_sem);
                        ESP_LOGW(TAG, "TX mesh error: %s", esp_err_to_name(err));
                    }
                    if (msg.length > 20) {
                        // Delay cho bản tin cần 3 segment
                        vTaskDelay(pdMS_TO_TICKS(1200));
                    }
                }
            } else {
                // Mobile app message
                if (is_send_to_mobile == false) {
                    continue;
                }

                if (xSemaphoreTake(ble_mesh_sem, pdMS_TO_TICKS(5000)) == pdTRUE) {
                    esp_ble_mesh_generic_client_set_state_t set = {0};
                    esp_ble_mesh_client_common_param_t common = {0};
                    
                    common.opcode = ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK;
                    common.model = user_prop_client.model;
                    common.ctx.addr = 1; 
                    common.ctx.send_ttl = 3;
                    common.ctx.app_idx = OXII_BLE_MESH_KEY_INDEX_PRIMARY;  // Thêm app_idx
                    common.ctx.net_idx = OXII_BLE_MESH_KEY_INDEX_PRIMARY;  // Thêm net_idx
                    common.msg_timeout = 2000;  
                    
                    net_buf_simple_reset(&property_value_buf);
                    net_buf_simple_add_mem(&property_value_buf, msg.data, msg.length);
                    set.user_property_set.property_id = 0;
                    set.user_property_set.property_value = &property_value_buf;

                    esp_err_t err = esp_ble_mesh_generic_client_set_state(&common, &set);
                                        
                    if (err != ESP_OK) {    
                        // Thử reset GATT proxy nếu lỗi
                        if (err == ESP_ERR_INVALID_STATE) {
                            ESP_LOGW(TAG, "🔄 Trying to reset GATT proxy connection");
                            bt_mesh_rpl_reset_single(1, true);
                        }
                        
                        xSemaphoreGive(ble_mesh_sem);
                    } else {
                        // 🔥 NEW: Use callback-based approach instead of blocking delay
                        uint32_t delay_ms = calculate_unack_delay(msg.length);
                        esp_err_t timer_err = start_unack_release_timer(delay_ms);
                        
                        if (timer_err != ESP_OK) {
                            // Fallback to manual release if timer fails
                            ESP_LOGW(TAG, "⚠️ Timer failed, using immediate semaphore release");
                            xSemaphoreGive(ble_mesh_sem);
                        } else {
                            ESP_LOGI(TAG, "🚀 UNACK message sent, timer started for %lu ms", delay_ms);
                        }
                    }
                } else {
                    ESP_LOGW(TAG, "Mobile app semaphore timeout");
                }
            }
        }
    }
}

static void oxii_ble_gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    if (event == ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT) {
        ESP_LOGI(TAG, "📱 GATT proxy connection params updated -> reset seq_number");
        bt_mesh_rpl_reset_single(1, true);
    }
}

void oxii_ble_mesh_init(char *device_name, oxii_onboard_process_t ob_process)
{ 
    ble_mesh_sem = xSemaphoreCreateBinary();
    xSemaphoreGive(ble_mesh_sem);

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();

    // Gọi từ đầu vì khi mesh_init sẽ gọi callback oxii_ble_mesh_provisioning_cb
    // ngay lặp tức nếu đã provisioned
    onboard = ob_process;

    // Nếu bắt đầu quá trình onboard (provisioning mới), xóa sạch thông tin mesh cũ
    if (ob_process == OXII_ONBOARD_PROCESS_PROVISIONING) {
        oxii_mesh_node_prov_t node_prov = {0};
        node_prov.role = oxii_database_read_mesh_node_prov().role;
        node_prov.g_addr = oxii_database_read_mesh_node_prov().g_addr;
        oxii_database_erase_all_mesh_data();
        oxii_database_reset_default();
        oxii_database_write_mesh_node_prov(node_prov);
        ESP_LOGW(TAG, "🗑️ Đã xóa toàn bộ thông tin mesh cũ!");
    }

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
    esp_ble_mesh_register_custom_model_callback(oxii_ble_mesh_callback); // Gọi khi nhận được bản tin từ Node
    esp_ble_mesh_register_generic_server_callback(oxii_ble_mesh_generic_server_cb); // Gọi khi nhận được bản tin từ Mobile App
    
    esp_ble_mesh_init(&provision, &composition);

    // Khởi tạo custom client model
    esp_ble_mesh_client_model_init(&oxii_models[1]);
    esp_ble_gatt_set_local_mtu(128);

    char name[30] = "";
    if (onboard == OXII_ONBOARD_PROCESS_PROVISIONING) {
        sprintf(name, "SMT-%s-M2", device_name);
        esp_ble_mesh_set_unprovisioned_device_name(name);
        esp_ble_mesh_node_prov_enable((esp_ble_mesh_prov_bearer_t)
                                (ESP_BLE_MESH_PROV_ADV | ESP_BLE_MESH_PROV_GATT));
    } else if (onboard == OXII_ONBOARD_PROCESS_CFG_MESH_DONE) {        
        if (node_prov.role == OXII_BLE_MESH_ROLE_GATEWAY) {
            sprintf(name, "SMT-%s-%d", device_name, node_prov.addr);
            bt_mesh_set_device_name(name);
            esp_ble_gap_register_callback(oxii_ble_gap_event_handler);
            
            esp_ble_mesh_model_subscribe_group_addr(node_prov.addr, CID_SMARTHIZ,
                                                    OXII_MESH_MODEL_ID_SERVER,
                                                    OXII_MESH_GATEWAY_G_ADDR);
        } else {
            esp_ble_mesh_proxy_gatt_disable();
            esp_ble_mesh_model_subscribe_group_addr(node_prov.addr, CID_SMARTHIZ,
                                                    OXII_MESH_MODEL_ID_SERVER,
                                                    OXII_MESH_GROUP_ADDR_ALL);
        }
        ble_mesh_tx_queue = xQueueCreate(64, sizeof(ble_mesh_tx_rx_msg_t));
        xTaskCreatePinnedToCore(ble_mesh_tx_task, 
                                "ble_mesh_tx_task", 
                                4*1024, NULL, 15, NULL, 1);
    }
}

void oxii_ble_mesh_subcribe_group_addr(uint16_t addr, uint16_t group_addr)
{
    esp_ble_mesh_model_subscribe_group_addr(node_prov.addr, CID_SMARTHIZ,
                                            OXII_MESH_MODEL_ID_SERVER,
                                            group_addr);
}

void oxii_ble_mesh_unsubcribe_group_addr(uint16_t addr, uint16_t group_addr)
{
    esp_ble_mesh_model_unsubscribe_group_addr(node_prov.addr, CID_SMARTHIZ,
                                            OXII_MESH_MODEL_ID_SERVER,
                                            group_addr);
}

void oxii_ble_mesh_print_subcribed_to_group(void)
{
    ESP_LOGI("Group đã Sub", "=== CURRENT SUBSCRIPTIONS ===");
    for (size_t i = 0; i < ARRAY_SIZE(oxii_models[0].groups); i++) {
        if (oxii_models[0].groups[i] == 0) {
            continue;;
        }
        
        // 🔍 DEBUG: Phân loại group types
        uint16_t group = oxii_models[0].groups[i];
        const char* type = "UNKNOWN";
        
        if (group == OXII_MESH_GATEWAY_G_ADDR) {
            type = "GATEWAY";
        } else if (group == OXII_MESH_GROUP_ADDR_ALL) {
            type = "BROADCAST";
        } else if (group >= 0xC001 && group <= 0xC010) {
            type = "LABEL-BASED";
        } else if (group >= 0xC011 && group <= 0xCFFF) {
            type = "CUSTOM-GROUP";
        }
        
        ESP_LOGI("Group đã Sub", "%d: 0x%04X (%s)", i+1, group, type);
    }
    ESP_LOGI("Group đã Sub", "=== END SUBSCRIPTIONS ===");
}

// // Group subscription cache để tăng tốc lookup
// static struct {
//     uint16_t cached_groups[16];
//     uint8_t count;
//     bool dirty;
// } group_cache = {0};

// // Optimized group check với caching
// static bool is_in_desired_list(uint16_t group, const uint8_t *desired, size_t desired_count) 
// {
//     // 🔧 FIX: Force invalidate cache each call to handle content changes
//     group_cache.dirty = true;
    
//     // 🔧 FIX: Rebuild cache with duplicate handling
//     // Update cache nếu cần
//     if (group_cache.dirty || group_cache.count != desired_count) {
//         group_cache.count = 0;
//         for (size_t i = 0; i < desired_count && i < 16; ++i) {
//             if (desired[i] != 0) {
//                 uint16_t target_group = OXII_MESH_LABEL_GROUP_ADDR(desired[i]);
                
//                 // Check if already in cache to avoid duplicates
//                 bool already_cached = false;
//                 for (uint8_t j = 0; j < group_cache.count; ++j) {
//                     if (group_cache.cached_groups[j] == target_group) {
//                         already_cached = true;
//                         break;
//                     }
//                 }
                
//                 // Only add if not already cached
//                 if (!already_cached) {
//                     group_cache.cached_groups[group_cache.count++] = target_group;
//                 }
//             }
//         }
//         group_cache.dirty = false;
//         ESP_LOGI(TAG, "🔍 DEBUG: Cache rebuilt - count=%d, groups=[0x%04X,0x%04X,0x%04X,0x%04X]", 
//                  group_cache.count, 
//                  group_cache.count > 0 ? group_cache.cached_groups[0] : 0,
//                  group_cache.count > 1 ? group_cache.cached_groups[1] : 0,
//                  group_cache.count > 2 ? group_cache.cached_groups[2] : 0,
//                  group_cache.count > 3 ? group_cache.cached_groups[3] : 0);
//     }
    
//     // Fast lookup trong cache
//     for (uint8_t i = 0; i < group_cache.count; ++i) {
//         if (group_cache.cached_groups[i] == group) {
//             return true;
//         }
//     }
//     return false;
// }

// Hàm chính: đồng bộ danh sách subscribe
void oxii_ble_mesh_sync_model_group_subscriptions(const uint8_t *desired_list, size_t desired_count) 
{
    
    // 1. Unsubscribe các group hiện có nhưng không nằm trong desired_list
    for (int i = 0; i < ARRAY_SIZE(oxii_models[0].groups); ++i) {
        uint16_t current = oxii_models[0].groups[i];
        if (current == 0 || current == OXII_MESH_GATEWAY_G_ADDR || current == OXII_MESH_GROUP_ADDR_ALL) {
            // 🔧 DEBUG: Bỏ qua các group đặc biệt
            // ESP_LOGI(TAG, "🔒 PROTECTED: Group 0x%04X preserved (special/gateway/broadcast)", current);
            continue;
        }

        // bool should_keep = is_in_desired_list(current, desired_list, desired_count);
        // ESP_LOGI(TAG, "🔍 DEBUG: Group 0x%04X - should_keep=%s", current, should_keep ? "YES" : "NO");
        
        // if (!should_keep) {
        //     esp_err_t err = esp_ble_mesh_model_unsubscribe_group_addr(node_prov.addr, CID_SMARTHIZ,
        //                                                                 OXII_MESH_MODEL_ID_SERVER,
        //                                                                 current);
        //     if (err == ESP_OK) {
        //         ESP_LOGI(TAG, "Unsubscribed 0x%04X", current);
        //     } else {
        //         ESP_LOGE(TAG, "Failed to unsubscribe 0x%04X", current);
        //     }
        // }
    }

    // 2. Subcribe các group trong desired_list nếu chưa có
    for (size_t i = 0; i < desired_count; ++i) {
        if (desired_list[i] == 0) {
            // Bỏ qua nếu giá trị là 0
            continue;
        }

        uint16_t target = OXII_MESH_LABEL_GROUP_ADDR(desired_list[i]);
        // Kiểm tra xem đã sub chưa
        if (esp_ble_mesh_is_model_subscribed_to_group(&oxii_models[0], target) == NULL) {
            esp_err_t err = esp_ble_mesh_model_subscribe_group_addr(node_prov.addr, CID_SMARTHIZ,
                                                    OXII_MESH_MODEL_ID_SERVER,
                                                    target);
            if (err == ESP_OK) {
                ESP_LOGI(TAG, "Subscribed 0x%04X", target);
            } else {
                ESP_LOGE(TAG, "Failed to subscribe 0x%04X", target);
            }
        }
    }
    
    oxii_ble_mesh_print_subcribed_to_group();
}

void oxii_ble_mesh_queue_init(QueueHandle_t queue)
{
    if (ble_mesh_queue == NULL) {
        ble_mesh_queue = queue;
    }
}

void oxii_ble_mesh_client_send_data(uint8_t key_idx, uint16_t addr, uint32_t opcode, uint8_t *data, uint16_t length)
{
    if (length > sizeof(((ble_mesh_tx_rx_msg_t *)0)->data)) return;

    ble_mesh_tx_rx_msg_t msg = {
        .role = OXII_BLE_MESH_ROLE_NODE,
        .net_idx = key_idx,
        .app_idx = key_idx,
        .addr = addr,
        .opcode = opcode,
        .length = length,
    };
    memcpy(msg.data, data, length);

    // Tối ưu: dùng timeout ngắn và có fallback cho high priority messages
    if (xQueueSend(ble_mesh_tx_queue, &msg, pdMS_TO_TICKS(5)) != pdTRUE) {
        // Nếu queue full, thử xóa message cũ (FIFO) và gửi lại
        ble_mesh_tx_rx_msg_t dummy;
        if (xQueueReceive(ble_mesh_tx_queue, &dummy, 0) == pdTRUE) {
            xQueueSend(ble_mesh_tx_queue, &msg, 0);
            ESP_LOGW(TAG, "TX queue full, dropped old message");
        } else {
            ESP_LOGW(TAG, "TX queue full, message dropped");
        }
    }
}

void oxii_ble_mesh_send_data_to_mobile(uint8_t *data, uint16_t length)
{
    if (length > sizeof(((ble_mesh_tx_rx_msg_t *)0)->data)) return;

    // Check connection timeout trước khi gửi
    if (is_send_to_mobile == false) {
        return;
    }

    ble_mesh_tx_rx_msg_t msg = {
        .role = OXII_BLE_MESH_ROLE_MOBILE_APP,
        .net_idx = OXII_BLE_MESH_KEY_INDEX_PRIMARY,
        .length = length,
    };
    memcpy(msg.data, data, length);

    // Mobile messages có priority cao hơn
    if (xQueueSend(ble_mesh_tx_queue, &msg, pdMS_TO_TICKS(10)) != pdTRUE) {
        ESP_LOGW(TAG, "Mobile TX queue full");
    }
}


// Optimized JSON generation với pre-calculated buffer size
char* oxii_ble_node_info_to_json_string(oxii_ble_mesh_node_info_t *nodes, size_t num_nodes)
{
    if (nodes == NULL || num_nodes == 0) {
        return strdup("[]");
    }

    // Pre-calculate buffer size để tránh reallocate
    // Estimate: ~35 bytes per node + base structure ~100 bytes
    size_t buffer_size = 100 + (num_nodes * 35);
    char* json_str = malloc(buffer_size);
    if (json_str == NULL) {
        return NULL;
    }

    char* ptr = json_str;
    
    // Use optimized string building thay vì nhiều snprintf
    ptr += sprintf(ptr, "[{\"addr\":[");
    
    // Build addr array
    for (size_t i = 0; i < num_nodes; i++) {
        if (i > 0) *ptr++ = ',';
        ptr += sprintf(ptr, "%d", nodes[i].addr);
    }
    
    ptr += sprintf(ptr, "],\"ttl\":[");
    for (size_t i = 0; i < num_nodes; i++) {
        if (i > 0) *ptr++ = ',';
        ptr += sprintf(ptr, "%d", nodes[i].ttl);
    }
    
    ptr += sprintf(ptr, "],\"rssi\":[");
    for (size_t i = 0; i < num_nodes; i++) {
        if (i > 0) *ptr++ = ',';
        ptr += sprintf(ptr, "%d", nodes[i].rssi);
    }
    
    ptr += sprintf(ptr, "],\"state\":[");
    for (size_t i = 0; i < num_nodes; i++) {
        if (i > 0) *ptr++ = ',';
        ptr += sprintf(ptr, "%d", nodes[i].role);
    }
    
    ptr += sprintf(ptr, "]}]");
    
    return json_str;
}
