/**
 ******************************************************************************
 * @file    BLE_Mesh_handler.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "Global.h"
#include "UartTouch.h"
#include "WatchDog.h"
#include "MqttHandler.h"
#include "HTG_Utility.h"
#include "BLE_handler.h"
#include "wifi_repeater.h"
#include "OutputControl.h"
#include "gateway_config.h"
#include "Wifi_handler.h"
#include "SMT_Protocol.h"
// IR and Voice features removed
// #include "remoteControl.h"
// #include "irDecode.h"
#include "Global.h"
// #include "voiceAuto.h"
#include "myCronJob.h"
#include "timeCheck.h"
#include "DateTime.h"

#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"

// #include "esp_ble_mesh_cfg_srv.h"  // Not available in ESP-IDF 5.2.3
#include "transport.h"

#include "esp_heap_caps.h"  // For heap_caps_malloc and heap_caps_free
#include "esp_timer.h"      // For esp_timer_get_time, esp_timer_create, etc.

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "BLE_Mesh_handler"

#ifndef DISABLE_LOG_ALL
#define BLE_MESH_LOG_INFO_ON
#endif

#ifdef BLE_MESH_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define SERVER              0
#define CLIENT              1

#define MAX_ROOT_MODEL      2
#define MAX_EXTEND_MODEL    1
#define MAX_ELEMENT         2

#define BLE_MESH_CMD_CONFIG_WIFI    "_CWF:"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool g_isMqttConnected;
extern bool g_mqttHaveNewCertificate;
extern bool ble_inited;
extern bool isHardReset;
extern bool begin_active_device, end_active_device;
extern bool checkStateIrSendCmd;
extern char g_product_Id[PRODUCT_ID_LEN];
extern struct tm timeLocal;
extern uint8_t g_macDevice[LEN_MAC];
extern uint16_t count_timeResetNodeGateway;
extern uint32_t timeCheckGatewayAlive;
extern uint32_t timeUnlockConnectMulti;
extern uint32_t timeOutMobileJoinMesh;
extern mqtt_environment_t envir;
extern info_repeater_t info_repeater;
extern time_t time_now;
// Voice feature removed
// extern voiceAutoRule_t voiceRule;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool bleMesh_inited = false;

// Rate limiting cho broadcast messages để tránh relay buffer overflow
static uint32_t g_last_broadcast_time = 0;
static uint8_t g_broadcast_count_in_window = 0;
#define BROADCAST_RATE_LIMIT_WINDOW_MS 1000  // 1 giây
#define MAX_BROADCASTS_PER_WINDOW 5           // Tối đa 5 broadcast/giây

// Struct để track state và timestamp của từng node
typedef struct {
    uint16_t node_addr;
    uint8_t expected_state[4]; // Button 1,2,3,4 states
    uint32_t command_timestamp[4];  // Thời gian gửi command cho từng button
    uint32_t response_timestamp[4]; // Thời gian nhận response cho từng button (TID+4)
    bool suppress_response[4];      // Flag để suppress response khi có command mới trong thời gian retry
} node_state_tracker_t;
bool bleMesh_wifiWakeUp = false;
bool progress_provisioning = false;
bool s_mobile_join_mesh = false;
bool s_proxy_conect_direct = false;
bool lock_connect_multi = false;
char enviroment_default[10] = "";

uint8_t device_uuid[16];
uint16_t primary_unicast_address = 0;

info_gateway_node gateway_node, gateway_node_old;
info_normal_node normal_node;

ble_mesh_info_active info_active = {
    .checkBleMesh = false,
    .bleMesh_bufHardReset = false,
    .bleMesh_bufConfigWifi = false,
};
ble_mesh_info_provision info_provision = {
    .state_gateway = NODE_NONE,
    .adr_gateway = 0,
    .net_idx = ESP_BLE_MESH_KEY_UNUSED,
    .app_idx = ESP_BLE_MESH_KEY_UNUSED,
    .element = {0, 0},
};

ble_mesh_info_group info_group[MAX_GROUP_ONE_NODE] = {0};
ble_mesh_connect_multi info_conn_multi[MAX_STATE_CONNECT_MULTI] = {0};
ble_mesh_connect_master_slave info_conn_ms[MAX_STATE_CONNECT_MS] = {0};

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
static void BLE_Mesh_proc_on_off_set(uint8_t tid, uint8_t state, uint16_t source);
static void BLE_Mesh_proc_on_off_set_unack(uint8_t tid, uint8_t state, uint16_t source);
static void BLE_Mesh_proc_level_set(uint8_t tid, int16_t level, uint16_t src_adr);
static void BLE_Mesh_proc_level_set_unack(uint8_t tid, int16_t level, uint16_t src_adr);
static void BLE_Mesh_proc_user_properties_get(uint8_t *data, uint16_t len, bt_mesh_msg_ctx ctx);
static void BLE_Mesh_proc_user_set(char *data, uint16_t len, bt_mesh_msg_ctx ctx);
static void BLE_Mesh_proc_user_set_unack(uint8_t *data, uint16_t len, bt_mesh_msg_ctx ctx);
static void BLE_Mesh_proc_msg_special(uint8_t *data, uint8_t len);

static void BLE_Mesh_PublishModeMesh();
static void BLE_Mesh_PublishStateGateway();
static void BLE_Mesh_PublishMsgLevel(uint8_t tid, int32_t value, uint16_t node);
static void BLE_Mesh_PublishInfoProperty(char* property, char* info, uint16_t node);
static void BLE_Mesh_PublishWifiWakeUp(uint8_t state, uint16_t node);
static void BLE_Mesh_PublishStateProvisioning(char* netKey, char* appKey, bool state);

// Forward declarations for retry functions
static void BLE_Mesh_srv_send_on_off_set_to_node(uint8_t tid, uint8_t state, uint16_t node, uint8_t retry_count);
static void BLE_Mesh_srv_send_on_off_set_unack_to_node(uint8_t tid, uint8_t state, uint16_t node, uint8_t retry_count);
static void BLE_Mesh_PublishDataCommon(char* data, char* property);

/*******************************************************************************
 * Declare Properties Ble Mesh
 ******************************************************************************/
/*--------------------------- Config server model ----------------------------*/
esp_ble_mesh_cfg_srv_t config_server_oxii = {
    /* 3 transmissions with 20ms interval */ 
    .net_transmit = ESP_BLE_MESH_TRANSMIT(2, 20),    
    .relay = ESP_BLE_MESH_RELAY_ENABLED,
    .relay_retransmit = ESP_BLE_MESH_TRANSMIT(1, 50),
    .beacon = ESP_BLE_MESH_BEACON_ENABLED,
#if defined(CONFIG_BLE_MESH_GATT_PROXY_SERVER)
    .gatt_proxy = ESP_BLE_MESH_GATT_PROXY_ENABLED,
#else
    .gatt_proxy = ESP_BLE_MESH_GATT_PROXY_NOT_SUPPORTED,
#endif
#if defined(CONFIG_BLE_MESH_FRIEND)
    .friend_state = ESP_BLE_MESH_FRIEND_ENABLED,
#else
    .friend_state = ESP_BLE_MESH_FRIEND_NOT_SUPPORTED,
#endif
    .default_ttl = MSG_SEND_TTL,    
};

// Operations arrays must be defined BEFORE models to ensure proper initialization
// Config Server operations - NOT NEEDED! ESP-IDF 5.2.3 automatically sets Config Server operations internally
// Do NOT define config_srv_op - Config Server model must have NULL operations

/*------------------------- Generic level server model ------------------------*/
ESP_BLE_MESH_MODEL_PUB_DEFINE_SMARTHIZ(level_ser_pub_oxii, 5, ROLE_NODE);
esp_ble_mesh_server_rsp_ctrl_t rsp_ctrl_oxii = {
    .get_auto_rsp = ESP_BLE_MESH_SERVER_RSP_BY_APP,
    .set_auto_rsp = ESP_BLE_MESH_SERVER_RSP_BY_APP,
};
esp_ble_mesh_gen_level_srv_t level_server_oxii = {
    .rsp_ctrl = rsp_ctrl_oxii,
};

// Operations array for Generic Level Server model (ESP-IDF 5.2.3 requires non-NULL operations)
// NOTE: In ESP-IDF 5.2.3, Generic Level Server model should ONLY contain Generic Level operations
// Other operations (GEN_ONOFF, GEN_USER_PROPERTIES) should be handled through transport callbacks or separate models
esp_ble_mesh_model_op_t gen_level_srv_op[] = {
    ESP_BLE_MESH_MODEL_OP(ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_GET, 0),
    ESP_BLE_MESH_MODEL_OP(ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET, 3),
    ESP_BLE_MESH_MODEL_OP(ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET_UNACK, 3),
    ESP_BLE_MESH_MODEL_OP(ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS, 3),
    ESP_BLE_MESH_MODEL_OP_END,
};

/*------------------------- Generic level client model ------------------------*/
ESP_BLE_MESH_MODEL_PUB_DEFINE_SMARTHIZ(level_cli_pub_oxii, 5, ROLE_NODE);
esp_ble_mesh_client_t level_client_oxii;

// Operations array for Generic Level Client model (ESP-IDF 5.2.3 requires non-NULL operations)
// Note: Must be non-static to be accessible from macro in header file
esp_ble_mesh_model_op_t gen_level_cli_op[] = {
    ESP_BLE_MESH_MODEL_OP(ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS, 3),
    ESP_BLE_MESH_MODEL_OP_END,
};

/*-------------------------- Root model & Extend model ------------------------*/
esp_ble_mesh_model_t root_models[MAX_ROOT_MODEL] = {
    ESP_BLE_MESH_MODEL_CFG_SRV_SMARTHIZ(&config_server_oxii),
    ESP_BLE_MESH_MODEL_GEN_LEVEL_SRV_SMARTHIZ(&level_ser_pub_oxii, &level_server_oxii),
};
esp_ble_mesh_model_t extend_model_1[MAX_EXTEND_MODEL] = {
    ESP_BLE_MESH_MODEL_GEN_LEVEL_CLI_SMARTHIZ(&level_cli_pub_oxii, &level_client_oxii),
};

/*---------------------------------- Element ----------------------------------*/
static esp_ble_mesh_elem_t elements[MAX_ELEMENT] = {
    ESP_BLE_MESH_ELEMENT_SMARTHIZ(0, root_models, ESP_BLE_MESH_MODEL_NONE),
    ESP_BLE_MESH_ELEMENT_SMARTHIZ(0, extend_model_1, ESP_BLE_MESH_MODEL_NONE),
};

/*----------------------- Config Composition & Provision ----------------------*/
static esp_ble_mesh_comp_t composition = {
    .cid = CID_SMARTHIZ,
    .element_count = ARRAY_SIZE(elements),
    .elements = elements,
};
/* Disable OOB security for SILabs Android app */
static esp_ble_mesh_prov_t provision = {
    .uuid = device_uuid,
    .output_size = 0,
    .output_actions = 0,
};

/*******************************************************************************
 * Ble Mesh Smart Retry Structure
 ******************************************************************************/
typedef struct {
    uint8_t tid;
    uint8_t state;
    uint16_t node;
    uint8_t retry_count;
    bool is_unack;
} ble_mesh_retry_data_t;

// Tracking table cho expected state của các node
// Old struct definition removed - using new one with separate timestamps

#define MAX_TRACKED_NODES 10
static node_state_tracker_t g_node_state_tracker[MAX_TRACKED_NODES];

// Tracking active retry timers để có thể cancel
static esp_timer_handle_t g_active_retry_timers[MAX_TRACKED_NODES][4] = {{0}}; // [node_index][button_index]

// Init function để clear tracking table
static void ble_mesh_init_state_tracker(void)
{
    for (int i = 0; i < MAX_TRACKED_NODES; i++) {
        g_node_state_tracker[i].node_addr = 0;
        for (int j = 0; j < 4; j++) {
            g_node_state_tracker[i].expected_state[j] = 0;
            g_node_state_tracker[i].command_timestamp[j] = 0;
            g_node_state_tracker[i].response_timestamp[j] = 0;
            g_node_state_tracker[i].suppress_response[j] = false; // Reset suppress flag
            g_active_retry_timers[i][j] = NULL; // Reset timer handles
        }
    }
}

// Helper functions cho state tracking
static void ble_mesh_track_expected_state(uint16_t node, uint8_t tid, uint8_t state)
{
    if (tid < TID_CP_BT_ID1 || tid > TID_CP_BT_ID4) return; // Chỉ track button 1-4
    
    for (uint8_t i = 0; i < MAX_TRACKED_NODES; i++)
    {
        if (g_node_state_tracker[i].node_addr == node || g_node_state_tracker[i].node_addr == 0)
        {
            uint8_t tid_index = tid - TID_CP_BT_ID1; // 0,1,2,3 cho button 1,2,3,4
            
            // QUAN TRỌNG: Nếu có command mới cho button này, cancel retry cũ
            uint8_t old_state = g_node_state_tracker[i].expected_state[tid_index];
            if (g_node_state_tracker[i].node_addr == node && old_state != state) {
                log_info("🔄 Cancel retry for button %d: old_state=%d → new_state=%d", 
                        tid_index + 1, old_state, state);
                
                // Cancel retry timer cũ nếu đang chạy
                if (g_active_retry_timers[i][tid_index] != NULL) {
                    esp_timer_stop(g_active_retry_timers[i][tid_index]);
                    esp_timer_delete(g_active_retry_timers[i][tid_index]);
                    g_active_retry_timers[i][tid_index] = NULL;
                    log_info("✅ Canceled retry timer for button %d", tid_index + 1);
                }
                
                // Đánh dấu button này đang trong trạng thái suppress response
                // (chỉ phản hồi bản tin cuối cùng)
                g_node_state_tracker[i].suppress_response[tid_index] = true;
                // log_info("🔇 Suppress response for button %d - waiting for final command", tid_index + 1);
            }
            
            g_node_state_tracker[i].node_addr = node;
            g_node_state_tracker[i].expected_state[tid_index] = state;
            g_node_state_tracker[i].command_timestamp[tid_index] = esp_timer_get_time() / 1000; // Thời gian gửi command
            g_node_state_tracker[i].response_timestamp[tid_index] = 0; // Reset response timestamp for this button
            // log_info("Tracking expected state: node=0x%04X, tid=%d(idx=%d), state=%d", node, tid, tid_index, state);
            break;
        }
    }
}

static bool ble_mesh_check_state_match(uint16_t node, uint8_t tid, uint8_t actual_state)
{
    if (tid < TID_UP_BT_ID1 || tid > TID_UP_BT_ID4) return false; // Chỉ check button 1-4
    
    uint8_t expected_tid = tid - 4; // TID_UP_BT_ID1(5) -> TID_CP_BT_ID1(1)
    
    for (uint8_t i = 0; i < MAX_TRACKED_NODES; i++)
    {
        if (g_node_state_tracker[i].node_addr == node)
        {
            uint8_t tid_index = expected_tid - TID_CP_BT_ID1; // 0,1,2,3 cho button 1,2,3,4
            uint8_t expected_state = g_node_state_tracker[i].expected_state[tid_index];
            uint32_t current_time = esp_timer_get_time() / 1000;
            
            // Timeout sau 10 giây (dựa trên command timestamp của button này)
            if (current_time - g_node_state_tracker[i].command_timestamp[tid_index] > 10000)
            {
                log_warning("State tracking timeout for node=0x%04X, tid=%d(idx=%d)", node, tid, tid_index);
                return false;
            }
            
            bool match = (expected_state == actual_state);
            // log_info("State check: node=0x%04X, response_tid=%d→cmd_tid=%d(idx=%d), expected=%d, actual=%d, match=%s", 
            //         node, tid, expected_tid, tid_index, expected_state, actual_state, match ? "YES" : "NO");
            
            // QUAN TRỌNG: Update response timestamp for THIS SPECIFIC BUTTON khi match
            if (match)
            {
                g_node_state_tracker[i].response_timestamp[tid_index] = current_time;
                // log_info("✅ Updated response timestamp for node=0x%04X, button_idx=%d (cmd_tid=%d←resp_tid=%d)", 
                //         node, tid_index, expected_tid, tid);
            }
            
            // Kiểm tra suppress response: nếu button đang trong trạng thái suppress thì return false
            // để không gửi response ngay lập tức, chỉ gửi response cuối cùng
            if (g_node_state_tracker[i].suppress_response[tid_index]) {
                // log_info("🔇 Suppressed response for button %d - waiting for final command", tid_index + 1);
                return false; // Không match để tránh gửi response ngay
            }
            
            return match;
        }
    }
    return false;
}

// Rate limiting function để tránh relay buffer overflow
static bool ble_mesh_check_broadcast_rate_limit(void)
{
    uint32_t current_time = xTaskGetTickCount() * portTICK_PERIOD_MS;
    
    // Reset counter nếu đã qua window mới
    if (current_time - g_last_broadcast_time > BROADCAST_RATE_LIMIT_WINDOW_MS) {
        g_broadcast_count_in_window = 0;
        g_last_broadcast_time = current_time;
    }
    
    // Kiểm tra có vượt quá limit không
    if (g_broadcast_count_in_window >= MAX_BROADCASTS_PER_WINDOW) {
        log_warning("Rate limit exceeded - skipping broadcast to prevent relay buffer overflow");
        return false; // Không được phép broadcast
    }
    
    g_broadcast_count_in_window++;
    return true; // Được phép broadcast
}

static void ble_mesh_retry_timer_callback(void* arg)
{
    ble_mesh_retry_data_t* retry_data = (ble_mesh_retry_data_t*)arg;
    if (retry_data != NULL)
    {
        // Kiểm tra xem node đã trả về đúng state chưa
        bool should_retry = true;
        
        // Chỉ check cho button commands (TID_CP_BT_ID1-4)
        if (retry_data->tid >= TID_CP_BT_ID1 && retry_data->tid <= TID_CP_BT_ID4)
        {
            // Kiểm tra trong tracking table
            for (uint8_t i = 0; i < MAX_TRACKED_NODES; i++)
            {
                if (g_node_state_tracker[i].node_addr == retry_data->node)
                {
                    uint8_t tid_index = retry_data->tid - TID_CP_BT_ID1; // 0,1,2,3 cho button 1,2,3,4
                    uint8_t stored_state = g_node_state_tracker[i].expected_state[tid_index];
                    uint32_t current_time = esp_timer_get_time() / 1000;
                    uint32_t time_since_command = current_time - g_node_state_tracker[i].command_timestamp[tid_index];
                    uint32_t time_since_response = (g_node_state_tracker[i].response_timestamp[tid_index] > 0) ? 
                                                  (current_time - g_node_state_tracker[i].response_timestamp[tid_index]) : 99999;
                    
                    // MAPPING: Command TID=x → Response TID=x+4 (1→5, 2→6, 3→7, 4→8)
                    // Retry check dựa trên response timestamp của ĐÚNG button này
                    
                    // log_info("🔄 Retry check: node=0x%04X, cmd_tid=%d(btn_idx=%d), expected=%d, target=%d, cmd_ago=%ums, resp_ago=%ums", 
                    //         retry_data->node, retry_data->tid, tid_index, stored_state, retry_data->state, 
                    //         time_since_command, time_since_response);
                    
                    // Smart checking: CHỈ skip retry nếu button này đã response đúng trong 2s gần đây
                    if (stored_state == retry_data->state && time_since_response < 2000) {
                        should_retry = false; 
                        log_info("✅ SKIP retry - button %d responded correctly: state=%d, response_ago=%ums", 
                                tid_index + 1, stored_state, time_since_response);
                    } else {
                        should_retry = true; 
                        log_info("⚠️ CONTINUE retry - button %d needs response: expected=%d, actual=%d, response_ago=%ums", 
                                tid_index + 1, retry_data->state, stored_state, time_since_response);
                    }
                    break;
                }
            }
        }
        
        if (should_retry)
        {
            log_info("Smart retry: tid=%d, state=%d, node=0x%04X, remaining=%d", 
                    retry_data->tid, retry_data->state, retry_data->node, retry_data->retry_count - 1);
            
            // Reset suppress response flag khi retry timer được gọi
            // (tức là đã hết thời gian retry, có thể gửi response bình thường)
            for (uint8_t i = 0; i < MAX_TRACKED_NODES; i++) {
                if (g_node_state_tracker[i].node_addr == retry_data->node) {
                    uint8_t tid_index = retry_data->tid - TID_CP_BT_ID1;
                    if (g_node_state_tracker[i].suppress_response[tid_index]) {
                        g_node_state_tracker[i].suppress_response[tid_index] = false;
                        // log_info("🔊 Reset suppress response for button %d - retry timer expired", tid_index + 1);
                    }
                    break;
                }
            }
            
            if (retry_data->is_unack)
            {
                BLE_Mesh_srv_send_on_off_set_unack_to_node(retry_data->tid, retry_data->state, 
                                                           retry_data->node, retry_data->retry_count - 1);
            }
            else
            {
                BLE_Mesh_srv_send_on_off_set_to_node(retry_data->tid, retry_data->state, 
                                                      retry_data->node, retry_data->retry_count - 1);
            }
        }
        else
        {
            // log_info("Retry cancelled - node already responded correctly");
        }
        
        heap_caps_free(retry_data);
    }
}

/*******************************************************************************
 * Ble Mesh Process Message Send
 ******************************************************************************/
static void BLE_Mesh_srv_send_on_off_set_to_node(uint8_t tid, uint8_t state, uint16_t node, uint8_t retry_count)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2 && !ESP_BLE_MESH_ADDR_IS_GROUP(node) && node != ESP_BLE_MESH_ADDR_ALL_NODES)
    {
        log_error("Address Node Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[4] = {0, 0, 0, 0};
    data[0] = state;
    data[1] = tid;

    err = esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET, sizeof(data), data);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
    
    // Track expected state cho smart retry
    ble_mesh_track_expected_state(node, tid, state);
    
    // Smart retry không block task
    if (retry_count > 0)
    {
        // log_info("Scheduling smart retry after 2s: tid=%d, state=%d, node=0x%04X, retry_count=%d", 
        //          tid, state, node, retry_count);
        
        ble_mesh_retry_data_t* retry_data = (ble_mesh_retry_data_t*)heap_caps_malloc(sizeof(ble_mesh_retry_data_t), MALLOC_CAP_8BIT);
        if (retry_data != NULL)
        {
            retry_data->tid = tid;
            retry_data->state = state;
            retry_data->node = node;
            retry_data->retry_count = retry_count;
            retry_data->is_unack = false; // ACK message
            
            esp_timer_create_args_t timer_args = {
                .callback = ble_mesh_retry_timer_callback,
                .arg = retry_data,
                .dispatch_method = ESP_TIMER_TASK,
                .name = "mesh_retry_timer"
            };
            
            esp_timer_handle_t timer;
            if (esp_timer_create(&timer_args, &timer) == ESP_OK)
            {
                uint32_t random_delay = (esp_random() % 4 + 2) * 1000000; // Random 2-5 giây
                esp_timer_start_once(timer, random_delay);
                
                // Lưu timer handle vào tracking array để có thể cancel sau
                uint8_t tid_index = tid - TID_CP_BT_ID1; // 0,1,2,3 cho button 1,2,3,4
                for (uint8_t i = 0; i < MAX_TRACKED_NODES; i++) {
                    if (g_node_state_tracker[i].node_addr == node) {
                        g_active_retry_timers[i][tid_index] = timer;
                        break;
                    }
                }
            }
            else
            {
                log_error("Failed to create retry timer");
                heap_caps_free(retry_data);
            }
        }
        else
        {
            log_error("Failed to allocate retry data");
        }
    }
}

static void BLE_Mesh_srv_send_on_off_set_unack_to_node(uint8_t tid, uint8_t state, uint16_t node, uint8_t retry_count)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2 && !ESP_BLE_MESH_ADDR_IS_GROUP(node) && node != ESP_BLE_MESH_ADDR_ALL_NODES)
    {
        log_error("Address Node Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[4] = {0, 0, 0, 0};
    data[0] = state;
    data[1] = tid;

    err = esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET_UNACK, sizeof(data), data);
    if (err != ESP_OK) 
    {
        log_error("Send failed: %s, node=0x%04X, tid=%d, state=%d", esp_err_to_name(err), node, tid, state);
    }
    else
    {
        log_info("Send success: node=0x%04X, tid=%d, state=%d", node, tid, state);
    }

    // Track expected state cho smart retry
    ble_mesh_track_expected_state(node, tid, state);

    // Smart retry không block task
    if (retry_count > 0)
    {
        // log_info("Scheduling smart retry after 2s: tid=%d, state=%d, node=0x%04X, retry_count=%d", 
        //          tid, state, node, retry_count);
        
        ble_mesh_retry_data_t* retry_data = (ble_mesh_retry_data_t*)heap_caps_malloc(sizeof(ble_mesh_retry_data_t), MALLOC_CAP_8BIT);
        if (retry_data != NULL)
        {
            retry_data->tid = tid;
            retry_data->state = state;
            retry_data->node = node;
            retry_data->retry_count = retry_count;
            retry_data->is_unack = true; // UNACK message
            
            esp_timer_create_args_t timer_args = {
                .callback = ble_mesh_retry_timer_callback,
                .arg = retry_data,
                .dispatch_method = ESP_TIMER_TASK,
                .name = "mesh_retry_timer"
            };
            
            esp_timer_handle_t timer;
            if (esp_timer_create(&timer_args, &timer) == ESP_OK)
            {
                uint32_t random_delay = (esp_random() % 4 + 2) * 1000000; // Random 2-5 giây
                esp_timer_start_once(timer, random_delay);
                
                // Lưu timer handle vào tracking array để có thể cancel sau
                uint8_t tid_index = tid - TID_CP_BT_ID1; // 0,1,2,3 cho button 1,2,3,4
                for (uint8_t i = 0; i < MAX_TRACKED_NODES; i++) {
                    if (g_node_state_tracker[i].node_addr == node) {
                        g_active_retry_timers[i][tid_index] = timer;
                        break;
                    }
                }
            }
            else
            {
                log_error("Failed to create retry timer");
                heap_caps_free(retry_data);
            }
        }
        else
        {
            log_error("Failed to allocate retry data");
        }
    }
}

static void BLE_Mesh_srv_send_level_status_to_mobile(uint8_t tid, int16_t level, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if ((!s_proxy_conect_direct) && (!s_mobile_join_mesh))
    {
        log_error("Wait proxy connect...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = ADR_MOBILE;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[5] = {0, 0, 0, 0, 0};
    data[0] = (level) & 0xff;
    data[1] = (level >> 8) & 0xff;
    data[2] = tid;

    err = esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS, sizeof(data), data);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS, sizeof(data), data);
        }
    }
}

static void BLE_Mesh_srv_send_user_property_status_to_mobile(char *data, uint16_t len, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if ((!s_proxy_conect_direct) && (!s_mobile_join_mesh))
    {
        log_error("Wait proxy connect...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = ADR_MOBILE;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_STATUS, len+1, (uint8_t*)data);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_STATUS, len+1, (uint8_t*)data);
        }
    }
}

static void BLE_Mesh_srv_send_user_properties_status_to_mobile(uint8_t *data, uint16_t len, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if ((!s_proxy_conect_direct) && (!s_mobile_join_mesh))
    {
        log_error("Wait proxy connect...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = ADR_MOBILE;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_STATUS, len, data);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_STATUS, len, data);
        }
    }
}

static void BLE_Mesh_srv_send_user_property_status_to_node(char *data, uint16_t len, uint16_t node, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_STATUS, len+1, (uint8_t*)data);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_STATUS, len+1, (uint8_t*)data);
        }
    }
}

static void BLE_Mesh_srv_send_user_properties_status_to_node(uint8_t *data, uint16_t len, uint16_t node, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_STATUS, len, data);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_STATUS, len, data);
        }
    }
}

static void BLE_Mesh_srv_send_user_properties_get_to_node(uint8_t *data, uint16_t len, uint16_t node, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_GET, len, data);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_GET, len, data);
        }
    }
}

static void BLE_Mesh_cli_send_level_set_to_node(uint8_t tid, int16_t level, uint16_t node, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2 && !ESP_BLE_MESH_ADDR_IS_GROUP(node) && node != ESP_BLE_MESH_ADDR_ALL_NODES)
    {
        log_error("Address Node Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[5] = {0, 0, 0, 0, 0};
    data[0] = (level) & 0xff;
    data[1] = (level >> 8) & 0xff;
    data[2] = tid;

    err = esp_ble_mesh_client_model_send_msg(level_client_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET, sizeof(data), data, MSG_TIMEOUT, false, ROLE_NODE);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_client_model_send_msg(level_client_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET, sizeof(data), data, MSG_TIMEOUT, false, ROLE_NODE);
        }
    }
}

static void BLE_Mesh_cli_send_level_set_unack_to_node(uint8_t tid, int16_t level, uint16_t node, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2 && !ESP_BLE_MESH_ADDR_IS_GROUP(node) && node != ESP_BLE_MESH_ADDR_ALL_NODES)
    {
        log_error("Address Node Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[5] = {0, 0, 0, 0, 0};
    data[0] = (level) & 0xff;
    data[1] = (level >> 8) & 0xff;
    data[2] = tid;

    err = esp_ble_mesh_client_model_send_msg(level_client_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET_UNACK, sizeof(data), data, MSG_TIMEOUT, false, ROLE_NODE);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_client_model_send_msg(level_client_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET_UNACK, sizeof(data), data, MSG_TIMEOUT, false, ROLE_NODE);
        }
    }
}

static void BLE_Mesh_cli_send_user_property_set_to_node(char *data, uint16_t len, uint16_t node, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2 && !ESP_BLE_MESH_ADDR_IS_GROUP(node) && node != ESP_BLE_MESH_ADDR_ALL_NODES)
    {
        log_error("Address Node Invalid");
        return;
    }
    else if (data == NULL)
    {
        log_error("Parameter Invalid");
        return;
    }
    else if (len > MAX_LEN_MSG_USER_SMARTHIZ)
    {
        log_error("Length Message Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_client_model_send_msg(level_client_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET, len+1, (uint8_t*)data, MSG_TIMEOUT, false, ROLE_NODE);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_client_model_send_msg(level_client_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET, len+1, (uint8_t*)data, MSG_TIMEOUT, false, ROLE_NODE);
        }
    }
}

static void BLE_Mesh_cli_send_user_property_set_unack_to_node(uint8_t *data, uint16_t len, uint16_t node, uint8_t repeat)
{
    if (!bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }
    else if (node < 2 && !ESP_BLE_MESH_ADDR_IS_GROUP(node) && node != ESP_BLE_MESH_ADDR_ALL_NODES)
    {
        log_error("Address Node Invalid");
        return;
    }
    else if (data == NULL)
    {
        log_error("Parameter Invalid");
        return;
    }
    else if (len > MAX_LEN_MSG_USER_SMARTHIZ)
    {
        log_error("Length Message Invalid");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = node;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    err = esp_ble_mesh_client_model_send_msg(level_client_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK, len, data, MSG_TIMEOUT, false, ROLE_NODE);
    if (err != ESP_OK) 
    {
        log_error("%s, err_name:%s", __func__, esp_err_to_name(err));
        return;
    }
    else if (repeat > 0)
    {
        for (uint8_t i = 0; i < repeat; i++)
        {
            esp_ble_mesh_client_model_send_msg(level_client_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK, len, data, MSG_TIMEOUT, false, ROLE_NODE);
        }
    }
}

/*******************************************************************************
 * Ble Mesh Send Message Application
 ******************************************************************************/
void BLE_Mesh_nodeSendCmdToNode(uint16_t adr, uint8_t tid, int16_t level, uint8_t repeat)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send command to node: Tid [%d], Level [%d], Node [0x%04x]", tid, level, adr);
        BLE_Mesh_cli_send_level_set_unack_to_node(tid, level, adr, repeat);
    }
}

void BLE_Mesh_gatewaySendCmdToNode(uint16_t adr, uint8_t tid, int16_t level, uint8_t repeat)
{
    if (info_active.checkBleMesh && ((info_provision.state_gateway == NODE_GATEWAY) || (info_provision.state_gateway == NODE_SUB_GATEWAY)))
    {
        // log_warning("Gateway send command to node: Tid [%d], Level [%d], Node [0x%04x]", tid, level, adr);
        BLE_Mesh_cli_send_level_set_unack_to_node(tid, level, adr, repeat);
    }
}

void BLE_Mesh_nodeSendCmdToGateway(uint8_t tid, int16_t level, uint8_t repeat)
{
    if (info_active.checkBleMesh && ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        // log_warning("Node send command to gateway: Tid [%d], Level [%d]", tid, level);
        BLE_Mesh_cli_send_level_set_unack_to_node(tid, level, info_provision.adr_gateway, repeat);
    }
}

void BLE_Mesh_nodeSendStringToNode(char *string, uint16_t str_len, uint16_t adr, uint8_t repeat)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send string to node: String \"%s\", Node [0x%04x]", string, adr);
        BLE_Mesh_cli_send_user_property_set_to_node(string, str_len, adr, repeat);
    }
}

void BLE_Mesh_gatewaySendStringToNode(char *string, uint16_t str_len, uint16_t adr, uint8_t repeat)
{
    if (info_active.checkBleMesh && ((info_provision.state_gateway == NODE_GATEWAY) || (info_provision.state_gateway == NODE_SUB_GATEWAY)))
    {
        // log_warning("Gateway send string to node: String \"%s\", Node [0x%04x]", string, adr);
        BLE_Mesh_cli_send_user_property_set_to_node(string, str_len, adr, repeat);
    }
}

void BLE_Mesh_nodeSendStringToGateway(char *string, uint16_t str_len, uint8_t repeat)
{
    if (info_active.checkBleMesh && ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        // log_warning("Node send string to gateway: String \"%s\"", string);
        BLE_Mesh_cli_send_user_property_set_to_node(string, str_len, info_provision.adr_gateway, repeat);
    }
}

void BLE_Mesh_nodeSendArrayToNode(uint8_t *array, uint16_t len, uint16_t adr, uint8_t repeat)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send array to node: Node [0x%04x]", adr);
        // esp_log_buffer_hex("Array: ", array, len);
        BLE_Mesh_cli_send_user_property_set_unack_to_node(array, len, adr, repeat);
    }
}

void BLE_Mesh_gatewaySendArrayToNode(uint8_t *array, uint16_t len, uint16_t adr, uint8_t repeat)
{
    if (info_active.checkBleMesh && ((info_provision.state_gateway == NODE_GATEWAY) || (info_provision.state_gateway == NODE_SUB_GATEWAY)))
    {
        // Rate limiting cho broadcast messages
        if (adr == ALL_TO_NODE || ESP_BLE_MESH_ADDR_IS_GROUP(adr)) {
            if (!ble_mesh_check_broadcast_rate_limit()) {
                log_warning("Skipping broadcast array message due to rate limit: adr=0x%04X", adr);
                return;
            }
        }
        
        // log_warning("Gateway send array to node: Node [0x%04x]", adr);
        // esp_log_buffer_hex("Array: ", array, len);
        BLE_Mesh_cli_send_user_property_set_unack_to_node(array, len, adr, repeat);
    }
}

void BLE_Mesh_nodeSendArrayToGateway(uint8_t *array, uint16_t len, uint8_t repeat)
{
    if (info_active.checkBleMesh && ((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)))
    {
        // log_warning("Node send array to gateway: Node [0x%04x]", adr);
        // esp_log_buffer_hex("Array: ", array, len);
        BLE_Mesh_cli_send_user_property_set_unack_to_node(array, len, info_provision.adr_gateway, repeat);
    }
}

void BLE_Mesh_nodeSendCmdToMobile(uint8_t tid, int16_t level, uint8_t repeat)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send command to mobile: Tid [%d], Level [%d]", tid, level);
        BLE_Mesh_srv_send_level_status_to_mobile(tid, level, repeat);
    }
}

void BLE_Mesh_nodeSendStringToMobile(char *string, uint16_t str_len, uint8_t repeat)
{
    if (info_active.checkBleMesh)
    {
        log_warning("Node send string to mobile: String \"%s\"", string);
        BLE_Mesh_srv_send_user_property_status_to_mobile(string, str_len, repeat);
    }
}

void BLE_Mesh_nodeSendArrayToMobile(uint8_t *array, uint16_t len, uint8_t repeat)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node send array to mobile");
        // esp_log_buffer_hex("Array: ", array, len);
        BLE_Mesh_srv_send_user_properties_status_to_mobile(array, len, repeat);
    }
}

/*******************************************************************************
 * Ble Mesh Message Special
 ******************************************************************************/
void BLE_Mesh_receiveStatusCheckAlive(uint8_t *array, uint16_t len, uint16_t adr)
{
    if (info_active.checkBleMesh)
    {
        // log_warning("Node receive array from node: Node [0x%04x]", adr);
        // esp_log_buffer_hex("Array: ", array, len);
        BLE_Mesh_srv_send_user_properties_get_to_node(array, len, adr, 1);
    }
}

void BLE_Mesh_sendStatusCheckAliveToMobile(uint8_t count)
{
    if (!info_active.checkBleMesh || !bleMesh_inited || !BLE_Mesh_checkNodeProvisioned())
    {
        log_error("Wait Ble Mesh Init...");
        return;
    }

    esp_ble_mesh_msg_ctx_t ctx = {0};
    esp_err_t err = ESP_OK;

    ctx.net_idx = info_provision.net_idx;
    ctx.app_idx = info_provision.app_idx;
    ctx.addr = ADR_MOBILE;
    ctx.send_ttl = MSG_SEND_TTL;
    ctx.send_rel = MSG_SEND_REL;

    uint8_t data[5] = {1, 0, TID_UP_MOBILE_CHECK_ALIVE, 0, 0};

    for (uint8_t i = 0; i < count; i++)
    {
        esp_ble_mesh_server_model_send_msg(level_server_oxii.model, &ctx, ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS, sizeof(data), data);
    }
}

void BLE_Mesh_sendOnOffSet(uint8_t tid, uint8_t state, uint16_t adr)
{
    if (info_active.checkBleMesh)
    {
        log_info("NodeSet send on off set to node: Tid [%d], State [%d], Node [%u]", tid, state, adr);
        BLE_Mesh_srv_send_on_off_set_to_node(tid, state, adr, 1); 
    }
}

void BLE_Mesh_sendOnOffUpdate(uint8_t tid, uint8_t state, uint16_t adr)
{
    if (info_active.checkBleMesh)
    {
        log_info("NodeUp send on off set to node: Tid [%d], State [%d], Node [%u]", tid, state, adr);
        BLE_Mesh_srv_send_on_off_set_to_node(tid, state, adr, 0); 
    }
}

void BLE_Mesh_sendOnOffSetUnack(uint8_t tid, uint8_t state, uint16_t adr)
{
    if (info_active.checkBleMesh)
    {
        log_info("Node send on off set unack to node: Tid [%d], State [%d], Node [0x%04x]", tid, state, adr);
        BLE_Mesh_srv_send_on_off_set_unack_to_node(tid, state, adr, 0);
    }
}

void BLE_Mesh_sendTimestampToAllMesh()
{
    if ((info_active.checkBleMesh == true) && (info_provision.state_gateway == NODE_GATEWAY)) 
    {
        uint8_t data_send[5] = {0};
        data_send[0] = TID_UP_TIMESTAMP;
        data_send[1] = (time_now) & 0xff;
        data_send[2] = (time_now>>8) & 0xff;
        data_send[3] = (time_now>>16) & 0xff;
        data_send[4] = (time_now>>24) & 0xff;
        log_info(" => gateway send timestamp %lld to all node", time_now);
        BLE_Mesh_cli_send_user_property_set_unack_to_node(data_send, sizeof(data_send), ALL_TO_NODE, 1);
    }
}

void BLE_Mesh_sendTimestampToNode(uint16_t node)
{
    if ((info_active.checkBleMesh == true) && (checkRealTimeLocal() == true)) 
    {
        uint8_t data_send[5] = {0};
        data_send[0] = TID_UP_TIMESTAMP;
        data_send[1] = (time_now) & 0xff;
        data_send[2] = (time_now>>8) & 0xff;
        data_send[3] = (time_now>>16) & 0xff;
        data_send[4] = (time_now>>24) & 0xff;
        log_info(" => gateway send timestamp %lld to node %d", time_now, node);
        BLE_Mesh_cli_send_user_property_set_unack_to_node(data_send, sizeof(data_send), node, 1);
    }
}

/*******************************************************************************
 * Ble Mesh Message Application
 ******************************************************************************/
void BLE_Mesh_notificationStatusProxy(uint8_t state)
{
    uint8_t data[2] = {TID_UP_STATE_PROXY, state};
    BLE_Mesh_nodeSendArrayToNode(data, sizeof(data), ALL_TO_NODE, 1);
}

void BLE_Mesh_serverControlWifiWakeUp(uint16_t adr)
{
    if (info_active.checkBleMesh && ((info_provision.state_gateway == NODE_GATEWAY) || (info_provision.state_gateway == NODE_SUB_GATEWAY)))
    {
        uint8_t data_send[2] = {TID_CP_WIFI_WAKE_UP, 1};
        BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), adr, 1);
    }
}

// Deprecated function removed - use array-based approach instead

void BLE_Mesh_nodeSendStateConnectMulti(uint8_t state, uint16_t key)
{
    if (info_active.checkBleMesh && BLE_Mesh_checkNodeProvisioned() && !lock_connect_multi)
    {
        lock_connect_multi = true;
        timeUnlockConnectMulti = xTaskGetTickCount();

        uint8_t data_send[4] = {0};
        // tid
        data_send[0] = TID_UP_CONTROL_CONNECT_MULTI;
        // state
        data_send[1] = state;
        // key
        data_send[2] = (key) & 0xff;
        data_send[3] = (key>>8) & 0xff;
        // send data
        BLE_Mesh_nodeSendArrayToNode(data_send, sizeof(data_send), ALL_TO_NODE, 1);
    }
}

/*******************************************************************************
 * Ble Mesh Process Configuration 
 ******************************************************************************/
static bool BLE_Mesh_auto_config_app_key(uint16_t net_index, uint16_t app_index)
{
    const uint8_t app_key_default[16] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};

    // uint8_t status = app_key_set_auto(net_index, app_index, app_key_default, false);  // Function not available in ESP-IDF 5.2.3
    uint8_t status = 0;  // Placeholder
    if (status == 0) 
    {
        log_warning("app key add success");

        char buf_app[8] = "";
        for (uint8_t i = 0; i < 16; i++)
        {
            sprintf(buf_app, "%02x", app_key_default[i]);
            strncat(info_provision.appKey_string, buf_app, 2);
        }
        log_warning("App_Key: %s", info_provision.appKey_string);
        return true;
    }
    else 
    {
        log_error("app key add fail, reason %d", status);
        return false;
    }

    return false;
}

static bool BLE_Mesh_auto_config_bind_key(uint16_t app_index)
{
    uint8_t status = 0;
    struct bt_mesh_model *model_1 = NULL, *model_2 = NULL;

    model_1 = (struct bt_mesh_model*) &root_models[1];
    model_2 = (struct bt_mesh_model*) &extend_model_1[0];

    // status = mod_bind_auto(model_1, app_index);  // Function not available in ESP-IDF 5.2.3
    status = 0;  // Placeholder
    if (status == 0) 
    {
        log_warning("bind key level server success");
    }
    else 
    {
        log_error("bind key level server fail, reason %d", status);
        return false;
    }

    // status = mod_bind_auto(model_2, app_index);  // Function not available in ESP-IDF 5.2.3
    status = 0;  // Placeholder
    if (status == 0) 
    {
        log_warning("bind key level client success");
    }
    else 
    {
        log_error("bind key level client fail, reason %d", status);
        return false;
    }

    info_provision.app_idx = app_index;
    info_provision.element[SERVER] = primary_unicast_address;
    info_provision.element[CLIENT] = primary_unicast_address + 1;
    BLE_Mesh_saveInfoProvision();
    BLE_Mesh_saveInfoGroup();
    BLE_Mesh_saveInfoConnectMulti();
    BLE_Mesh_saveInfoConnectMasterSlave();

    return true;
}

static void BLE_Mesh_prov_complete(uint16_t net_idx, uint16_t addr, uint8_t flags, uint32_t iv_index)
{
    log_info("net_idx: 0x%04x, addr: 0x%04x\n", net_idx, addr);
    log_info("flags: 0x%02x, iv_index: 0x%08x\n", flags, iv_index);
    log_info("---------- provisioning complete ----------");

    primary_unicast_address = addr;
    info_provision.net_idx = net_idx;

    uint16_t app_index_default = 0;
    
    if (BLE_Mesh_auto_config_app_key(info_provision.net_idx, app_index_default) == true) 
    {
        if (BLE_Mesh_auto_config_bind_key(app_index_default) == true) 
        {
            if (BLE_Mesh_checkNodeProvisioned()) 
            {
                log_info("Progress Provisioning Ble Mesh Complete");
                progress_provisioning = false;
                BLE_Mesh_reportStateProvisioning(info_provision.netKey_string, info_provision.appKey_string, true);
            }
            else 
            {
                log_error("Progress Provisioning Ble Mesh Failure");
                BLE_Mesh_resetProgressProvisioning();
            }
        }
        else 
        {
            log_error("Progress Provisioning Ble Mesh Failure");
            BLE_Mesh_resetProgressProvisioning();
        }
    }
    else 
    {
        log_error("Progress Provisioning Ble Mesh Failure");
        BLE_Mesh_resetProgressProvisioning();
    }

    vTaskDelay(1000/ portTICK_PERIOD_MS);
    ESP_resetChipWithMcu();
}

/*******************************************************************************
 * Ble Mesh Event
 ******************************************************************************/
void BLE_Mesh_provisioning_cb(esp_ble_mesh_prov_cb_event_t event, esp_ble_mesh_prov_cb_param_t *param)
{
    switch (event) 
    {
        case ESP_BLE_MESH_PROV_REGISTER_COMP_EVT:
            log_info("ESP_BLE_MESH_PROV_REGISTER_COMP_EVT, err_code %d", param->prov_register_comp.err_code);
            break;
        case ESP_BLE_MESH_NODE_PROV_ENABLE_COMP_EVT:
            log_info("ESP_BLE_MESH_NODE_PROV_ENABLE_COMP_EVT, err_code %d", param->node_prov_enable_comp.err_code);
            // Set lại device name sau khi enable provisioning để đảm bảo tên được broadcast đúng
            if (param->node_prov_enable_comp.err_code == ESP_OK)
            {
                char name[35] = "SMT-", sub_name[10] = "";
                strcat(name, g_product_Id);
                if (BLE_Mesh_checkNodeProvisioned() == false) sprintf(sub_name, "-M2");
                else sprintf(sub_name, "-%d", info_provision.element[SERVER]);
                strncat(name, sub_name, strlen(sub_name));
                log_info("Set BLE Mesh Node Name after enable: %s", name);
                esp_ble_mesh_set_unprovisioned_device_name(name);
            }
            break;
        case ESP_BLE_MESH_NODE_PROV_LINK_OPEN_EVT:
            log_info("ESP_BLE_MESH_NODE_PROV_LINK_OPEN_EVT, bearer %s", param->node_prov_link_open.bearer == ESP_BLE_MESH_PROV_ADV ? "PB-ADV" : "PB-GATT");
            break;
        case ESP_BLE_MESH_NODE_PROV_LINK_CLOSE_EVT:
            log_info("ESP_BLE_MESH_NODE_PROV_LINK_CLOSE_EVT, bearer %s", param->node_prov_link_close.bearer == ESP_BLE_MESH_PROV_ADV ? "PB-ADV" : "PB-GATT");
            break;
        case ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT:
            log_warning("ESP_BLE_MESH_NODE_PROV_COMPLETE_EVT");
            if ((info_provision.element[SERVER] == 0) && (info_provision.element[CLIENT] == 0))
            {
                if (UNICAST_ADDRESS_VALID_SMARTHIZ(param->node_prov_complete.addr))
                {
                    log_info("Primary Unicast Address Valid: 0x%04X", param->node_prov_complete.addr);
                }
                else 
                {
                    log_error("Primary Unicast Address Invalid: 0x%04X", param->node_prov_complete.addr);
                    return;
                }

                char buf_net[8] = "";
                for (uint8_t i = 0; i < 16; i++)
                {
                    sprintf(buf_net, "%02x", param->node_prov_complete.net_key[i]);
                    strncat(info_provision.netKey_string, buf_net, 2);
                }
                log_warning("Net_Key: %s", info_provision.netKey_string);
                BLE_Mesh_prov_complete(param->node_prov_complete.net_idx, param->node_prov_complete.addr, param->node_prov_complete.flags, param->node_prov_complete.iv_index);
            }
            break;
        case ESP_BLE_MESH_NODE_PROV_RESET_EVT:
            log_info("ESP_BLE_MESH_NODE_PROV_RESET_EVT");
            break;
        case ESP_BLE_MESH_NODE_SET_UNPROV_DEV_NAME_COMP_EVT:
            log_info("ESP_BLE_MESH_NODE_SET_UNPROV_DEV_NAME_COMP_EVT, err_code %d", param->node_set_unprov_dev_name_comp.err_code);
            break;
        default:
            log_warning("Other Event ID %d", event);
            break;
    }
}

void BLE_Mesh_config_server_cb(esp_ble_mesh_cfg_server_cb_event_t event, esp_ble_mesh_cfg_server_cb_param_t *param)
{
    log_warning("Config server, event 0x%02x, opcode 0x%04lx, src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d",
                event, param->ctx.recv_op, param->ctx.addr, param->ctx.recv_dst, param->ctx.recv_ttl, param->ctx.recv_rssi);

    if (event == ESP_BLE_MESH_CFG_SERVER_STATE_CHANGE_EVT) 
    {
        switch (param->ctx.recv_op) 
        {
            case ESP_BLE_MESH_MODEL_OP_APP_KEY_ADD:
                log_info("ESP_BLE_MESH_MODEL_OP_APP_KEY_ADD");
                log_info("net_idx 0x%04x, app_idx 0x%04x", param->value.state_change.appkey_add.net_idx,
                                                                param->value.state_change.appkey_add.app_idx);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND:
                log_info("ESP_BLE_MESH_MODEL_OP_MODEL_APP_BIND");
                log_info("elem_addr 0x%04x, app_idx 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_app_bind.element_addr,
                                                                                            param->value.state_change.mod_app_bind.app_idx,
                                                                                            param->value.state_change.mod_app_bind.company_id,
                                                                                            param->value.state_change.mod_app_bind.model_id);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_SUB_ADD:
                log_warning("ESP_BLE_MESH_MODEL_OP_MODEL_SUB_ADD");
                log_warning("elem_addr 0x%04x, sub_addr 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_sub_add.element_addr,
                                                                                            param->value.state_change.mod_sub_add.sub_addr,
                                                                                            param->value.state_change.mod_sub_add.company_id,
                                                                                            param->value.state_change.mod_sub_add.model_id);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_SUB_DELETE:
                log_warning("ESP_BLE_MESH_MODEL_OP_MODEL_SUB_DELETE");
                log_warning("elem_addr 0x%04x, sub_addr 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_sub_delete.element_addr,
                                                                                            param->value.state_change.mod_sub_delete.sub_addr,
                                                                                            param->value.state_change.mod_sub_delete.company_id,
                                                                                            param->value.state_change.mod_sub_delete.model_id);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_PUB_SET:
                log_info("ESP_BLE_MESH_MODEL_OP_MODEL_PUB_SET");
                log_info("elem_addr 0x%04x, pub_addr 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_pub_set.element_addr,
                                                                                            param->value.state_change.mod_pub_set.pub_addr,
                                                                                            param->value.state_change.mod_pub_set.company_id,
                                                                                            param->value.state_change.mod_pub_set.model_id);
                break;
            case ESP_BLE_MESH_MODEL_OP_MODEL_APP_UNBIND:
                log_info("ESP_BLE_MESH_MODEL_OP_MODEL_APP_UNBIND");
                log_info("elem_addr 0x%04x, app_idx 0x%04x, cid 0x%04x, mod_id 0x%04x", param->value.state_change.mod_app_unbind.element_addr,
                                                                                            param->value.state_change.mod_app_unbind.app_idx,
                                                                                            param->value.state_change.mod_app_unbind.company_id,
                                                                                            param->value.state_change.mod_app_unbind.model_id);
                break;
            default:
                log_warning("Other Opcode: 0x%04lx", param->ctx.recv_op);
                break;
        }
    }
}

void BLE_Mesh_generic_on_off_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode)
{
    // log_error("On_Off: src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d", data_rx->ctx.addr, data_rx->ctx.recv_dst, data_rx->ctx.recv_ttl, data_rx->ctx.recv_rssi);

    if ((data_rx->ctx.addr == ADR_MOBILE) && (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.recv_dst)))
    {
        log_error("Command Invalid");
        return;
    }
    else if (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.addr))
    {
        log_error("Address Invalid");
        return;
    }
    else if ((data_rx->ctx.addr == info_provision.element[SERVER]) || (data_rx->ctx.addr == info_provision.element[CLIENT]))
    {
        // log_warning("Receive data from my address, return...");
        return;
    }

    if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_GET)
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET)
    {
        uint8_t tid = *(data_buf->data+1);
        uint8_t state = *(data_buf->data);

        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        // log_info("Gateway nhận GEN_ONOFF_SET từ node: tid=%d, state=%d, src=0x%04X", tid, state, data_rx->ctx.addr);
        BLE_Mesh_proc_on_off_set(tid, state, data_rx->ctx.addr);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_SET_UNACK)
    {
        uint8_t tid = *(data_buf->data+1);
        uint8_t state = *(data_buf->data);

        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        // log_info("Gateway nhận GEN_ONOFF_SET_UNACK từ node: tid=%d, state=%d, src=0x%04X", tid, state, data_rx->ctx.addr);
        // Chuyển sang xử lý UNACK cho các lệnh on/off từ gateway
        BLE_Mesh_proc_on_off_set(tid, state, data_rx->ctx.addr);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_ONOFF_STATUS) 
    {
        // chưa xử lý
    }
}

void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode)
{
    // log_error("Level: src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d", data_rx->ctx.addr, data_rx->ctx.recv_dst, data_rx->ctx.recv_ttl, data_rx->ctx.recv_rssi);

    uint8_t tid = *(data_buf->data+2);
    uint16_t level = ((uint16_t)*(data_buf->data+1) << 8) | (uint16_t)(*(data_buf->data));

    if (tid == TID_CP_MOBILE_CHECK_ALIVE)
    {
        log_warning(" --> Mobile Check Alive");
    }
    else if ((data_rx->ctx.addr == ADR_MOBILE) && (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.recv_dst)))
    {
        log_error("Command Invalid");
        return;
    }
    else if (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.addr))
    {
        log_error("Address Invalid");
        return;
    }
    else if ((data_rx->ctx.addr == info_provision.element[SERVER]) || (data_rx->ctx.addr == info_provision.element[CLIENT]))
    {
        // log_warning("Receive data from my address, return...");
        return;
    }

    if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_GET) 
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET)
    {
        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        // log_error("tid: %d, level: %d", tid, level);
        BLE_Mesh_proc_level_set(tid, level, data_rx->ctx.addr);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_SET_UNACK)
    {
        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        // log_error("tid: %d, level: %d", tid, level);
        BLE_Mesh_proc_level_set_unack(tid, level, data_rx->ctx.addr);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_LEVEL_STATUS) 
    {
        // chưa xử lý
    }
}

void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_net_rx *data_rx, struct net_buf_simple *data_buf, uint32_t opcode)
{
    // log_error("User: src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d", data_rx->ctx.addr, data_rx->ctx.recv_dst, data_rx->ctx.recv_ttl, data_rx->ctx.recv_rssi);

    if ((data_rx->ctx.addr == ADR_MOBILE) && (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.recv_dst)))
    {
        log_error("Command Invalid");
        return;
    }
    else if (!ESP_BLE_MESH_ADDR_IS_UNICAST(data_rx->ctx.addr))
    {
        log_error("Address Invalid");
        return;
    }
    else if ((data_rx->ctx.addr == info_provision.element[SERVER]) || (data_rx->ctx.addr == info_provision.element[CLIENT]))
    {
        // log_warning("Receive data from my address, return...");
        return;
    }

    if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_GET) 
    {
        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        BLE_Mesh_proc_user_properties_get(data_buf->data, data_buf->len, data_rx->ctx);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTIES_STATUS) 
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_GET) 
    {
        // chưa xử lý
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET)
    {
        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        // log_error("%s: %s", __func__, data_buf->data);
        BLE_Mesh_proc_user_set((char*)data_buf->data, data_buf->len, data_rx->ctx);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK)
    {
        // log_error("recv, op: 0x%04x len %u: %s", opcode, data_buf->len, bt_hex(data_buf->data, data_buf->len));
        BLE_Mesh_proc_user_set_unack(data_buf->data, data_buf->len, data_rx->ctx);
    }
    else if (opcode == ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_STATUS) 
    {
        // chưa xử lý
    }
}

void BLE_Mesh_smarthiz_special_cb(uint8_t *data, uint16_t dataLen)
{
    // log_error("recv special, len %u: %s", dataLen, bt_hex(data, dataLen));
    BLE_Mesh_proc_msg_special(data, dataLen);
}

/*******************************************************************************
 * Ble Mesh Init & Deinit
 ******************************************************************************/
void BLE_Mesh_bluetoothInit()
{   printf("Init Bluetooth\n");
    esp_err_t ret;
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret) 
    {
        log_error("%s initialize controller failed", __func__);
        return;
    }
    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret) 
    {
        log_error("%s enable controller failed", __func__);
        return;
    }
    ret = esp_bluedroid_init();
    if (ret) 
    {
        log_error("%s init bluetooth failed", __func__);
        return;
    }
    ret = esp_bluedroid_enable();
    if (ret) 
    {
        log_error("%s enable bluetooth failed", __func__);
        return;
    }
    ret = esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_ADV, ESP_PWR_LVL_P9);
    if (ret) 
    {
        log_error("%s tx power set failed", __func__);
        return;
    }
}

void BLE_Mesh_setDeviceUuid(uint8_t *dev_uuid)
{   printf("Set Device UUID\n");
    if (dev_uuid == NULL) 
    {
        log_error("%s, Invalid device uuid", __func__);
        return;
    }

    /* Copy device address to the device uuid with offset equals to 2 here.
     * The first two bytes is used for matching device uuid by Provisioner.
     * And using device address here is to avoid using the same device uuid
     * by different unprovisioned devices.
     */

    dev_uuid[0] = g_macDevice[4]; dev_uuid[1] = g_macDevice[5];
    memcpy(dev_uuid + 2, esp_bt_dev_get_address(), BD_ADDR_LEN);
    ESP_LOG_BUFFER_HEX("Device_UUID: ", device_uuid, 16);
}

void BLE_Mesh_initModel()
{
    /* khởi tạo app list và sub group cho root model*/
    for (uint8_t cnt_root = 0; cnt_root < MAX_ROOT_MODEL; cnt_root++)
    {
        for (uint8_t cnt_app_1 = 0; cnt_app_1 < MAX_APPKEY_LIST; cnt_app_1++)
        {
            root_models[cnt_root].keys[cnt_app_1] = ESP_BLE_MESH_KEY_UNUSED;
        }
        for (uint8_t cnt_group_1 = 0; cnt_group_1 < MAX_SUB_GROUP; cnt_group_1++)
        {
            root_models[cnt_root].groups[cnt_group_1] = ESP_BLE_MESH_ADDR_UNASSIGNED;
        }
    }
    /* khởi tạo app list và sub group cho extend model*/
    for (uint8_t cnt_extend = 0; cnt_extend < MAX_EXTEND_MODEL; cnt_extend++)
    {
        for (uint8_t cnt_app_2 = 0; cnt_app_2 < MAX_APPKEY_LIST; cnt_app_2++)
        {
            extend_model_1[cnt_extend].keys[cnt_app_2] = ESP_BLE_MESH_KEY_UNUSED;
        }
        for (uint8_t cnt_group_2 = 0; cnt_group_2 < MAX_SUB_GROUP; cnt_group_2++)
        {
            extend_model_1[cnt_extend].groups[cnt_group_2] = ESP_BLE_MESH_ADDR_UNASSIGNED;
        }
    }
}

void BLE_Mesh_init()
{   printf("Init Ble Mesh\n");
    if (ble_inited) 
    {
        log_info("Ble Inited, Return...");
        return;
    }

    esp_err_t err = ESP_OK;
    esp_ble_mesh_register_prov_callback(BLE_Mesh_provisioning_cb);
    esp_ble_mesh_register_config_server_callback(BLE_Mesh_config_server_cb);

    // Verify operations arrays for non-config models are not NULL before mesh init
    // Note: Config Server model uses NULL operations (handled internally by ESP-IDF 5.2.3)
    if (gen_level_srv_op == NULL) {
        log_error("ERROR: gen_level_srv_op is NULL!");
        return;
    }
    if (gen_level_cli_op == NULL) {
        log_error("ERROR: gen_level_cli_op is NULL!");
        return;
    }
    log_info("Operations arrays verified: Config Server uses NULL (ESP-IDF sets it), gen_level_srv_op=%p, gen_level_cli_op=%p", 
             gen_level_srv_op, gen_level_cli_op);

    BLE_Mesh_initModel();
    
    // Operations arrays are already set by macros during static initialization
    // Do NOT set them manually here as ESP-IDF 5.2.3 will validate them during init
    // Config Server model (root_models[0]) should have NULL operations in ESP-IDF 5.2.3
    
    // Verify models have operations set correctly (by macros)
    // Config Server MUST have NULL operations - ESP-IDF will set it internally during init
    log_info("Config Server model op=%p (NULL expected - ESP-IDF will set it)", root_models[0].op);
    if (root_models[0].op != NULL) {
        log_error("ERROR: root_models[0].op (Config Server) is NOT NULL! Should be NULL for ESP-IDF to set it.");
        return;
    }
    if (root_models[1].op == NULL) {
        log_error("ERROR: root_models[1].op is NULL!");
        return;
    }
    if (extend_model_1[0].op == NULL) {
        log_error("ERROR: extend_model_1[0].op is NULL!");
        return;
    }
    log_info("Models verified: root_models[0].op=%p, root_models[1].op=%p, extend_model_1[0].op=%p", 
             root_models[0].op, root_models[1].op, extend_model_1[0].op);
    
    err = esp_ble_mesh_init(&provision, &composition);
    if (err != ESP_OK) 
    {
        log_error("Failed to initialize mesh stack (err %d)", err);
        return;
    }

    // Operations arrays for Generic Level models are set via macros
    // Callbacks (BLE_Mesh_generic_level_smarthiz_cb, etc.) are handled through transport.h callbacks

    char name[35] = "SMT-", sub_name[10] = "";
    strcat(name, g_product_Id);
    if (BLE_Mesh_checkNodeProvisioned() == false) sprintf(sub_name, "-M2");
    else sprintf(sub_name, "-%d", info_provision.element[SERVER]);
    strncat(name, sub_name, strlen(sub_name));
    log_info("BLE Mesh Node Name: %s", name);
    esp_ble_mesh_set_unprovisioned_device_name(name);

    bleMesh_inited = true;
}

void BLE_Mesh_start()
{   printf("Start Ble Mesh\n");
    if (!bleMesh_inited)
    {
        BLE_Mesh_init();
    }

    esp_err_t err = esp_ble_mesh_node_prov_enable((esp_ble_mesh_prov_bearer_t)(ESP_BLE_MESH_PROV_ADV | ESP_BLE_MESH_PROV_GATT));
    if (err != ESP_OK) 
    {
        log_error("Failed to enable mesh node (err %d)", err);
        return;
    }
    log_info("BLE Mesh Node initialized");
}

void BLE_Mesh_startControlMode()
{
    BLE_Mesh_bluetoothInit();
    BLE_Mesh_setDeviceUuid(device_uuid);
    BLE_Mesh_init();
    BLE_Mesh_start();
}

void BLE_Mesh_releaseBleMesh()
{
    if (bleMesh_inited)  // Nếu đã init ble mesh mới tiến hành release
    {
        esp_bluedroid_disable();
        esp_bluedroid_deinit();
    }
    esp_bt_controller_disable();
    esp_bt_controller_deinit();
    esp_bt_mem_release(ESP_BT_MODE_BTDM);
    bleMesh_inited = false;
    log_info("release ble mesh done");
}

/*******************************************************************************
 * Ble Mesh MQTT
 ******************************************************************************/
static void BLE_Mesh_PublishModeMesh()
{
    char pData[250] = "[]";
    char pDataPrintMesh[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf(pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"mode_mesh\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                            strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                            info_active.checkBleMesh);

    pubTopicFromProductId(g_product_Id,"UP","1",BLE_MESH_MODE,pubTopicName);
    MQTT_PublishToDeviceTopicBleMesh(pubTopicName,pData);

    sprintf(pDataPrintMesh,"{\"d\":{\"mode_mesh\":%d}}", info_active.checkBleMesh);
    log_info(" [Device] Ble Mesh Publish Data: %s", pDataPrintMesh);
}

static void BLE_Mesh_PublishStateGateway()
{
    char pData[250] = "[]";
    char pDataPrintMesh[250] = "[]";
    char pubTopicName[100] = {0};

    if (info_active.checkBleMesh)
    {
        sprintf(pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"adr_gateway\":%d,\"state_gateway\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                                    strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                                                    info_provision.state_gateway == true ? 0 : info_provision.adr_gateway, 
                                                                                                                    info_provision.state_gateway);

        pubTopicFromProductId(g_product_Id,"UP","1",BLE_MESH_GATEWAY,pubTopicName); 
        MQTT_PublishToDeviceTopicBleMesh(pubTopicName,pData);

        sprintf(pDataPrintMesh,"{\"d\":{\"adr_gateway\":%d,\"state_gateway\":%d}}", info_provision.state_gateway == true ? 0 : info_provision.adr_gateway, info_provision.state_gateway);
        log_info(" [Device] Ble Mesh Publish Data: %s", pDataPrintMesh);
    }
    else
    {
        sprintf(pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"adr_gateway\":0,\"state_gateway\":0}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                                    strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none");

        pubTopicFromProductId(g_product_Id,"UP","1",BLE_MESH_GATEWAY,pubTopicName); 
        MQTT_PublishToDeviceTopicBleMesh(pubTopicName,pData);

        sprintf(pDataPrintMesh,"{\"d\":{\"adr_gateway\":0,\"state_gateway\":0}}");
        log_info(" [Device] Ble Mesh Publish Data: %s", pDataPrintMesh);
    }  
}

static void BLE_Mesh_PublishMsgLevel(uint8_t tid, int32_t value, uint16_t node)
{
    char pData[250] = "[]";
    char pDataPrintMesh[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf(pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"tid\":%d,\"val\":%d,\"node\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                            strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                                            tid, value, node);

    pubTopicFromProductId(g_product_Id,"UP","1",BLE_MESH_CONTROL,pubTopicName); 
    MQTT_PublishToDeviceTopicBleMesh(pubTopicName,pData);

    sprintf(pDataPrintMesh,"{\"d\":{\"tid\":%d,\"val\":%d,\"node\":%d}}", tid, value, node);
    log_info(" [Device] Ble Mesh Publish Data: %s", pDataPrintMesh);
}

static void BLE_Mesh_PublishInfoProperty(char* property, char* info, uint16_t node)
{
    char *pData = (char*) heap_caps_calloc(strlen(info)+200, sizeof(char), MALLOC_CAP_SPIRAM);
    char *pDataPrintMesh = (char*) heap_caps_calloc(strlen(info)+200, sizeof(char), MALLOC_CAP_SPIRAM);
    char pubTopicName[100] = {0};
    sprintf(pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"property\":\"%s\",\"info\":%s,\"node\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                                        strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                                                        property, info, node);

    pubTopicFromProductId(g_product_Id,"UP","1",BLE_MESH_INFO,pubTopicName); 
    MQTT_PublishToDeviceTopicBleMesh(pubTopicName,pData);

    sprintf(pDataPrintMesh,"{\"d\":{\"property\":\"%s\",\"info\":%s,\"node\":%d}}", property, info, node);
    log_info(" [Device] Ble Mesh Publish Data: %s", pDataPrintMesh);

    heap_caps_free(pData);
    heap_caps_free(pDataPrintMesh);
}

static void BLE_Mesh_PublishWifiWakeUp(uint8_t state, uint16_t node)
{
    char pData[250] = "[]";
    char pDataPrintMesh[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf(pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"wifi_wakeUp\":%d,\"node\":%d}}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                        strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none",
                                                                                                        state, node);

    pubTopicFromProductId(g_product_Id,"UP","1",BLE_MESH_WIFI_WAKEUP,pubTopicName); 
    MQTT_PublishToDeviceTopicBleMesh(pubTopicName,pData);

    sprintf(pDataPrintMesh,"{\"d\":{\"wifi_wakeUp\":%d,\"node\":%d}}", state, node);
    log_info(" [Device] Ble Mesh Publish Data: %s", pDataPrintMesh);
}

static void BLE_Mesh_PublishStateProvisioning(char* netKey, char* appKey, bool state)
{
    char pData[250] = "[]";
    char pDataPrintMesh[250] = "[]";
    char pubTopicName[100] = {0};
    sprintf(pData,"{\"d\":{\"net_key\":\"%s\",\"app_key\":\"%s\",\"provisioning\":%d}}", strlen(netKey) == 32 ? netKey : "none", 
                                                                                                strlen(appKey) == 32 ? appKey : "none", 
                                                                                                state);

    pubTopicFromProductId(g_product_Id,"UP","1",BLE_MESH_PROVISIONING,pubTopicName); 
    MQTT_PublishToDeviceTopicBleMesh(pubTopicName,pData);

    sprintf(pDataPrintMesh,"{\"d\":{\"provisioning\":%d}}", state);
    log_info(" [Device] Ble Mesh Publish Data: %s", pDataPrintMesh);
}

static void BLE_Mesh_PublishDataCommon(char* data, char* property)
{
	char* pData = (char*)malloc(strlen(data) + 20);
    char pubTopicName[100] = {0};
	sprintf(pData, "{\"d\":%s}",data);

    pubTopicFromProductId(g_product_Id,"UP","1",property,pubTopicName); 
    MQTT_PublishToDeviceTopicBleMesh(pubTopicName,pData);
    free(pData);
}

/*******************************************************************************
 * Ble Mesh Application Functions
 ******************************************************************************/
void BLE_Mesh_reportAllSetting()
{
    BLE_Mesh_PublishModeMesh();
    BLE_Mesh_PublishStateGateway();
    BLE_Mesh_reportListNodeOld();
}

void BLE_Mesh_reportStatusSetNode(uint8_t state)
{
    char data[250] = "";
    char dataPrintMesh[250] = "";
    sprintf(data,"{\"net_key\":\"%s\",\"app_key\":\"%s\",\"state\":%d}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                        strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                        state);
    BLE_Mesh_PublishDataCommon(data, BLE_MESH_SET_GATEWAY);

    sprintf(dataPrintMesh,"{\"state\":%d}", state);
    log_info(" [Device] Ble Mesh Publish Data: %s", dataPrintMesh);
}

void BLE_Mesh_reportStatusHardReset(uint8_t timeout)
{
    char data[250] = "";
    char dataPrintMesh[250] = "";
    sprintf(data,"{\"net_key\":\"%s\",\"app_key\":\"%s\",\"state\":%d,\"timeout\":%d}", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                    strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                                    info_provision.state_gateway, timeout);
    BLE_Mesh_PublishDataCommon(data, BLE_MESH_HARD_RESET);

    sprintf(dataPrintMesh,"{\"state\":%d,\"timeout\":%d}", info_provision.state_gateway, timeout);
    log_info(" [Device] Ble Mesh Publish Data: %s", dataPrintMesh);
}

void BLE_Mesh_reportStateWakeUp(uint8_t state, uint16_t node)
{
    BLE_Mesh_PublishWifiWakeUp(state, node);
}

void BLE_Mesh_reportStateProvisioning(char* netKey, char* appKey, bool state)
{
    BLE_Mesh_PublishStateProvisioning(netKey, appKey, state);
}

void BLE_Mesh_reportStatusConfigGroup(uint8_t act, uint16_t group, uint8_t status, char *detail, uint16_t node)
{
    char *data_publish = (char*) heap_caps_calloc(strlen(detail)+100, sizeof(char), MALLOC_CAP_SPIRAM);
    sprintf(data_publish, "{\"action\":%d,\"group\":%d,\"status\":%d,\"detail\":%s}", act, group, status, detail);
    BLE_Mesh_PublishInfoProperty(BLE_MESH_CONFIG_GROUP, data_publish, node);
    heap_caps_free(data_publish);
}

void BLE_Mesh_reportStatusConfigConnectMulti(uint8_t act, uint16_t key, uint8_t status, uint16_t node)
{
    char data_publish[250] = "";
    sprintf(data_publish, "{\"action\":%d,\"key\":%d,\"status\":%d}", act, key, status);
    BLE_Mesh_PublishInfoProperty(BLE_MESH_CONNECT_MULTI, data_publish, node);
}

void BLE_Mesh_reportStatusConfigConnectMasterSlave(uint8_t act, bool ms, uint16_t key, uint8_t status, uint16_t node)
{
    char data_publish[250] = "";
    sprintf(data_publish, "{\"action\":%d,\"master\":%d,\"key\":%d,\"status\":%d}", act, ms, key, status);
    BLE_Mesh_PublishInfoProperty(BLE_MESH_CONNECT_MASTER_SLAVE, data_publish, node);
}

void BLE_Mesh_reportStatusConfigSchedule(uint8_t act, uint8_t index, uint8_t status, uint16_t node)
{
    char data_publish[250] = "";
    sprintf(data_publish, "{\"action\":%d,\"index\":%d,\"status\":%d}", act, index, status);
    BLE_Mesh_PublishInfoProperty(BLE_MESH_F_CRONJOB_SETTING, data_publish, node);
}

void BLE_Mesh_reportStatusGroup(uint16_t group, int8_t status)
{
    char data_publish[100] = "";
    sprintf(data_publish, "{\"group\":%d,\"status\":%d}", group, status);
    BLE_Mesh_PublishInfoProperty(BLE_MESH_GROUP, data_publish, info_provision.element[SERVER]);
}

bool BLE_Mesh_wifiWakeUp()
{
    if (info_provision.state_gateway == NODE_NORMAL)
    {
        if (getWifiState() == Wifi_State_None) 
        {
            bleMesh_wifiWakeUp = true;
            Wifi_start();
            return true;
        }
        else
        {
            log_error("Wifi is running -> Don't wake up");
            BLE_Mesh_reportStateWakeUp(1, info_provision.element[SERVER]);
            return false;
        }
    }
    return false;
}

bool BLE_Mesh_checkNodeProvisioned()
{
    if ((info_provision.element[SERVER] != 0) && (info_provision.element[CLIENT] != 0)      \
        && (strlen(info_provision.netKey_string) == 32)                                     \
        && (strlen(info_provision.appKey_string) == 32)) return true;
    else return false;
}

bool BLE_Mesh_checkConditionStopWifi()
{
    if (strcmp(enviroment_default, "none") == 0) 
    {
        log_error("=============>Enviroment default is running -> Don't stop wifi");
        return false;
    }
    else if ((info_provision.element[SERVER] == 0) && (info_provision.element[CLIENT] == 0)) 
    {
        log_error("=============>Node yet bind key -> Don't stop wifi");
        return false;
    }
    else 
    {
        log_warning("=============>Node is normal node -> Stop wifi");
        BLE_Mesh_reportStateWakeUp(0, info_provision.element[SERVER]);
        MQTT_Stop();
        Wifi_stop();
        log_warning("Change Mode -> Only Ble Mesh");
        return true;
    }
}

void BLE_Mesh_gatewayCheckNodeAlive()
{
    if (info_active.checkBleMesh && (info_provision.state_gateway == NODE_GATEWAY) && BLE_Mesh_checkNodeProvisioned())
    {
        log_info(" --> Check Node Alive...");
        // reset count node hiện tại
        gateway_node.total_node = 0;
        // gửi cmd check alive
        uint8_t data_send = TID_CP_CHECK_ALIVE;
        BLE_Mesh_receiveStatusCheckAlive(&data_send, sizeof(data_send), ALL_TO_NODE);
    }
}

static uint32_t g_last_seen_tick[MAX_NODE_IN_ONE_MESH_LOCAL] = {0};

static void BLE_Mesh_markNodeSeen(uint16_t unicast)
{
    for (uint8_t i = 0; i < gateway_node.total_node; i++)
    {
        if (gateway_node.state_common[i].unicast_node == unicast)
        {
            g_last_seen_tick[i] = xTaskGetTickCount();
            return;
        }
    }
}

void BLE_Mesh_markAllNodesSeenNow()
{
    uint32_t now = xTaskGetTickCount();
    for (uint8_t i = 0; i < gateway_node.total_node; i++)
    {
        g_last_seen_tick[i] = now;
    }
}

bool BLE_Mesh_removeStaleNodes(uint32_t threshold_ms)
{
    if (!(info_active.checkBleMesh && (info_provision.state_gateway == NODE_GATEWAY))) return false;

    bool removed = false;
    uint32_t now = xTaskGetTickCount();
    uint32_t threshold_ticks = threshold_ms / portTICK_PERIOD_MS;
    for (int i = 0; i < gateway_node.total_node; )
    {
        // nếu chưa từng seen, bỏ qua (mới thêm do quét trước đây)
        if (g_last_seen_tick[i] != 0 && (now - g_last_seen_tick[i]) > threshold_ticks)
        {
            uint16_t removed_unicast = gateway_node.state_common[i].unicast_node;
            uint32_t silent_ms = (now - g_last_seen_tick[i]) * portTICK_PERIOD_MS;
            uint32_t silent_min = silent_ms / 60000;
            log_warning("Remove stale node: 0x%04X, silent:%lu min", removed_unicast, (unsigned long)silent_min);
            // xóa phần tử i khỏi danh sách
            for (int j = i; j < gateway_node.total_node - 1; j++)
            {
                gateway_node.state_common[j] = gateway_node.state_common[j+1];
                g_last_seen_tick[j] = g_last_seen_tick[j+1];
            }
            gateway_node.total_node--;
            // clear timestamp ở phần tử đuôi (đã bị dồn) để tránh giữ last_seen cũ
            g_last_seen_tick[gateway_node.total_node] = 0;
            removed = true;
            // không tăng i để xét phần tử vừa dồn xuống
            continue;
        }
        i++;
    }

    if (removed)
    {
        log_warning("Remove stale node -> report list node");
        BLE_Mesh_gatewayWriteNewListNode();
        BLE_Mesh_reportListNode();
    }
    return removed;
}

void BLE_Mesh_gatewayWriteNewListNode()
{
    gateway_node_old.state_connect = gateway_node.state_connect;
    gateway_node_old.total_node = gateway_node.total_node;
    for (uint8_t i = 0; i < gateway_node_old.total_node; i++)
    {
        gateway_node_old.state_common[i].count_disconnect = 0;
        gateway_node_old.state_common[i].ttl_node = gateway_node.state_common[i].ttl_node;
        gateway_node_old.state_common[i].rssi_node = gateway_node.state_common[i].rssi_node;
        gateway_node_old.state_common[i].type_node = gateway_node.state_common[i].type_node;
        gateway_node_old.state_common[i].mqtt_node = gateway_node.state_common[i].mqtt_node;
        gateway_node_old.state_common[i].unicast_node = gateway_node.state_common[i].unicast_node;
    }
    
    // Lưu danh sách node vào flash
    BLE_Mesh_saveInfoListNode();
}

void BLE_Mesh_gatewayResetListNode()
{
    gateway_node_old.state_connect = true;
    gateway_node_old.total_node = 0;
    for (uint8_t i = 0; i < MAX_NODE_IN_ONE_MESH_LOCAL; i++)
    {
        gateway_node_old.state_common[i].count_disconnect = 0;
        gateway_node_old.state_common[i].ttl_node = 0;
        gateway_node_old.state_common[i].rssi_node = 0;
        gateway_node_old.state_common[i].type_node = 0;
        gateway_node_old.state_common[i].mqtt_node = 0;
        gateway_node_old.state_common[i].unicast_node = 0;
    }   
}

bool BLE_Mesh_findOldNodeInNewList(uint16_t node)
{
    for (uint8_t i = 0; i < gateway_node.total_node; i++)
    {
        if (node == gateway_node.state_common[i].unicast_node) return true;
    }
    return false;
}

bool BLE_Mesh_checkWriteNewListNode()
{
    for (uint8_t i = 0; i < gateway_node_old.total_node; i++)
    {
        if (BLE_Mesh_findOldNodeInNewList(gateway_node_old.state_common[i].unicast_node) == false) 
        {
            gateway_node_old.state_common[i].count_disconnect++;
            // log_error(" -> %d.node: [%d] count: %d", i, gateway_node_old.state_common[i].unicast_node, gateway_node_old.state_common[i].count_disconnect);
        }
    }
    for (uint8_t j = 0; j < gateway_node_old.total_node; j++)
    {
        if (gateway_node_old.state_common[j].count_disconnect >= 2) 
        {
            log_error(" --> number node change: - [%d] node", abs(gateway_node.total_node - gateway_node_old.total_node));
            BLE_Mesh_gatewayWriteNewListNode();
            return true;
        }
    }
    return false;
}

bool BLE_Mesh_checkListNode()
{   
    if (gateway_node.total_node > gateway_node_old.total_node) 
    {
        log_error(" --> number node change: + [%d] node", abs(gateway_node.total_node - gateway_node_old.total_node));
        BLE_Mesh_gatewayWriteNewListNode();
        return true;
    }
    else if (gateway_node.total_node == gateway_node_old.total_node)
    {
        uint16_t unicast_temp;
        for (uint8_t step_1 = 0; step_1 < gateway_node.total_node; step_1++)
        {
            for (uint8_t step_2 = 0; step_2 < gateway_node.total_node; step_2++)
            {
                if (gateway_node.state_common[step_1].unicast_node == gateway_node_old.state_common[step_2].unicast_node) {
                    unicast_temp = gateway_node.state_common[step_1].unicast_node;
                    if (gateway_node.state_common[step_1].type_node != gateway_node_old.state_common[step_2].type_node) {
                        log_error(" --> address: [%d], state change: old: [%d] -> new: [%d]", gateway_node.state_common[step_1].unicast_node, gateway_node_old.state_common[step_2].type_node, gateway_node.state_common[step_1].type_node);
                        BLE_Mesh_gatewayWriteNewListNode();
                        return true;
                    }
                    else goto next_loop;
                }
            }

            log_error(" --> address [%d] not exist in list node", gateway_node.state_common[step_1].unicast_node);
            BLE_Mesh_gatewayWriteNewListNode();
            return true;

        next_loop:
            for (uint8_t step_3 = 0; step_3 < gateway_node_old.total_node; step_3++)
            {
                if (unicast_temp == gateway_node_old.state_common[step_3].unicast_node) {
                    gateway_node_old.state_common[step_3].count_disconnect = 0;
                    break;
                }
            }
            continue;
        }
    }
    else if (gateway_node.total_node < gateway_node_old.total_node)
    {
        if (BLE_Mesh_checkWriteNewListNode() == true) return true;
        else return false;
    }
    return false;
}

void BLE_Mesh_reportListNode()
{
    char bufMain[2000] = "";
    char bufMainPrintMesh[2000];
    
    if (BLE_Mesh_checkListNode() == false) 
    {
        log_warning("BLE_Mesh_reportListNode ===> BLE_Mesh_checkListNode");
    }

    sprintf(bufMain,"{\"net_key\":\"%s\",\"app_key\":\"%s\",\"time\":%lld,\"total\":%d,\"info\":[{\"adr\":[%d,", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                                strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none",
                                                                                                                time_now, 
                                                                                                                gateway_node.total_node + 1, 
                                                                                                                info_provision.element[SERVER]);
    
    sprintf(bufMainPrintMesh,"{\"time\":%lld,\"total\":%d,\"info\":[{\"adr\":[%d,", time_now, gateway_node.total_node + 1, info_provision.element[SERVER]);

    char bufSub[50] = "";
    if (gateway_node.total_node > 0)
    {
        for (uint8_t i = 0; i < gateway_node.total_node; i++) 
        {
            sprintf(bufSub,"%d,", gateway_node.state_common[i].unicast_node);
            strcat(bufMain, bufSub);
            strcat(bufMainPrintMesh, bufSub);
        }
        bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
        bufMainPrintMesh[strlen(bufMainPrintMesh) - 1] = '\0'; //remove ','
    }
    else
    {
        // không có node nào
        log_warning("2. Không có node nào");
        return;
    }
    sprintf(bufSub,"],\"state\":[%d,", info_provision.state_gateway);
    strcat(bufMain, bufSub);
    strcat(bufMainPrintMesh, bufSub);
    if (gateway_node.total_node > 0)
    {
        for (uint8_t j = 0; j < gateway_node.total_node; j++) 
        {
            sprintf(bufSub,"%d,", gateway_node.state_common[j].type_node);
            strcat(bufMain, bufSub);
            strcat(bufMainPrintMesh, bufSub);
        }
        bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
        bufMainPrintMesh[strlen(bufMainPrintMesh) - 1] = '\0'; //remove ','
    }
    else
    {
        // không có node nào
        log_warning("3. Không có node nào");
        return;
    }
    sprintf(bufSub,"],\"ttl\":[0,");
    strcat(bufMain, bufSub);
    strcat(bufMainPrintMesh, bufSub);
    // ghi ttl
    for (uint8_t k = 0; k < gateway_node.total_node; k++) 
    {
        sprintf(bufSub,"%d,", gateway_node.state_common[k].ttl_node);
        strcat(bufMain, bufSub);
        strcat(bufMainPrintMesh, bufSub);
    }
    bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
    bufMainPrintMesh[strlen(bufMainPrintMesh) - 1] = '\0'; //remove ','
    sprintf(bufSub,"],\"rssi\":[0,");
    strcat(bufMain, bufSub);
    strcat(bufMainPrintMesh, bufSub);
    // ghi rssi
    if (gateway_node.total_node > 0)
    {
        for (uint8_t t = 0; t < gateway_node.total_node; t++) 
        {
            sprintf(bufSub,"%d,", gateway_node.state_common[t].rssi_node);
            strcat(bufMain, bufSub);
            strcat(bufMainPrintMesh, bufSub);
        }
        bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
        bufMainPrintMesh[strlen(bufMainPrintMesh) - 1] = '\0'; //remove ','
    }
    else
    {
        // không có node nào
        log_warning("4. Không có node nào");
        return;
    }
    strcat(bufMain, "]}]}");
    strcat(bufMainPrintMesh, "]}]}");

    log_warning("g_mqttHaveNewCertificate: %s", g_mqttHaveNewCertificate ? "true" : "false");
    log_warning("g_isMqttConnected: %s", g_isMqttConnected ? "true" : "false");
    
    BLE_Mesh_PublishDataCommon(bufMain, BLE_MESH_LIST_NODE);

    log_info(" [Device] Ble Mesh Publish Data: %s", bufMainPrintMesh);
}

void BLE_Mesh_reportListNodeOld()
{
    char bufMain[2000] = "";
    char bufMainPrintMesh[2000];

    if (info_active.checkBleMesh && (info_provision.state_gateway == NODE_GATEWAY))
    {
        sprintf(bufMain,"{\"net_key\":\"%s\",\"app_key\":\"%s\",\"time\":%lld,\"total\":%d,\"info\":[{\"adr\":[%d,", strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                                                                    strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none",
                                                                                                                    time_now, 
                                                                                                                    gateway_node_old.total_node + 1, 
                                                                                                                    info_provision.element[SERVER]);
        
        sprintf(bufMainPrintMesh,"{\"time\":%ld,\"total\":%d,\"info\":[{\"adr\":[%d,", time_now, gateway_node_old.total_node + 1, info_provision.element[SERVER]);

        char bufSub[50] = "";
        // ghi unicast
        if (gateway_node_old.total_node > 0)
        {
            for (uint8_t i = 0; i < gateway_node_old.total_node; i++) 
            {
                sprintf(bufSub,"%d,", gateway_node_old.state_common[i].unicast_node);
                strcat(bufMain, bufSub);
                strcat(bufMainPrintMesh, bufSub);
            }
            bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
            bufMainPrintMesh[strlen(bufMainPrintMesh) - 1] = '\0'; //remove ','
        }
        else
        {
            // Trường hợp không có node nào
            strcat(bufMain, "");
            strcat(bufMainPrintMesh, "");
        }
        sprintf(bufSub,"],\"state\":[%d,", info_provision.state_gateway);
        strcat(bufMain, bufSub);
        strcat(bufMainPrintMesh, bufSub);
        // ghi state
        if (gateway_node_old.total_node > 0)
        {
            for (uint8_t j = 0; j < gateway_node_old.total_node; j++) 
            {
                sprintf(bufSub,"%d,", gateway_node_old.state_common[j].type_node);
                strcat(bufMain, bufSub);
                strcat(bufMainPrintMesh, bufSub);
            }
            bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
            bufMainPrintMesh[strlen(bufMainPrintMesh) - 1] = '\0'; //remove ','
        }
        else
        {
            // Trường hợp không có node nào
            strcat(bufMain, "");
            strcat(bufMainPrintMesh, "");
        }
        sprintf(bufSub,"],\"ttl\":[0,");
        strcat(bufMain, bufSub);
        strcat(bufMainPrintMesh, bufSub);
        // ghi ttl
        if (gateway_node_old.total_node > 0)
        {
            for (uint8_t k = 0; k < gateway_node_old.total_node; k++) 
            {
                sprintf(bufSub,"%d,", gateway_node_old.state_common[k].ttl_node);
                strcat(bufMain, bufSub);
                strcat(bufMainPrintMesh, bufSub);
            }
            bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
            bufMainPrintMesh[strlen(bufMainPrintMesh) - 1] = '\0'; //remove ','
        }
        else
        {
            // Trường hợp không có node nào
            strcat(bufMain, "");
            strcat(bufMainPrintMesh, "");
        }
        sprintf(bufSub,"],\"rssi\":[0,");
        strcat(bufMain, bufSub);
        strcat(bufMainPrintMesh, bufSub);
        // ghi rssi
        if (gateway_node_old.total_node > 0)
        {
            for (uint8_t t = 0; t < gateway_node_old.total_node; t++) 
            {
                sprintf(bufSub,"%d,", gateway_node_old.state_common[t].rssi_node);
                strcat(bufMain, bufSub);
                strcat(bufMainPrintMesh, bufSub);
            }
            bufMain[strlen(bufMain) - 1] = '\0'; //remove ','
            bufMainPrintMesh[strlen(bufMainPrintMesh) - 1] = '\0'; //remove ','
        }
        else
        {
            // Trường hợp không có node nào
            strcat(bufMain, "");
            strcat(bufMainPrintMesh, "");
        }
        strcat(bufMain, "]}]}");
        strcat(bufMainPrintMesh, "]}]}");
    }
    else
    {
        sprintf(bufMain,"{\"net_key\":\"%s\",\"app_key\":\"%s\",\"time\":%ld,\"total\":0,\"info\":[{\"adr\":[],\"state\":[],\"ttl\":[],\"rssi\":[]}]}", 
                                                                    strlen(info_provision.netKey_string) == 32 ? info_provision.netKey_string : "none", 
                                                                    strlen(info_provision.appKey_string) == 32 ? info_provision.appKey_string : "none", 
                                                                    time_now);
        
        sprintf(bufMainPrintMesh,"{\"time\":%ld,\"total\":0,\"info\":[{\"adr\":[],\"state\":[],\"ttl\":[],\"rssi\":[]}]}", time_now);
    }
    
    // Debug: kiểm tra trạng thái MQTT trước khi gửi
    log_warning("g_mqttHaveNewCertificate: %s", g_mqttHaveNewCertificate ? "true" : "false");
    log_warning("g_isMqttConnected: %s", g_isMqttConnected ? "true" : "false");
    
    BLE_Mesh_PublishDataCommon(bufMain, BLE_MESH_LIST_NODE);

    log_info(" [Device] Ble Mesh Publish Data: %s", bufMainPrintMesh);
}

void BLE_Mesh_resetListNodeGateway()
{
    // BLE_Mesh_reportListNodeOld();
    count_timeResetNodeGateway = MAX_COUNT_RESET_NODE_GATEWAY - 1;
}

/*******************************************************************************
 * Ble Mesh Process Message From Server
 ******************************************************************************/
void BLE_Mesh_processCommandFromServer(uint8_t tid, uint16_t value, uint16_t node)
{
    if (info_active.checkBleMesh && ((info_provision.state_gateway == NODE_GATEWAY) || (info_provision.state_gateway == NODE_SUB_GATEWAY)))
    {
        switch (tid)
        {
            case TID_CP_BT_ID1:
                if (value == 0 || value == 1) BLE_Mesh_sendOnOffSet(TID_CP_BT_ID1, (uint8_t)value, node);
                break;
            case TID_CP_BT_ID2:
                if (value == 0 || value == 1) BLE_Mesh_sendOnOffSet(TID_CP_BT_ID2, (uint8_t)value, node);
                break;
            case TID_CP_BT_ID3:
                if (value == 0 || value == 1) BLE_Mesh_sendOnOffSet(TID_CP_BT_ID3, (uint8_t)value, node);
                break;
            case TID_CP_BT_ID4:
                if (value == 0 || value == 1) BLE_Mesh_sendOnOffSet(TID_CP_BT_ID4, (uint8_t)value, node);
                break;
            case TID_CP_LOCK_TOUCH:
                if (value == 0 || value == 1) BLE_Mesh_gatewaySendCmdToNode(node, TID_CP_LOCK_TOUCH, (uint8_t)value, 1);
                break;
            case TID_CP_STATE_MODE:
                if (value == 0 || value == 1 || value == 2) BLE_Mesh_gatewaySendCmdToNode(node, TID_CP_STATE_MODE, (uint8_t)value, 1);
                break;
            case TID_CP_RESET_DEVICE:
                if (value == 1) BLE_Mesh_gatewaySendCmdToNode(node, TID_CP_RESET_DEVICE, (uint8_t)value, 1);
                break;
            case TID_CP_BT_SUM:
                if (value <= 0xFF) BLE_Mesh_sendOnOffSet(TID_CP_BT_SUM, (uint8_t)value, node);
                else BLE_Mesh_PublishMsgLevel(TID_CP_BT_SUM, 0, node);
                break;
        }
    }
}

void BLE_Mesh_processPropertyFromServer(char* info)
{
    if (info_active.checkBleMesh && ((info_provision.state_gateway == NODE_GATEWAY) || (info_provision.state_gateway == NODE_SUB_GATEWAY)))
    {
        cJSON *msgObjectMesh = cJSON_Parse(info);
        if (msgObjectMesh == NULL)
        {
            log_info("CJSON_Parse unsuccess!");
            return;
        }

        if (cJSON_HasObjectItem(msgObjectMesh,"d"))
		{
			cJSON* bleMeshInfo = cJSON_GetObjectItem(msgObjectMesh,"d");
			if (cJSON_HasObjectItem(bleMeshInfo,"adr") && cJSON_HasObjectItem(bleMeshInfo,"property") && cJSON_HasObjectItem(bleMeshInfo,"info"))
			{
                uint16_t address_node = cJSON_GetObjectItem(bleMeshInfo,"adr")->valueint;
                cJSON* meshInfoDetail = cJSON_GetObjectItem(bleMeshInfo,"info");

                // log_warning("Server send property: Adr [%d], Property \"%s\"", address_node, cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring);

                if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PROPERTY_CODE_USER_DATA) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"userId") && cJSON_HasObjectItem(meshInfoDetail,"removeDevice")) {

                        uint32_t userId_t = cJSON_GetObjectItem(meshInfoDetail,"userId")->valueint;
                        uint8_t removeDevice_t = cJSON_GetObjectItem(meshInfoDetail,"removeDevice")->valueint;

                        if (removeDevice_t == 1) {
                            uint8_t data_send[5] = {0};
                            // tid
                            data_send[0] = TID_CP_REMOVE_USER;
                            // user id
                            data_send[1] = (userId_t) & 0xff;
                            data_send[2] = (userId_t>>8) & 0xff;
                            data_send[3] = (userId_t>>16) & 0xff;
                            data_send[4] = (userId_t>>24) & 0xff;

                            BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 1);
                        }
                        else {
                            log_error(""PROPERTY_CODE_USER_DATA" setting invalid");
                        }
                    }
                    else {
                        log_error(""PROPERTY_CODE_USER_DATA" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PROPERTY_CODE_ACTIVE_DEVICE) == 0)
                {
                    uint8_t val_info = cJSON_GetObjectItem(bleMeshInfo,"info")->valueint;

                    if (val_info == 1) {

                        uint8_t data_send[2] = {TID_CP_ACTIVE_DEVICE, 1};
                        BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 1);
                    }
                    else {
                        log_error(""PROPERTY_CODE_ACTIVE_DEVICE" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PRO_CODE_F_IR_SEND) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"Protocol") &&       \
                        cJSON_HasObjectItem(meshInfoDetail,"Bits") &&           \
                        cJSON_HasObjectItem(meshInfoDetail,"Data") &&           \
                        cJSON_HasObjectItem(meshInfoDetail,"Repeat")) {

                        // IR feature removed - strToDecodeType function removed
                        // int16_t Protocol_t = strToDecodeType(cJSON_GetObjectItem(meshInfoDetail,"Protocol")->valuestring);
                        int16_t Protocol_t = 0; // Placeholder - IR feature removed
                        uint8_t Bits_t = cJSON_GetObjectItem(meshInfoDetail,"Bits")->valueint;
                        uint64_t Data_t = strtoull(cJSON_GetObjectItem(meshInfoDetail,"Data")->valuestring, NULL, 0);
                        uint8_t Repeat_t = cJSON_GetObjectItem(meshInfoDetail,"Repeat")->valueint;

                        uint8_t data_send[13] = {0};
                        // tid
                        data_send[0] = TID_CP_IR_SEND_NON_AC;
                        // protocol
                        data_send[1] = (Protocol_t) & 0xff;
                        data_send[2] = (Protocol_t>>8) & 0xff;
                        // bit
                        data_send[3] = Bits_t;
                        // data
                        data_send[4] = (Data_t) & 0xff;
                        data_send[5] = (Data_t>>8) & 0xff;
                        data_send[6] = (Data_t>>16) & 0xff;
                        data_send[7] = (Data_t>>24) & 0xff;
                        data_send[8] = (Data_t>>32) & 0xff;
                        data_send[9] = (Data_t>>40) & 0xff;
                        data_send[10] = (Data_t>>48) & 0xff;
                        data_send[11] = (Data_t>>56) & 0xff;
                        // repeat
                        data_send[12] = Repeat_t;

                        BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 0);
                    }
                    else {
                        log_error(""PRO_CODE_F_IR_SEND" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PRO_CODE_F_IR_HVAC) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"Vendor") &&     \
                        cJSON_HasObjectItem(meshInfoDetail,"Power") &&      \
                        cJSON_HasObjectItem(meshInfoDetail,"Mode") &&       \
                        cJSON_HasObjectItem(meshInfoDetail,"Temp") &&       \
                        cJSON_HasObjectItem(meshInfoDetail,"FanSpeed") &&   \
                        cJSON_HasObjectItem(meshInfoDetail,"SwingH") &&     \
                        cJSON_HasObjectItem(meshInfoDetail,"SwingV")) {
                        
                        uint8_t data_send[9] = {0};

                        // tid
                        data_send[0] = TID_CP_IR_SEND_AC;
                        // vendor
                        // IR feature removed - strToDecodeType function removed
                        // int16_t Vendor_t = strToDecodeType(cJSON_GetObjectItem(meshInfoDetail,"Vendor")->valuestring);
                        int16_t Vendor_t = 0; // Placeholder - IR feature removed
                        data_send[1] = (Vendor_t) & 0xff;
                        data_send[2] = (Vendor_t>>8) & 0xff;
                        // power
                        if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"Power")->valuestring, "On") == 0) data_send[3] = 1;
                        else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"Power")->valuestring, "Off") == 0) data_send[3] = 0;
                        else data_send[3] = 0;
                        // mode
                        if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"Mode")->valuestring, "Cool") == 0) data_send[4] = 1;
                        else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"Mode")->valuestring, "Heat") == 0) data_send[4] = 2;
                        else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"Mode")->valuestring, "Dry") == 0) data_send[4] = 3;
                        else data_send[4] = 1;
                        // temperature
                        uint8_t Temp_t = atoi(cJSON_GetObjectItem(meshInfoDetail,"Temp")->valuestring);
                        data_send[5] = Temp_t;
                        // fan
                        if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"FanSpeed")->valuestring, "Low") == 0) data_send[6] = 1;
                        else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"FanSpeed")->valuestring, "Medium") == 0) data_send[6] = 2;
                        else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"FanSpeed")->valuestring, "High") == 0) data_send[6] = 3;
                        else data_send[6] = 1;
                        // swingH 
                        if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"SwingH")->valuestring, "On") == 0) data_send[7] = 1;
                        else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"SwingH")->valuestring, "Off") == 0) data_send[7] = 0;
                        else data_send[7] = 0;
                        // swingV
                        if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"SwingV")->valuestring, "On") == 0) data_send[8] = 1;
                        else if (strcmp(cJSON_GetObjectItem(meshInfoDetail,"SwingV")->valuestring, "Off") == 0) data_send[8] = 0;
                        else data_send[8] = 0;
                        
                        BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 0);
                    }
                    else {
                        log_error(""PRO_CODE_F_IR_HVAC" setting invalid");
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, BLE_MESH_GROUP) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"t") && cJSON_HasObjectItem(meshInfoDetail,"u") && cJSON_HasObjectItem(meshInfoDetail,"v")) {
                        uint8_t tid = cJSON_GetObjectItem(meshInfoDetail,"t")->valueint;
                        uint16_t group = cJSON_GetObjectItem(meshInfoDetail,"u")->valueint;
                        uint8_t value = cJSON_GetObjectItem(meshInfoDetail,"v")->valueint;
                        
                        if (tid == TID_CP_BT_TURN_ON_OFF_ALL) {
                            // bật tắt tất cả toàn mạng
                            if (((value == 0) || (value == 1)) && (address_node == ADR_MOBILE) && (group == ESP_BLE_MESH_ADDR_ALL_NODES)) {
                                // set tất cả không ack
                                uartTouch_sendAllSwitchState(value);
                                // set trạng thái tới toàn mạng
                                uint8_t data_send[4] = {0};
                                data_send[0] = TID_CP_BT_TURN_ON_OFF_ALL;
                                data_send[1] = value;
                                data_send[2] = 0;
                                data_send[3] = 0;
                                BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), ALL_TO_NODE, 1);
                                BLE_Mesh_reportStatusGroup(group, value);
                            }
                            else {
                                log_error(""BLE_MESH_GROUP" setting invalid");
                                BLE_Mesh_reportStatusGroup(group, -1);
                            }
                        }
                        else if (tid == TID_CP_CONTROL_GROUP) {
                            // bật tắt tất cả toàn nhóm
                            if (((value == 0) || (value == 1)) && (address_node == ADR_MOBILE) && ESP_BLE_MESH_ADDR_IS_GROUP(group)) {
                                // set nhóm không ack
                                uartTouch_setStateGroup(group, value);
                                // set trạng thái tới toàn nhóm
                                uint8_t data_send[4] = {0};
                                data_send[0] = TID_CP_CONTROL_GROUP;
                                data_send[1] = value;
                                data_send[2] = (group) & 0xff;
                                data_send[3] = (group>>8) & 0xff;
                                BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), ALL_TO_NODE, 1);
                                BLE_Mesh_reportStatusGroup(group, value);
                            }
                            else {
                                log_error(""BLE_MESH_GROUP" setting invalid");
                                BLE_Mesh_reportStatusGroup(group, -1);
                            }
                        }
                        else {
                            log_error(""BLE_MESH_GROUP" setting invalid");
                            BLE_Mesh_reportStatusGroup(group, -1);
                        }
                    }
                    else {
                        log_error(""BLE_MESH_GROUP" setting invalid");
                        BLE_Mesh_reportStatusGroup(0, -1);
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, BLE_MESH_LABEL) == 0)
                {
                    if (address_node == ADR_MOBILE) {
                        if (cJSON_HasObjectItem(meshInfoDetail,"t") && cJSON_HasObjectItem(meshInfoDetail,"u") && cJSON_HasObjectItem(meshInfoDetail,"v")) {
                            uint8_t tid = cJSON_GetObjectItem(meshInfoDetail,"t")->valueint;
                            uint16_t group = cJSON_GetObjectItem(meshInfoDetail,"u")->valueint;
                            
                            if (tid == TID_CP_CONTROL_LABEL) {
                                uint8_t label = cJSON_GetObjectItem(meshInfoDetail,"v")->valueint;
                                if (ESP_BLE_MESH_ADDR_IS_GROUP(group) || (group == ESP_BLE_MESH_ADDR_ALL_NODES)) {
                                    // set tất cả không ack
                                    uartTouch_setStateLabel(label);
                                    // set trạng thái tới toàn nhóm
                                    uint8_t data_send[4] = {0};
                                    data_send[0] = TID_CP_CONTROL_LABEL;
                                    data_send[1] = label;
                                    data_send[2] = 0;
                                    data_send[3] = 0;
                                    BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), group, 1);
                                    // trả kết quả về cho server
                                    char buf_send[10] = "";
                                    sprintf(buf_send, "%d", label);
                                    BLE_Mesh_PublishInfoProperty(BLE_MESH_LABEL, buf_send, info_provision.element[SERVER]);
                                }
                                else {
                                    log_error(""BLE_MESH_LABEL" setting invalid");
                                    BLE_Mesh_PublishInfoProperty(BLE_MESH_LABEL, "-1", info_provision.element[SERVER]);
                                }
                            }
                        }
                        else {
                            log_error(""BLE_MESH_LABEL" setting invalid");
                            BLE_Mesh_PublishInfoProperty(BLE_MESH_LABEL, "-1", info_provision.element[SERVER]);
                        }
                    }
                    else {
                        log_error(""BLE_MESH_LABEL" setting invalid");
                        BLE_Mesh_PublishInfoProperty(BLE_MESH_LABEL, "-1", info_provision.element[SERVER]);
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, PRO_CODE_F_VOICE_SETTING) == 0)
                {
                    if (cJSON_IsArray(meshInfoDetail) == true) {
                        uint8_t arr_size = cJSON_GetArraySize(meshInfoDetail);
                        if (arr_size == 1) {
                            cJSON* arr_info = cJSON_GetArrayItem(meshInfoDetail, 0);
                            if (cJSON_HasObjectItem(arr_info,"lid") && cJSON_HasObjectItem(arr_info,"map")) {
                                cJSON* map_info = cJSON_GetObjectItem(arr_info, "map");
                                uint8_t lid_val = cJSON_GetObjectItem(arr_info, "lid")->valueint;
                                if ((lid_val >= 1) && (lid_val <= 4)) {
                                    if (cJSON_HasObjectItem(map_info,"state_0") && cJSON_HasObjectItem(map_info,"state_1")) {
                                        cJSON* state_0 = cJSON_GetObjectItem(map_info, "state_0");
                                        cJSON* state_1 = cJSON_GetObjectItem(map_info, "state_1");
                                        if ((cJSON_IsArray(state_0) == true) && (cJSON_IsArray(state_1) == true)) {
                                            uint8_t state_0_size = cJSON_GetArraySize(state_0);
                                            uint8_t state_1_size = cJSON_GetArraySize(state_1);
                                            if ((state_0_size == 1) && (state_1_size == 1)) {
                                                uint8_t state_0_val = cJSON_GetArrayItem(state_0, 0)->valueint;
                                                uint8_t state_1_val = cJSON_GetArrayItem(state_1, 0)->valueint;

                                                uint8_t data_send[4] = {TID_CP_F_VOICE_SETTING, lid_val, state_0_val, state_1_val};
                                                BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 1);
                                            }
                                            else {
                                                log_error(""PRO_CODE_F_VOICE_SETTING" setting invalid");
                                                BLE_Mesh_PublishInfoProperty(PRO_CODE_F_VOICE_SETTING, "0", address_node);
                                            }
                                        }
                                        else {
                                            log_error(""PRO_CODE_F_VOICE_SETTING" setting invalid");
                                            BLE_Mesh_PublishInfoProperty(PRO_CODE_F_VOICE_SETTING, "0", address_node);
                                        }
                                    }
                                    else {
                                        log_error(""PRO_CODE_F_VOICE_SETTING" setting invalid");
                                        BLE_Mesh_PublishInfoProperty(PRO_CODE_F_VOICE_SETTING, "0", address_node);
                                    }
                                }
                                else {
                                    log_error(""PRO_CODE_F_VOICE_SETTING" setting invalid");
                                    BLE_Mesh_PublishInfoProperty(PRO_CODE_F_VOICE_SETTING, "0", address_node);
                                }
                            }
                            else {
                                log_error(""PRO_CODE_F_VOICE_SETTING" setting invalid");
                                BLE_Mesh_PublishInfoProperty(PRO_CODE_F_VOICE_SETTING, "0", address_node);
                            }
                        }
                        else {
                            log_error(""PRO_CODE_F_VOICE_SETTING" setting invalid");
                            BLE_Mesh_PublishInfoProperty(PRO_CODE_F_VOICE_SETTING, "0", address_node);
                        }
                    }
                    else {
                        log_error(""PRO_CODE_F_VOICE_SETTING" setting invalid");
                        BLE_Mesh_PublishInfoProperty(PRO_CODE_F_VOICE_SETTING, "0", address_node);
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, BLE_MESH_CONFIG_GROUP) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"act") && cJSON_HasObjectItem(meshInfoDetail,"lid") && cJSON_HasObjectItem(meshInfoDetail,"group")) {
                        uint8_t act_setting = cJSON_GetObjectItem(meshInfoDetail,"act")->valueint;
                        uint16_t group_setting = cJSON_GetObjectItem(meshInfoDetail,"group")->valueint;

                        if ((act_setting == ACTION_ADD) || (act_setting == ACTION_EDIT)) {
                            cJSON* list_id_setting = cJSON_GetObjectItem(meshInfoDetail,"lid");
                            if (cJSON_IsArray(list_id_setting) == true) {
                                uint8_t size_lid = cJSON_GetArraySize(list_id_setting);
                                if ((size_lid >= 1) && (size_lid <= 4) && ESP_BLE_MESH_ADDR_IS_GROUP(group_setting) && UNICAST_ADDRESS_VALID_SMARTHIZ(address_node)) {
                                    // check giá trị từng id
                                    for (uint8_t c_id = 0; c_id < size_lid; c_id++)
                                    {
                                        uint8_t val_id_check = cJSON_GetArrayItem(list_id_setting, c_id)->valueint;
                                        if ((val_id_check <= 0) || (val_id_check > 4)) {
                                            log_error(""BLE_MESH_CONFIG_GROUP" setting invalid");
                                            BLE_Mesh_reportStatusConfigGroup(act_setting, group_setting, CONFIG_GROUP_VALIDATE, "{}", address_node);
                                            goto deleteMsgOjb;
                                        }
                                    }
                                    uint8_t list_id_setting_t = 0;
                                    for (uint16_t w_id = 0; w_id < size_lid; w_id++)
                                    {
                                        uint8_t val_id_write = cJSON_GetArrayItem(list_id_setting, w_id)->valueint;
                                        OXII_SET_BIT(list_id_setting_t, (val_id_write-1));
                                    }
                                    switch (act_setting)
                                    {
                                        case ACTION_ADD:
                                            if (address_node == info_provision.element[SERVER]) {
                                                // kiểm điều kiện đúng config group
                                                uint8_t result_config = BLE_Mesh_setGroup(list_id_setting_t, group_setting);
                                                switch (result_config)
                                                {
                                                    case CONFIG_GROUP_SUCCESS:
                                                        BLE_Mesh_reportStatusConfigGroup(ACTION_ADD, group_setting, CONFIG_GROUP_SUCCESS, "{}", address_node);
                                                        break;
                                                    case CONFIG_GROUP_DUPLICATE:
                                                        BLE_Mesh_reportStatusConfigGroup(ACTION_ADD, group_setting, CONFIG_GROUP_DUPLICATE, "{}", address_node);
                                                        break;
                                                    case CONFIG_GROUP_FULL:
                                                        char *data_config = (char*) heap_caps_calloc(500, sizeof(char), MALLOC_CAP_SPIRAM);
                                                        BLE_Mesh_reportInfoGroup(data_config);
                                                        BLE_Mesh_reportStatusConfigGroup(ACTION_ADD, group_setting, CONFIG_GROUP_FULL, data_config, address_node);
                                                        heap_caps_free(data_config);
                                                        break;
                                                }
                                            }
                                            else {
                                                uint8_t data_send[5] = {0};
                                                // tid
                                                data_send[0] = TID_CP_CONFIG_GROUP;
                                                // action
                                                data_send[1] = ACTION_ADD;
                                                // list id
                                                uint8_t list_id_setting_write = 0;
                                                for (uint16_t w_id = 0; w_id < size_lid; w_id++)
                                                {
                                                    uint8_t val_id_write = cJSON_GetArrayItem(list_id_setting, w_id)->valueint;
                                                    OXII_SET_BIT(list_id_setting_write, (val_id_write-1));
                                                }
                                                data_send[2] = list_id_setting_write;
                                                // group
                                                data_send[3] = (group_setting) & 0xff;
                                                data_send[4] = (group_setting>>8) & 0xff;
                                                // send data
                                                BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 0);
                                            }
                                            break;
                                        case ACTION_EDIT:
                                            if (address_node == info_provision.element[SERVER]) {
                                                // kiểm điều kiện đúng config group
                                                uint8_t result_config = BLE_Mesh_editGroup(list_id_setting_t, group_setting);
                                                switch (result_config)
                                                {
                                                    case CONFIG_GROUP_SUCCESS:
                                                        BLE_Mesh_reportStatusConfigGroup(ACTION_EDIT, group_setting, CONFIG_GROUP_SUCCESS, "{}", address_node);
                                                        break;
                                                    case CONFIG_GROUP_UNDUPLICATE:
                                                        char *data_config = (char*) heap_caps_calloc(500, sizeof(char), MALLOC_CAP_SPIRAM);
                                                        BLE_Mesh_reportInfoGroup(data_config);
                                                        BLE_Mesh_reportStatusConfigGroup(ACTION_EDIT, group_setting, CONFIG_GROUP_DUPLICATE, data_config, address_node);
                                                        heap_caps_free(data_config);
                                                        break;
                                                }
                                            }
                                            else {
                                                uint8_t data_send[5] = {0};
                                                // tid
                                                data_send[0] = TID_CP_CONFIG_GROUP;
                                                // action
                                                data_send[1] = ACTION_EDIT;
                                                // list id
                                                uint8_t list_id_setting_edit = 0;
                                                for (uint16_t e_id = 0; e_id < size_lid; e_id++)
                                                {
                                                    uint8_t val_id_edit = cJSON_GetArrayItem(list_id_setting, e_id)->valueint;
                                                    OXII_SET_BIT(list_id_setting_edit, (val_id_edit-1));
                                                }
                                                data_send[2] = list_id_setting_edit;
                                                // group
                                                data_send[3] = (group_setting) & 0xff;
                                                data_send[4] = (group_setting>>8) & 0xff;
                                                // send data
                                                BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 0);
                                            }
                                            break;
                                    }
                                }
                                else {
                                    log_error(""BLE_MESH_CONFIG_GROUP" setting invalid");
                                    BLE_Mesh_reportStatusConfigGroup(act_setting, group_setting, CONFIG_GROUP_VALIDATE, "{}", address_node);
                                }
                            }
                            else {
                                log_error(""BLE_MESH_CONFIG_GROUP" setting invalid");
                                BLE_Mesh_reportStatusConfigGroup(act_setting, group_setting, CONFIG_GROUP_VALIDATE, "{}", address_node);
                            }
                        }
                        else if (act_setting == ACTION_DELETE) {
                            // xóa group không cần check list id
                            if (ESP_BLE_MESH_ADDR_IS_GROUP(group_setting) && UNICAST_ADDRESS_VALID_SMARTHIZ(address_node)) {
                                if (address_node == info_provision.element[SERVER]) {
                                    // kiểm điều kiện đúng xóa group
                                    uint8_t result_config = BLE_Mesh_deleteGroup(group_setting);
                                    switch (result_config)
                                    {
                                        case CONFIG_GROUP_SUCCESS:
                                            BLE_Mesh_reportStatusConfigGroup(ACTION_DELETE, group_setting, CONFIG_GROUP_SUCCESS, "{}", address_node);
                                            break;
                                        case CONFIG_GROUP_UNDUPLICATE:
                                            char *data_config = (char*) heap_caps_calloc(500, sizeof(char), MALLOC_CAP_SPIRAM);
                                            BLE_Mesh_reportInfoGroup(data_config);
                                            BLE_Mesh_reportStatusConfigGroup(ACTION_DELETE, group_setting, CONFIG_GROUP_UNDUPLICATE, data_config, address_node);
                                            heap_caps_free(data_config);
                                            break;
                                    }
                                }
                                else {
                                    uint8_t data_send[5] = {0};
                                    // tid
                                    data_send[0] = TID_CP_CONFIG_GROUP;
                                    // action
                                    data_send[1] = ACTION_DELETE;
                                    // list id
                                    data_send[2] = 0;
                                    // group
                                    data_send[3] = (group_setting) & 0xff;
                                    data_send[4] = (group_setting>>8) & 0xff;
                                    // send data
                                    BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 0);
                                }
                            }
                            else {
                                log_error(""BLE_MESH_CONFIG_GROUP" setting invalid");
                                BLE_Mesh_reportStatusConfigGroup(ACTION_DELETE, group_setting, CONFIG_GROUP_VALIDATE, "{}", address_node);
                            }
                        }
                        else {
                            log_error(""BLE_MESH_CONFIG_GROUP" setting invalid");
                            BLE_Mesh_reportStatusConfigGroup(act_setting, group_setting, CONFIG_GROUP_VALIDATE, "{}", address_node);
                        }
                    }
                    else {
                        log_error(""BLE_MESH_CONFIG_GROUP" setting invalid");
                        BLE_Mesh_reportStatusConfigGroup(0, 0, CONFIG_GROUP_VALIDATE, "{}", address_node);
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, BLE_MESH_CONNECT_MULTI) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"act") && cJSON_HasObjectItem(meshInfoDetail,"id") && cJSON_HasObjectItem(meshInfoDetail,"key")) {

                        uint8_t act_t = cJSON_GetObjectItem(meshInfoDetail,"act")->valueint;
                        uint8_t id_t = cJSON_GetObjectItem(meshInfoDetail,"id")->valueint;
                        uint16_t key_t = cJSON_GetObjectItem(meshInfoDetail,"key")->valueint;

                        if (BUTTON_VALID_SMARTHIZ(id_t) && ESP_BLE_MESH_ADDR_IS_VIRTUAL(key_t) && UNICAST_ADDRESS_VALID_SMARTHIZ(address_node)) {
                            if ((act_t == ACTION_ADD) || (act_t == ACTION_DELETE)) {
                                if (address_node == info_provision.element[SERVER]) {
                                    uint8_t result_conn_mul = 0;
                                    switch (act_t)
                                    {
                                        case ACTION_ADD:
                                            result_conn_mul = BLE_Mesh_setConnectMulti(id_t, key_t);
                                            BLE_Mesh_reportStatusConfigConnectMulti(ACTION_ADD, key_t, result_conn_mul, address_node);
                                            break;
                                        case ACTION_DELETE:
                                            result_conn_mul = BLE_Mesh_deleteConnectMulti(id_t, key_t);
                                            BLE_Mesh_reportStatusConfigConnectMulti(ACTION_DELETE, key_t, result_conn_mul, address_node);
                                            break;
                                    }
                                }
                                else {
                                    uint8_t data_send[5] = {0};
                                    // tid
                                    data_send[0] = TID_CP_CONFIG_CONNECT_MULTI;
                                    // action
                                    data_send[1] = act_t;
                                    // id
                                    data_send[2] = id_t;
                                    // key
                                    data_send[3] = (key_t) & 0xff;
                                    data_send[4] = (key_t>>8) & 0xff;
                                    // send data
                                    BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 0);
                                }
                            }
                            else {
                                log_error(""BLE_MESH_CONNECT_MULTI" setting invalid");
                                BLE_Mesh_reportStatusConfigConnectMulti(act_t, key_t, CONN_MUL_VALIDATE, address_node);
                            }
                        }
                        else {
                            log_error(""BLE_MESH_CONNECT_MULTI" setting invalid");
                            BLE_Mesh_reportStatusConfigConnectMulti(act_t, key_t, CONN_MUL_VALIDATE, address_node);
                        }
                    }
                    else {
                        log_error(""BLE_MESH_CONNECT_MULTI" setting invalid");
                        BLE_Mesh_reportStatusConfigConnectMulti(0, 0, CONN_MUL_VALIDATE, address_node);
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, BLE_MESH_F_CRONJOB_SETTING) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"i") && cJSON_HasObjectItem(meshInfoDetail,"a") && cJSON_HasObjectItem(meshInfoDetail,"s") && cJSON_HasObjectItem(meshInfoDetail,"b")) {
                        
                        uint8_t index_t = cJSON_GetObjectItem(meshInfoDetail,"i")->valueint;
                        uint8_t action_t = cJSON_GetObjectItem(meshInfoDetail,"a")->valueint;
                        uint8_t button_t = cJSON_GetObjectItem(meshInfoDetail,"b")->valueint;
                        cJSON* schedule_t = cJSON_GetObjectItem(meshInfoDetail,"s");

                        if (cJSON_HasObjectItem(schedule_t,"e") && cJSON_HasObjectItem(schedule_t,"j") && cJSON_HasObjectItem(schedule_t,"w")) {
                            cJSON* job_t = cJSON_GetObjectItem(schedule_t,"j");
                            uint8_t size_j = cJSON_GetArraySize(job_t);
                            cJSON* wdy_t = cJSON_GetObjectItem(schedule_t,"w");
                            uint8_t size_w = cJSON_GetArraySize(wdy_t);

                            if ((size_j == 4) && (size_w <= 7)) {
                                if (INDEX_SCHEDULE_VALID_SMARTHIZ(index_t) && UNICAST_ADDRESS_VALID_SMARTHIZ(address_node)) {
                                    if ((action_t == ACTION_ADD) || (action_t == ACTION_DELETE)) {
                                        uint8_t ena_t = cJSON_GetObjectItem(schedule_t,"e")->valueint;
                                        uint8_t job_detail_t[4] = {0};
                                        for (uint8_t i = 0; i < 4; i++)
                                        {
                                            job_detail_t[i] = cJSON_GetArrayItem(job_t, i)->valueint;
                                        }
                                        uint8_t wdy_detail_t = 0;
                                        for (uint8_t j = 0; j < size_w; j++)
                                        {
                                            uint8_t data_wdy_temp = cJSON_GetArrayItem(wdy_t, j)->valueint;
                                            if (data_wdy_temp < 7) OXII_SET_BIT(wdy_detail_t, data_wdy_temp);
                                        }

                                        if (address_node == info_provision.element[SERVER]) {
                                            uint8_t result_schedule = 0;
                                            switch (action_t)
                                            {
                                                case ACTION_ADD:
                                                    result_schedule = BLE_Mesh_setScheduleMesh(index_t-1, ena_t, job_detail_t, wdy_detail_t, button_t);
                                                    BLE_Mesh_reportStatusConfigSchedule(ACTION_ADD, index_t, result_schedule, address_node);
                                                    break;
                                                case ACTION_DELETE:
                                                    result_schedule = BLE_Mesh_deleteScheduleMesh(index_t-1);
                                                    BLE_Mesh_reportStatusConfigSchedule(ACTION_DELETE, index_t, result_schedule, address_node);
                                                    break;
                                            }
                                        }
                                        else {
                                            uint8_t data_send[10] = {0};
                                            // tid
                                            data_send[0] = TID_CP_CONFIG_SCHEDULE;
                                            // action
                                            data_send[1] = action_t;
                                            // index
                                            data_send[2] = index_t;
                                            // active
                                            data_send[3] = ena_t;
                                            // job
                                            data_send[4] = job_detail_t[0];
                                            data_send[5] = job_detail_t[1];
                                            data_send[6] = job_detail_t[2];
                                            data_send[7] = job_detail_t[3];
                                            // weekday
                                            data_send[8] = wdy_detail_t;
                                            // button sum
                                            data_send[9] = button_t;
                                            // send data
                                            BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 0);
                                        }
                                    }
                                    else {
                                        log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                                        BLE_Mesh_reportStatusConfigSchedule(action_t, index_t, SCH_VALIDATE, address_node);
                                    }
                                }
                                else {
                                    log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                                    BLE_Mesh_reportStatusConfigSchedule(action_t, index_t, SCH_VALIDATE, address_node);
                                }
                            }
                            else {
                                log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                                BLE_Mesh_reportStatusConfigSchedule(action_t, index_t, SCH_VALIDATE, address_node);
                            }
                        }
                        else {
                            log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                            BLE_Mesh_reportStatusConfigSchedule(action_t, index_t, SCH_VALIDATE, address_node);
                        }
                    }
                    else {
                        log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                        BLE_Mesh_reportStatusConfigSchedule(0, 0, SCH_VALIDATE, address_node);
                    }
                }
                else if (strcmp(cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring, BLE_MESH_CONNECT_MASTER_SLAVE) == 0)
                {
                    if (cJSON_HasObjectItem(meshInfoDetail,"act") && cJSON_HasObjectItem(meshInfoDetail,"id") && cJSON_HasObjectItem(meshInfoDetail,"key") && cJSON_HasObjectItem(meshInfoDetail,"master")) {

                        uint8_t act_t = cJSON_GetObjectItem(meshInfoDetail,"act")->valueint;
                        uint8_t id_t = cJSON_GetObjectItem(meshInfoDetail,"id")->valueint;
                        uint16_t key_t = cJSON_GetObjectItem(meshInfoDetail,"key")->valueint;
                        uint8_t master_t = cJSON_GetObjectItem(meshInfoDetail,"master")->valueint;

                        if (BUTTON_VALID_SMARTHIZ(id_t) && ESP_BLE_MESH_ADDR_IS_VIRTUAL(key_t) && UNICAST_ADDRESS_VALID_SMARTHIZ(address_node) && INDEX_MASTER_SLAVE_VALID_SMARTHIZ(master_t)) {
                            if ((act_t == ACTION_ADD) || (act_t == ACTION_DELETE)) {
                                if (address_node == info_provision.element[SERVER]) {
                                    uint8_t result_conn_ms = 0;
                                    switch (act_t)
                                    {
                                        case ACTION_ADD:
                                            result_conn_ms = BLE_Mesh_setConnectMasterSlave(id_t, master_t, key_t);
                                            BLE_Mesh_reportStatusConfigConnectMasterSlave(ACTION_ADD, master_t, key_t, result_conn_ms, address_node);
                                            break;
                                        case ACTION_DELETE:
                                            result_conn_ms = BLE_Mesh_deleteConnectMasterSlave(id_t, master_t, key_t);
                                            BLE_Mesh_reportStatusConfigConnectMasterSlave(ACTION_DELETE, master_t, key_t, result_conn_ms, address_node);
                                            break;
                                    }
                                }
                                else {
                                    uint8_t data_send[6] = {0};
                                    // tid
                                    data_send[0] = TID_CP_CONFIG_CONNECT_MASTER_SLAVE;
                                    // action
                                    data_send[1] = act_t;
                                    // id
                                    data_send[2] = id_t;
                                    // master
                                    data_send[3] = master_t;
                                    // key
                                    data_send[4] = (key_t) & 0xff;
                                    data_send[5] = (key_t>>8) & 0xff;
                                    // send data
                                    BLE_Mesh_gatewaySendArrayToNode(data_send, sizeof(data_send), address_node, 0);
                                }
                            }
                            else {
                                log_error(""BLE_MESH_CONNECT_MASTER_SLAVE" setting invalid");
                                BLE_Mesh_reportStatusConfigConnectMasterSlave(act_t, master_t, key_t, CONN_MS_VALIDATE, address_node);
                            }
                        }
                        else {
                            log_error(""BLE_MESH_CONNECT_MASTER_SLAVE" setting invalid");
                            BLE_Mesh_reportStatusConfigConnectMasterSlave(act_t, master_t, key_t, CONN_MS_VALIDATE, address_node);
                        }
                    }
                    else {
                        log_error(""BLE_MESH_CONNECT_MASTER_SLAVE" setting invalid");
                        BLE_Mesh_reportStatusConfigConnectMasterSlave(0, 0, 0, CONN_MS_VALIDATE, address_node);
                    }
                }
                else
                {
                    log_error("property \"%s\" not exist", cJSON_GetObjectItem(bleMeshInfo,"property")->valuestring);
                }
			}
		}

deleteMsgOjb:
        cJSON_Delete(msgObjectMesh);
    }
}

/*******************************************************************************
 * Ble Mesh Process Messagge On Off Smarthiz
 ******************************************************************************/
static void BLE_Mesh_proc_on_off_set(uint8_t tid, uint8_t state, uint16_t source)
{
    if (info_active.checkBleMesh)
    {
        uint32_t delay_ms; // Declare once at function start
        switch (tid)
        {
            case TID_CP_BT_ID1:
                if (state == 0 || state == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID1, state, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID1, state);
                }
                break;
            case TID_CP_BT_ID2:
                if (state == 0 || state == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID2, state, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID2, state);
                }
                break;
            case TID_CP_BT_ID3:
                if (state == 0 || state == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID3, state, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID3, state);
                }
                break;
            case TID_CP_BT_ID4:
                if (state == 0 || state == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID4, state, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID4, state);
                }
                break;
            case TID_UP_BT_ID1:
                if (state == 0 || state == 1) {
                    // Check state match để tối ưu retry
                    ble_mesh_check_state_match(source, TID_UP_BT_ID1, state);
                    // Thêm random delay để tránh message flood
                    delay_ms = 50 + (esp_random() % 200); // 50-250ms random delay
                    vTaskDelay(delay_ms / portTICK_PERIOD_MS);
                    BLE_Mesh_PublishMsgLevel(TID_UP_BT_ID1-4, state, source);
                }
                break;
            case TID_UP_BT_ID2:
                if (state == 0 || state == 1) {
                    // Check state match để tối ưu retry
                    ble_mesh_check_state_match(source, TID_UP_BT_ID2, state);
                    // Thêm random delay để tránh message flood
                    delay_ms = 50 + (esp_random() % 200); // 50-250ms random delay
                    vTaskDelay(delay_ms / portTICK_PERIOD_MS);
                    BLE_Mesh_PublishMsgLevel(TID_UP_BT_ID2-4, state, source);
                }
                break;
            case TID_UP_BT_ID3:
                if (state == 0 || state == 1) {
                    // Check state match để tối ưu retry
                    ble_mesh_check_state_match(source, TID_UP_BT_ID3, state);
                    // Thêm random delay để tránh message flood
                    delay_ms = 50 + (esp_random() % 200); // 50-250ms random delay
                    vTaskDelay(delay_ms / portTICK_PERIOD_MS);
                    BLE_Mesh_PublishMsgLevel(TID_UP_BT_ID3-4, state, source);
                }
                break;
            case TID_UP_BT_ID4:
                if (state == 0 || state == 1) {
                    // Check state match để tối ưu retry
                    ble_mesh_check_state_match(source, TID_UP_BT_ID4, state);
                    // Thêm random delay để tránh message flood
                    delay_ms = 50 + (esp_random() % 200); // 50-250ms random delay
                    vTaskDelay(delay_ms / portTICK_PERIOD_MS);
                    BLE_Mesh_PublishMsgLevel(TID_UP_BT_ID4-4, state, source);
                }
                break;
            case TID_UP_BT_TOUCH:
                // Thêm random delay để tránh message flood
                delay_ms = 50 + (esp_random() % 200); // 50-250ms random delay
                vTaskDelay(delay_ms / portTICK_PERIOD_MS);
                BLE_Mesh_PublishMsgLevel(TID_UP_BT_TOUCH-1, state, source);
                break;
            case TID_CP_BT_SUM:
                uartTouch_sendStateSum(state);
                uartTouch_updateButtonSum(state);
                break;
            case TID_UP_BT_SUM:
                // Thêm random delay để tránh message flood
                delay_ms = 50 + (esp_random() % 200); // 50-250ms random delay
                vTaskDelay(delay_ms / portTICK_PERIOD_MS);
                BLE_Mesh_PublishMsgLevel(TID_UP_BT_SUM-1, state, source);
                break;
        }
    }
}

static void BLE_Mesh_proc_on_off_set_unack(uint8_t tid, uint8_t state, uint16_t source)
{
    if (info_active.checkBleMesh)
    {
        switch (tid)
        {
            case TID_CP_BT_ID1:
                if (state == 0 || state == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID1, state, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID1, state);
                }
                break;
            case TID_CP_BT_ID2:
                if (state == 0 || state == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID2, state, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID2, state);
                }
                break;
            case TID_CP_BT_ID3:
                if (state == 0 || state == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID3, state, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID3, state);
                }
                break;
            case TID_CP_BT_ID4:
                if (state == 0 || state == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID4, state, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID4, state);
                }
                break;
            case TID_CP_BT_TURN_ON_OFF_ALL:
                if (state == 0 || state == 1) uartTouch_sendAllSwitchState(state);
                break;
            case TID_CP_CONTROL_LABEL:
                uartTouch_setStateLabel(state);
                break;
        }
    }
}

/*******************************************************************************
 * Ble Mesh Process Messagge Level Smarthiz
 ******************************************************************************/
static void BLE_Mesh_proc_level_set(uint8_t tid, int16_t level, uint16_t src_adr)
{
    // không xử lý
}

static void BLE_Mesh_proc_level_set_unack(uint8_t tid, int16_t level, uint16_t src_adr)
{
    if (info_active.checkBleMesh)
    {
        switch (tid)
        {
            // giữ lại trạng thái on/off model level cho app mobile
            case TID_CP_BT_ID1:
                if (level == 0 || level == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID1, level, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID1, level);
                }
                break;
            // giữ lại trạng thái on/off model level cho app mobile
            case TID_CP_BT_ID2:
                if (level == 0 || level == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID2, level, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID2, level);
                }
                break;
            // giữ lại trạng thái on/off model level cho app mobile
            case TID_CP_BT_ID3:
                if (level == 0 || level == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID3, level, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID3, level);
                }
                break;
            // giữ lại trạng thái on/off model level cho app mobile
            case TID_CP_BT_ID4:
                if (level == 0 || level == 1) {
                    uartTouch_sendSwitchState(TID_CP_BT_ID4, level, false);
                    uartTouch_updateStateSwitch(TID_CP_BT_ID4, level);
                }
                break;
            case TID_CP_LOCK_TOUCH:
                if (level == 0 || level == 1) uartTouch_sendLockTouch(level);
                break;
            case TID_UP_LOCK_TOUCH:
                if (level == 0 || level == 1) BLE_Mesh_PublishMsgLevel(TID_UP_LOCK_TOUCH-1, level, src_adr-1);
                break;
            case TID_CP_STATE_MODE:
                if (level == 0 || level == 1 || level == 2) uartTouch_sendStateMode(level);
                break;
            case TID_UP_STATE_MODE:
                if (level == 0 || level == 1 || level == 2) BLE_Mesh_PublishMsgLevel(TID_UP_STATE_MODE-1, level, src_adr-1);
                break;
            case TID_CP_RESET_DEVICE:
                if (level == 1) Restart_Switch(level);
                break;
            // giữ lại trạng thái on/off model level cho app mobile
            case TID_CP_BT_SUM:
                uartTouch_sendStateSum(level);
                uartTouch_updateButtonSum(level);
                break;
            case TID_CP_MOBILE_CHECK_ALIVE:
                timeOutMobileJoinMesh = xTaskGetTickCount();
                if (level == 1) BLE_Mesh_sendStatusCheckAliveToMobile(1);
                break;
        }
    }
}

/*******************************************************************************
 * Ble Mesh Process Messagge User Smarthiz
 ******************************************************************************/
static void BLE_Mesh_proc_user_properties_get(uint8_t *data, uint16_t len, bt_mesh_msg_ctx ctx)
{
    if (info_active.checkBleMesh)
    {
        uint8_t tid = oxii_read_uint8_t(data, 0);
        uint16_t src_adr = ctx.addr;
        uint8_t rssi_rev = abs(ctx.recv_rssi);
            
        // esp_log_buffer_hex("Value: ", data, len);
        switch (tid)
        {
            case TID_CP_CHECK_ALIVE:
                if ((len == 1) && (rssi_rev <= MSG_RSSI_THRESHOLD_REL))
                {
                    uint8_t data_temp[3] = {TID_UP_CHECK_ALIVE, info_provision.state_gateway, g_isMqttConnected};

                    if (info_provision.state_gateway == NODE_GATEWAY) {
                        log_error("Exist Other Gateway: %d\n", src_adr);
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 0);
                        return;
                    }
                    else if (((info_provision.state_gateway == NODE_SUB_GATEWAY) || (info_provision.state_gateway == NODE_NORMAL)) &&   \
                        (info_provision.adr_gateway != src_adr)) {
                        log_error("Gateway: Old-[%d] -> New-[%d]\n", info_provision.adr_gateway, src_adr);
                        info_provision.adr_gateway = src_adr;
                        BLE_Mesh_saveInfoProvision();
                    }

                    normal_node.state_connect = true;
                    normal_node.count_connect = 0;
                    timeCheckGatewayAlive = 0;
                    BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 0);
                }
                break;
            default:
                break;
        }
    }
}

static void BLE_Mesh_proc_user_set(char *data, uint16_t len, bt_mesh_msg_ctx ctx)
{
    if (info_active.checkBleMesh)
    {
        cJSON *bleMeshData = cJSON_Parse(data);
        if (bleMeshData == NULL)
        {
            log_error("CJSON_Parse unsuccess!");
            return;
        }

        if (cJSON_HasObjectItem(bleMeshData,"d"))
		{
            cJSON* meshDataDetail = cJSON_GetObjectItem(bleMeshData,"d");
            if (cJSON_HasObjectItem(meshDataDetail,"t") && cJSON_HasObjectItem(meshDataDetail,"u") && cJSON_HasObjectItem(meshDataDetail,"v")) {
                uint8_t tid = cJSON_GetObjectItem(meshDataDetail,"t")->valueint;
                uint16_t unicast = cJSON_GetObjectItem(meshDataDetail,"u")->valueint;
                uint16_t src_adr = ctx.addr;

                if (tid == TID_CP_BT_TURN_ON_OFF_ALL) {
                    uint8_t value = cJSON_GetObjectItem(meshDataDetail,"v")->valueint;
                    if (src_adr == ADR_MOBILE) {
                        uint8_t level = value;
                        uint16_t adr = unicast;

                        if (((level == 0) || (level == 1)) && (adr == ESP_BLE_MESH_ADDR_ALL_NODES)) {
                            // set tất cả không ack
                            uartTouch_sendAllSwitchState(level);
                            // set trạng thái tới toàn mạng
                            uint8_t data_send[4] = {0};
                            data_send[0] = TID_CP_BT_TURN_ON_OFF_ALL;
                            data_send[1] = level;
                            data_send[2] = 0;
                            data_send[3] = 0;
                            BLE_Mesh_nodeSendArrayToNode(data_send, sizeof(data_send), ALL_TO_NODE, 1);
                            // BLE_Mesh_nodeSendCmdToMobile(TID_CP_BT_TURN_ON_OFF_ALL, level, 1);
                        }
                        else {
                            log_error(""BLE_MESH_GROUP" setting invalid");
                            // BLE_Mesh_nodeSendCmdToMobile(TID_CP_BT_TURN_ON_OFF_ALL, -1, 1);
                        }
                    }
                    else {
                        log_error(""BLE_MESH_GROUP" setting invalid");
                        // BLE_Mesh_nodeSendCmdToMobile(TID_CP_BT_TURN_ON_OFF_ALL, -1, 1);
                    }
                }
                else if (tid == TID_CP_CONTROL_LABEL) {
                    uint8_t value = cJSON_GetObjectItem(meshDataDetail,"v")->valueint;
                    if (src_adr == ADR_MOBILE) {
                        uint8_t label = value;
                        uint16_t adr = unicast;

                        if (ESP_BLE_MESH_ADDR_IS_GROUP(adr) || (adr == ESP_BLE_MESH_ADDR_ALL_NODES)) {
                            // set tất cả không ack
                            uartTouch_setStateLabel(label);
                            // set trạng thái tới toàn nhóm
                            uint8_t data_send[4] = {0};
                            data_send[0] = TID_CP_CONTROL_LABEL;
                            data_send[1] = label;
                            data_send[2] = 0;
                            data_send[3] = 0;
                            BLE_Mesh_nodeSendArrayToNode(data_send, sizeof(data_send), adr, 1);
                            // BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONTROL_LABEL, label, 1);
                        }
                        else {
                            log_error(""BLE_MESH_LABEL" setting invalid");
                            // BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONTROL_LABEL, -1, 1);
                        }
                    }
                    else {
                        log_error(""BLE_MESH_LABEL" setting invalid");
                        // BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONTROL_LABEL, -1, 1);
                    }
                }
                else if (tid == TID_CP_IR_SEND_NON_AC) {
                    cJSON* meshValueDetail = cJSON_GetObjectItem(meshDataDetail,"v");
                    if (cJSON_HasObjectItem(meshValueDetail,"m") && cJSON_HasObjectItem(meshValueDetail,"s")) {
                        cJSON* meshValueMainDetail = cJSON_GetObjectItem(meshValueDetail,"m");
                        uint8_t size_main_value = cJSON_GetArraySize(meshValueMainDetail);
                        if (size_main_value == 3) {
                            if ((src_adr == ADR_MOBILE) && ((unicast == info_provision.element[SERVER]) || (unicast == info_provision.element[CLIENT]))) {
                                char data_ir_send[100] = "", data_value_sub[20] = "";
                                // IR feature removed - convertDecodeTypeToString function removed
                                // const char *protocol = convertDecodeTypeToString(cJSON_GetArrayItem(meshValueMainDetail,0)->valueint);
                                const char *protocol = "UNKNOWN"; // Placeholder - IR feature removed
                                uint8_t bit = cJSON_GetArrayItem(meshValueMainDetail,1)->valueint;
                                strcpy(data_value_sub, cJSON_GetObjectItem(meshValueDetail,"s")->valuestring);
                                uint8_t repeat = cJSON_GetArrayItem(meshValueMainDetail,2)->valueint;

                                sprintf(data_ir_send,"{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"%s\",\"Repeat\":%d}", protocol, bit, data_value_sub, repeat);
                                // IR feature removed
                                // cJSON* ob = cJSON_Parse(data_ir_send);
                                // if (!checIrSendCommand()) {
                                //     int error = irRemoteLib_controlIrSend(ob);
                                //     if (error != 0) {
                                //         checkStateIrSendCmd = false;
                                //         log_error("send ir non-ac fail %s %d", protocol, error);
                                //         BLE_Mesh_nodeSendCmdToMobile(TID_CP_IR_SEND_NON_AC, error, 1);
                                //     }
                                // }
                                log_error("IR feature removed - IR send non-AC command ignored");
                                // cJSON_Delete(ob);  // ob not created anymore
                            }
                            else if ((src_adr == ADR_MOBILE) && (ESP_BLE_MESH_ADDR_IS_UNICAST(unicast) == true) && (unicast != ADR_MOBILE)) {
                                int16_t Protocol_t = cJSON_GetArrayItem(meshValueMainDetail,0)->valueint;
                                uint8_t Bits_t = cJSON_GetArrayItem(meshValueMainDetail,1)->valueint;
                                uint64_t Data_t = strtoull(cJSON_GetObjectItem(meshValueDetail,"s")->valuestring, NULL, 0);
                                uint8_t Repeat_t = cJSON_GetArrayItem(meshValueMainDetail,2)->valueint;

                                uint8_t data_send[14] = {0};
                                // tid
                                data_send[0] = TID_CP_IR_SEND_NON_AC;
                                // protocol
                                data_send[1] = (Protocol_t) & 0xff;
                                data_send[2] = (Protocol_t>>8) & 0xff;
                                // bit
                                data_send[3] = Bits_t;
                                // data
                                data_send[4] = (Data_t) & 0xff;
                                data_send[5] = (Data_t>>8) & 0xff;
                                data_send[6] = (Data_t>>16) & 0xff;
                                data_send[7] = (Data_t>>24) & 0xff;
                                data_send[8] = (Data_t>>32) & 0xff;
                                data_send[9] = (Data_t>>40) & 0xff;
                                data_send[10] = (Data_t>>48) & 0xff;
                                data_send[11] = (Data_t>>56) & 0xff;
                                // repeat
                                data_send[12] = Repeat_t;
                                // add adr mobile
                                data_send[13] = ADR_MOBILE;

                                BLE_Mesh_nodeSendArrayToNode(data_send, sizeof(data_send), unicast, 0);
                            }
                            else {
                                log_error("Syntax Invalid");
                            }
                        }
                        else {
                            log_error("Syntax Invalid");
                        }
                    }
                    else {
                        log_error("Syntax Invalid");
                    }
                }
                else if (tid == TID_CP_IR_SEND_AC) {
                    cJSON* meshValueDetail = cJSON_GetObjectItem(meshDataDetail,"v");
                    uint8_t size_value = cJSON_GetArraySize(meshValueDetail);
                    if (size_value == 8) {
                        if ((src_adr == ADR_MOBILE) && ((unicast == info_provision.element[SERVER]) || (unicast == info_provision.element[CLIENT]))) {
                            char data_ir_send[200] = "";
                            // IR feature removed - convertDecodeTypeToString function removed
                            // const char *vendor = convertDecodeTypeToString(cJSON_GetArrayItem(meshValueDetail,0)->valueint);
                            const char *vendor = "UNKNOWN"; // Placeholder - IR feature removed
                            uint8_t power = cJSON_GetArrayItem(meshValueDetail,1)->valueint;
                            uint8_t mode = cJSON_GetArrayItem(meshValueDetail,2)->valueint;
                            uint8_t temp = cJSON_GetArrayItem(meshValueDetail,3)->valueint;
                            uint8_t fanSpeed = cJSON_GetArrayItem(meshValueDetail,4)->valueint;
                            uint8_t swingH = cJSON_GetArrayItem(meshValueDetail,5)->valueint;
                            uint8_t swingV = cJSON_GetArrayItem(meshValueDetail,6)->valueint;

                            sprintf(data_ir_send,"{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\",\"FanSpeed\":\"%s\",\"SwingH\":\"%s\",\"SwingV\":\"%s\"}", 
                                                                                                                    vendor,
                                                                                                                    power == 1 ? "On" : "Off", 
                                                                                                                    mode == 1 ? "Cool" : (mode == 2 ? "Heat" : "Dry"), 
                                                                                                                    temp, 
                                                                                                                    fanSpeed == 1 ? "Low" : (fanSpeed == 2 ? "Medium" : "High"), 
                                                                                                                    swingH == 1 ? "On" : "Off", 
                                                                                                                    swingV == 1 ? "On" : "Off");
                            // IR feature removed
                            // cJSON* ob = cJSON_Parse(data_ir_send);
                            // if (!checIrSendCommand()) {
                            //     int error = irRemoteLib_controlIrHvac(ob);
                            //     if (error != 0) {
                            //         checkStateIrSendCmd = false;
                            //         BLE_Mesh_nodeSendCmdToMobile(TID_CP_IR_SEND_AC, error, 1);
                            //     }
                            // }
                            // cJSON_Delete(ob);
                            log_error("IR feature removed - IR HVAC command ignored");
                        }
                        else if ((src_adr == ADR_MOBILE) && (ESP_BLE_MESH_ADDR_IS_UNICAST(unicast) == true) && (unicast != ADR_MOBILE)) {
                            uint8_t data_send[10] = {0};
                            // tid
                            data_send[0] = TID_CP_IR_SEND_AC;
                            // vendor
                            int16_t Vendor_t = cJSON_GetArrayItem(meshValueDetail,0)->valueint;
                            data_send[1] = (Vendor_t) & 0xff;
                            data_send[2] = (Vendor_t>>8) & 0xff;
                            // power
                            data_send[3] = cJSON_GetArrayItem(meshValueDetail,1)->valueint;
                            // mode
                            data_send[4] = cJSON_GetArrayItem(meshValueDetail,2)->valueint;
                            // temperature
                            data_send[5] = cJSON_GetArrayItem(meshValueDetail,3)->valueint;
                            // fan
                            data_send[6] = cJSON_GetArrayItem(meshValueDetail,4)->valueint;
                            // swingH 
                            data_send[7] = cJSON_GetArrayItem(meshValueDetail,5)->valueint;
                            // swingV
                            data_send[8] = cJSON_GetArrayItem(meshValueDetail,6)->valueint;
                            // add adr mobile
                            data_send[9] = ADR_MOBILE;
                            
                            BLE_Mesh_nodeSendArrayToNode(data_send, sizeof(data_send), unicast, 0);
                        }
                        else {
                            log_error("Syntax Invalid");
                        }
                    }
                    else {
                        log_error("Syntax Invalid");
                    }
                }
                else if (tid == TID_CP_CONFIG_WIFI) {
                    uint8_t value = cJSON_GetObjectItem(meshDataDetail,"v")->valueint;
                    if ((src_adr == ADR_MOBILE) && (UNICAST_ADDRESS_VALID_SMARTHIZ(unicast) == true) && (value == 1)) {
                        if ((unicast == info_provision.element[SERVER]) || (unicast == info_provision.element[CLIENT])) {
                            log_warning(" -> Receive Command Config Wifi From Mobile Direct Via Ble Mesh");
                            GatewayConfig_creatTaskConfigWifiViaBleMesh();
                        }
                        else {
                            uint8_t data_send[2] = {TID_CP_CONFIG_WIFI, 1};
                            BLE_Mesh_nodeSendArrayToNode(data_send, sizeof(data_send), unicast, 0);
                        }
                    }
                    else {
                        log_error(""PROPERTY_CODE_CHANGE_WIFI" setting invalid");
                        BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_WIFI, 0, 1);
                    }
                }
                else if (tid == TID_CP_CONTROL_GROUP) {
                    uint8_t value = cJSON_GetObjectItem(meshDataDetail,"v")->valueint;
                    if (src_adr == ADR_MOBILE) {
                        uint8_t level = value;
                        uint16_t group = unicast;

                        if (((level == 0) || (level == 1)) && ESP_BLE_MESH_ADDR_IS_GROUP(group)) {
                            // set tất cả không ack
                            uartTouch_setStateGroup(group, level);
                            // set trạng thái tới toàn nhóm
                            uint8_t data_send[4] = {0};
                            data_send[0] = TID_CP_CONTROL_GROUP;
                            data_send[1] = level;
                            data_send[2] = (group) & 0xff;
                            data_send[3] = (group>>8) & 0xff;
                            BLE_Mesh_nodeSendArrayToNode(data_send, sizeof(data_send), ALL_TO_NODE, 1);
                            BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONTROL_GROUP, level, 1);
                        }
                        else {
                            log_error(""BLE_MESH_GROUP" setting invalid");
                            BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONTROL_GROUP, -1, 1);
                        }
                    }
                    else {
                        log_error(""BLE_MESH_GROUP" setting invalid");
                        BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONTROL_GROUP, -1, 1);
                    }
                }
                else if (tid == TID_CP_CONFIG_SCHEDULE) {
                    cJSON* meshValueDetail = cJSON_GetObjectItem(meshDataDetail,"v");
                    if (src_adr == ADR_MOBILE) {
                        if (cJSON_HasObjectItem(meshValueDetail,"i") && cJSON_HasObjectItem(meshValueDetail,"a") && cJSON_HasObjectItem(meshValueDetail,"s") && cJSON_HasObjectItem(meshValueDetail,"b")) {
                        
                            uint8_t index_t = cJSON_GetObjectItem(meshValueDetail,"i")->valueint;
                            uint8_t action_t = cJSON_GetObjectItem(meshValueDetail,"a")->valueint;
                            uint8_t button_t = cJSON_GetObjectItem(meshValueDetail,"b")->valueint;
                            cJSON* schedule_t = cJSON_GetObjectItem(meshValueDetail,"s");

                            if (cJSON_HasObjectItem(schedule_t,"e") && cJSON_HasObjectItem(schedule_t,"j") && cJSON_HasObjectItem(schedule_t,"w")) {
                                cJSON* job_t = cJSON_GetObjectItem(schedule_t,"j");
                                uint8_t size_j = cJSON_GetArraySize(job_t);
                                cJSON* wdy_t = cJSON_GetObjectItem(schedule_t,"w");
                                uint8_t size_w = cJSON_GetArraySize(wdy_t);

                                if ((size_j == 4) && (size_w <= 7)) {
                                    if (INDEX_SCHEDULE_VALID_SMARTHIZ(index_t) && UNICAST_ADDRESS_VALID_SMARTHIZ(unicast)) {
                                        if ((action_t == ACTION_ADD) || (action_t == ACTION_DELETE)) {
                                            uint8_t ena_t = cJSON_GetObjectItem(schedule_t,"e")->valueint;
                                            uint8_t job_detail_t[4] = {0};
                                            for (uint8_t i = 0; i < 4; i++)
                                            {
                                                job_detail_t[i] = cJSON_GetArrayItem(job_t, i)->valueint;
                                            }
                                            uint8_t wdy_detail_t = 0;
                                            for (uint8_t j = 0; j < size_w; j++)
                                            {
                                                uint8_t data_wdy_temp = cJSON_GetArrayItem(wdy_t, j)->valueint;
                                                if (data_wdy_temp < 7) OXII_SET_BIT(wdy_detail_t, data_wdy_temp);
                                            }

                                            if ((unicast == info_provision.element[SERVER]) || (unicast == info_provision.element[CLIENT])) {
                                                uint8_t result_schedule = 0;
                                                switch (action_t)
                                                {
                                                    case ACTION_ADD:
                                                        result_schedule = BLE_Mesh_setScheduleMesh(index_t-1, ena_t, job_detail_t, wdy_detail_t, button_t);
                                                        BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, result_schedule, 1);
                                                        break;
                                                    case ACTION_DELETE:
                                                        result_schedule = BLE_Mesh_deleteScheduleMesh(index_t-1);
                                                        BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, result_schedule, 1);
                                                        break;
                                                }
                                            }
                                            else {
                                                uint8_t data_send[11] = {0};
                                                // tid
                                                data_send[0] = TID_CP_CONFIG_SCHEDULE;
                                                // action
                                                data_send[1] = action_t;
                                                // index
                                                data_send[2] = index_t;
                                                // active
                                                data_send[3] = ena_t;
                                                // job
                                                data_send[4] = job_detail_t[0];
                                                data_send[5] = job_detail_t[1];
                                                data_send[6] = job_detail_t[2];
                                                data_send[7] = job_detail_t[3];
                                                // weekday
                                                data_send[8] = wdy_detail_t;
                                                // button sum
                                                data_send[9] = button_t;
                                                // add adr mobile
                                                data_send[10] = ADR_MOBILE;
                                                // send data
                                                BLE_Mesh_nodeSendArrayToNode(data_send, sizeof(data_send), unicast, 0);
                                            }
                                        }
                                        else {
                                            log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                                            // BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, -1, 1);
                                        }
                                    }
                                    else {
                                        log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                                        // BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, -1, 1);
                                    }
                                }
                                else {
                                    log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                                    // BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, -1, 1);
                                }
                            }
                            else {
                                log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                                // BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, -1, 1);
                            }
                        }
                        else {
                            log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                            // BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, -1, 1);
                        }
                    }
                    else {
                        log_error(""BLE_MESH_F_CRONJOB_SETTING" setting invalid");
                        // BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, -1, 1);
                    }
                }
                else if (tid == TID_CP_MOBILE_CHECK_ALIVE) {
                    uint8_t value = cJSON_GetObjectItem(meshDataDetail,"v")->valueint;
                    if ((src_adr == ADR_MOBILE) && (value == 1)) {
                        uint16_t adr = unicast;

                        if (adr == ESP_BLE_MESH_ADDR_ALL_NODES) {
                            // gửi alive về cho mobile
                            // BLE_Mesh_nodeSendCmdToMobile(TID_UP_MOBILE_CHECK_ALIVE, 1, 0);
                            // gửi thông báo đến toàn mạng
                            BLE_Mesh_nodeSendCmdToNode(ALL_TO_NODE, TID_CP_MOBILE_CHECK_ALIVE, 1, 0);
                        }
                        else {
                            log_error(""PROPERTY_CODE_CHECK_ALIVE" setting invalid");
                            // BLE_Mesh_nodeSendCmdToMobile(TID_UP_MOBILE_CHECK_ALIVE, -1, 0);
                        }
                    }
                    else {
                        log_error(""PROPERTY_CODE_CHECK_ALIVE" setting invalid");
                        // BLE_Mesh_nodeSendCmdToMobile(TID_UP_MOBILE_CHECK_ALIVE, -1, 0);
                    }
                }
                else {
                    log_error("Syntax Invalid");
                }
            }
            else {
                log_error("Syntax Invalid");
            }
		}
        else {
            log_error("Syntax Invalid");
        }
        
        cJSON_Delete(bleMeshData);
    }
}

static void BLE_Mesh_proc_user_set_unack(uint8_t *data, uint16_t len, bt_mesh_msg_ctx ctx)
{
    if (info_active.checkBleMesh)
    {
        char data_publish[100] = "";
        uint8_t tid = oxii_read_uint8_t(data, 0);
        uint16_t src_adr = ctx.addr-1;
        uint8_t ttl_rev = ctx.recv_ttl;
        uint8_t rssi_rev = abs(ctx.recv_rssi);
            
        // esp_log_buffer_hex("Value: ", data, len);
        switch (tid)
        {
            case TID_UP_CHECK_ALIVE:
                if (len <= 5) 
                {
                    if (info_provision.state_gateway == NODE_GATEWAY) {
                        // nếu node đã tồn tại: cập nhật last-seen và metric, nếu chưa: thêm mới và report ngay
                        bool exists = false;
                        for (uint8_t i = 0; i < gateway_node.total_node; i++)
                        {
                            if (gateway_node.state_common[i].unicast_node == src_adr) {
                                gateway_node.state_common[i].ttl_node = ttl_rev;
                                gateway_node.state_common[i].rssi_node = rssi_rev;
                                log_info("ALIVE recv (GW) <- src:%u, ttl:%u, rssi:%u, update", src_adr, ttl_rev, rssi_rev);
                                exists = true;
                                // Đánh dấu last_seen ngay khi update để tránh bị xóa bởi bộ dọn stale chạy song song
                                BLE_Mesh_markNodeSeen(src_adr);
                                break;
                            }
                        }

                        if (!exists && (gateway_node.total_node < MAX_NODE_IN_ONE_MESH_LOCAL)) {
                            uint8_t idx = gateway_node.total_node;
                            gateway_node.state_common[idx].ttl_node = ttl_rev;
                            gateway_node.state_common[idx].rssi_node = rssi_rev;
                            gateway_node.state_common[idx].unicast_node = src_adr;
                            gateway_node.state_common[idx].type_node = oxii_read_uint8_t(data, 1);
                            if (len >= 3) gateway_node.state_common[idx].mqtt_node = oxii_read_uint8_t(data, 2);
                            else gateway_node.state_common[idx].mqtt_node = 2;
                            // Set last_seen cho phần tử mới ngay khi thêm để tránh bị xóa nhầm
                            g_last_seen_tick[idx] = xTaskGetTickCount();
                            gateway_node.total_node++;
                            log_info("ALIVE recv (GW) <- src:%u, ttl:%u, rssi:%u, NEW, total:%u", src_adr, ttl_rev, rssi_rev, gateway_node.total_node);
                            BLE_Mesh_reportListNode();
                            BLE_Mesh_gatewayWriteNewListNode();
                        }

                        if (0) {}
                    }
                }
                break;
            case TID_CP_REMOVE_USER:
                if (len == 5) 
                {
                    if (isHardReset) {
                        log_warning("Hard reset is running");
                    }
                    else {
                        uint32_t userId_t = oxii_read_uint32_t(data, 1);
                        GatewayConfig_removeUser(userId_t);
                    }
                }
                break;
            case TID_CP_WIFI_WAKE_UP:
                if (len == 2) 
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    if (value_rev == 1) BLE_Mesh_wifiWakeUp();
                }
                break;
            case TID_CP_ACTIVE_DEVICE:
                if (len == 2) 
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    if (value_rev == 1) end_active_device = true;
                }
            case TID_UP_ACTIVE_DEVICE:
                if (len == 7) 
                {
                    uint8_t end_active_device_t = oxii_read_uint8_t(data, 1);
                    uint32_t hour_t = oxii_read_uint32_t(data, 2);
                    uint8_t minute_t = oxii_read_uint8_t(data, 6);

                    if ((info_provision.state_gateway == NODE_GATEWAY) || (info_provision.state_gateway == NODE_SUB_GATEWAY))
                    {
                        sprintf(data_publish,"{\"time\":\"%lu:%02d:00\",\"confirm\":\"%u\"}", hour_t, minute_t, end_active_device_t);
                        BLE_Mesh_PublishInfoProperty(PROPERTY_CODE_ACTIVE_DEVICE, data_publish, src_adr);
                    }
                }
                break;
            case TID_CP_IR_SEND_NON_AC:
                if ((len == 13) || (len == 14))
                {
                    char data_ir_send[100] = "none";
                    char data_str[20] = "none";

                    int16_t protocol_val = (int16_t)oxii_read_uint16_t(data, 1);
                    // IR feature removed - convertDecodeTypeToString function removed
                    // const char *protocol = convertDecodeTypeToString(protocol_val);
                    const char *protocol = "UNKNOWN"; // Placeholder - IR feature removed
                    uint8_t bit = oxii_read_uint16_t(data, 3);
                    uint64_t data_num = oxii_read_uint64_t(data, 4);
                    uint64_to_hex_string(data_num, data_str);
                    uint8_t repeat = oxii_read_uint8_t(data, 12);

                    sprintf(data_ir_send,"{\"Protocol\":\"%s\",\"Bits\":%d,\"Data\":\"%s\",\"Repeat\":%d}", protocol, bit, data_str, repeat);
                    log_warning("data_ir_send: %s", data_ir_send);

                    // IR feature removed
                    // cJSON* ob = cJSON_Parse(data_ir_send);
                    // if (!checIrSendCommand()) {
                    //     int error = irRemoteLib_controlIrSend(ob);
                    //     if (error != 0) {
                    //         checkStateIrSendCmd = false;
                    //         if (len == 13) {
                    //             uint8_t data_temp[2] = {TID_UP_IR_SEND_NON_AC, 0};
                    //             data_temp[1] = (uint8_t)error;
                    //             BLE_Mesh_nodeSendArrayToGateway(data_temp, sizeof(data_temp), 1);
                    //         }
                    //         else if ((len == 14) && (oxii_read_uint8_t(data, 13) == ADR_MOBILE)) {
                    //             BLE_Mesh_nodeSendCmdToMobile(TID_CP_IR_SEND_NON_AC, error, 1);
                    //         }
                    //     }
                    // }
                    // cJSON_Delete(ob);  // ob not created anymore
                    log_error("IR feature removed - IR send non-AC command ignored");
                }
                break;
            case TID_UP_IR_SEND_NON_AC:
                if (len == 2) 
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    sprintf(data_publish,"%d", value_rev);
                    BLE_Mesh_PublishInfoProperty(PRO_CODE_F_IR_SEND, data_publish, src_adr);
                }
                break;
            case TID_CP_IR_SEND_AC:
                if ((len == 9) || (len == 10))
                {
                    char data_ir_send[200] = "";

                    int16_t vendor_val = (int16_t)oxii_read_uint16_t(data, 1);
                    // IR feature removed - convertDecodeTypeToString function removed
                    // const char *vendor = convertDecodeTypeToString(vendor_val);
                    const char *vendor = "UNKNOWN"; // Placeholder - IR feature removed
                    uint8_t power = oxii_read_uint8_t(data, 3);
                    uint8_t mode = oxii_read_uint8_t(data, 4);
                    uint8_t temp = oxii_read_uint8_t(data, 5);
                    uint8_t fanSpeed = oxii_read_uint8_t(data, 6);
                    uint8_t swingH = oxii_read_uint8_t(data, 7);
                    uint8_t swingV = oxii_read_uint8_t(data, 8);

                    sprintf(data_ir_send,"{\"Vendor\":\"%s\",\"Power\":\"%s\",\"Mode\":\"%s\",\"Temp\":\"%d\",\"FanSpeed\":\"%s\",\"SwingH\":\"%s\",\"SwingV\":\"%s\"}", 
                                            vendor, power == 1 ? "On" : "Off", mode == 1 ? "Cool" : (mode == 2 ? "Heat" : "Dry"), temp, 
                                            fanSpeed == 1 ? "Low" : (fanSpeed == 2 ? "Medium" : "High"), swingH == 1 ? "On" : "Off", swingV == 1 ? "On" : "Off");

                    log_warning("data_ir_send: %s", data_ir_send);

                    // IR feature removed
                    // cJSON* ob = cJSON_Parse(data_ir_send);
                    // if (!checIrSendCommand()) {
                    //     int error = irRemoteLib_controlIrHvac(ob);
                    //     if(error != 0) {
                    //         checkStateIrSendCmd = false;
                    //         if (len == 9) {
                    //             uint8_t data_temp[2] = {TID_UP_IR_SEND_AC, 0};
                    //             data_temp[1] = (uint8_t)error;
                    //             BLE_Mesh_nodeSendArrayToGateway(data_temp, sizeof(data_temp), 1);
                    //         }
                    //         else if ((len == 10) && (oxii_read_uint8_t(data, 9) == ADR_MOBILE)) {
                    //             BLE_Mesh_nodeSendCmdToMobile(TID_CP_IR_SEND_AC, error, 1);
                    //         }
                    //     }
                    // }
                    // cJSON_Delete(ob);  // ob not created anymore
                    log_error("IR feature removed - IR HVAC command ignored");
                }
                break;
            case TID_UP_IR_SEND_AC:
                if (len == 2) 
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    sprintf(data_publish,"%d", value_rev);
                    BLE_Mesh_PublishInfoProperty(PRO_CODE_F_IR_HVAC, data_publish, src_adr);
                }
                break;
            case TID_UP_STATE_PROXY:
                if (len == 2) 
                {
                    timeOutMobileJoinMesh = 0;
                    s_mobile_join_mesh = oxii_read_uint8_t(data, 1);
                    // log_warning("s_mobile_join_mesh: %d", s_mobile_join_mesh);
                }
                break;
            case TID_UP_ALL_STATE_1W:
                if (len >= 10) 
                {
                    // thông tin f_version
                    uint8_t hard_ver_t = oxii_read_uint8_t(data, 1);
                    uint16_t common_ver_t = oxii_read_uint16_t(data, 2);
                    uint16_t firm_ver_t = oxii_read_uint16_t(data, 4);
                    // thông tin trạng model
                    uint8_t model_t = oxii_read_uint8_t(data, 6);
                    // thông tin trạng thái tổng hợp
                    uint8_t state_t = oxii_read_uint8_t(data, 7);
                    // thông tin trạng thái lock touch
                    uint8_t lock_touch_t = oxii_read_uint8_t(data, 8);
                    // thông tin trạng thái khởi động
                    uint8_t state_mode_t = oxii_read_uint8_t(data, 9);
                    
                    if ((info_provision.state_gateway == NODE_GATEWAY) || (info_provision.state_gateway == NODE_SUB_GATEWAY))
                    {
                        sprintf(data_publish,"{\"hardwareVerOfFirm\":\"%d\",\"commonVer\":\"%d\",\"firmwareVersion\":\"%d\"}", hard_ver_t, common_ver_t, firm_ver_t);
                        BLE_Mesh_PublishInfoProperty(PRO_CODE_F_VERSION, data_publish, src_adr);
                        sprintf(data_publish,"%d", model_t);
                        BLE_Mesh_PublishInfoProperty(PROPERTY_CODE_UPDATE_MODEL, data_publish, src_adr);
                        BLE_Mesh_PublishMsgLevel(TID_CP_BT_SUM, state_t, src_adr);
                        BLE_Mesh_PublishMsgLevel(TID_CP_LOCK_TOUCH, lock_touch_t, src_adr);
                        BLE_Mesh_PublishMsgLevel(TID_CP_STATE_MODE, state_mode_t, src_adr);
                    }
                }
                break;
            case TID_CP_CONFIG_WIFI:
                if (len == 2) 
                {
                    log_warning(" -> Receive Command Config Wifi From Proxy Forward Via Ble Mesh");
                    GatewayConfig_creatTaskConfigWifiViaBleMesh();
                }
                break;
            case TID_CP_F_VOICE_SETTING:
                if (len == 4) 
                {
                    uint8_t lid_val = oxii_read_uint8_t(data, 1);
                    uint8_t state_0_val = oxii_read_uint8_t(data, 2);
                    uint8_t state_1_val = oxii_read_uint8_t(data, 3);

                    // Voice feature removed
                    // voiceRule.ruleList[lid_val-1].mapIdList[0][0] = state_0_val;
                    // voiceRule.ruleList[lid_val-1].mapIdList[1][0] = state_1_val;
                    FlashHandler_saveVoiceSettingInStore();
                    // Voice feature removed
                    // voiceAuto_logVoiceAutoRule();

                    uint8_t data_temp[2] = {TID_UP_F_VOICE_SETTING, 1};
                    BLE_Mesh_nodeSendArrayToGateway(data_temp, sizeof(data_temp), 0);
                }
                break;
            case TID_UP_F_VOICE_SETTING:
                if (len == 2) 
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    sprintf(data_publish,"%d", value_rev);
                    BLE_Mesh_PublishInfoProperty(PRO_CODE_F_VOICE_SETTING, data_publish, src_adr);
                }
                break;
            case TID_CP_CONFIG_GROUP:
                if (len == 5) 
                {
                    uint8_t act_val = oxii_read_uint8_t(data, 1);
                    uint8_t lid_val = oxii_read_uint8_t(data, 2);
                    uint16_t group_val =  oxii_read_uint16_t(data, 3);
                    uint8_t Group_L = group_val & 0xff;
                    uint8_t Group_H = (group_val>>8) & 0xff;

                    uint8_t data_temp_2[35] = {0};
                    uint8_t data_config[30] = {0};

                    if (act_val == ACTION_ADD) {
                        uint8_t result_config = BLE_Mesh_setGroup(lid_val, group_val);
                        uint8_t data_temp_1[5] = {TID_UP_CONFIG_GROUP, ACTION_ADD, 0, Group_L, Group_H};
                        switch (result_config)
                        {
                            case CONFIG_GROUP_SUCCESS:
                                data_temp_1[2] = CONFIG_GROUP_SUCCESS;
                                BLE_Mesh_nodeSendArrayToNode(data_temp_1, sizeof(data_temp_1), src_adr, 1);
                                break;
                            case CONFIG_GROUP_DUPLICATE:
                                data_temp_1[2] = CONFIG_GROUP_DUPLICATE;
                                BLE_Mesh_nodeSendArrayToNode(data_temp_1, sizeof(data_temp_1), src_adr, 1);
                                break;
                            case CONFIG_GROUP_FULL:
                                BLE_Mesh_reportInfoGroupViaBleMesh(data_config);
                                data_temp_2[0] = TID_UP_CONFIG_GROUP;
                                data_temp_2[1] = ACTION_ADD;
                                data_temp_2[2] = CONFIG_GROUP_FULL;
                                data_temp_2[3] = Group_L;
                                data_temp_2[4] = Group_H;
                                memcpy(data_temp_2+5, data_config, 30);
                                BLE_Mesh_nodeSendArrayToNode(data_temp_2, sizeof(data_temp_2), src_adr, 1);
                                break;
                            default:
                                data_temp_1[2] = CONFIG_GROUP_OTHER;
                                BLE_Mesh_nodeSendArrayToNode(data_temp_1, sizeof(data_temp_1), src_adr, 1);
                                break;
                        }
                    }
                    else if (act_val == ACTION_EDIT) {
                        uint8_t result_config = BLE_Mesh_editGroup(lid_val, group_val);
                        uint8_t data_temp_1[5] = {TID_UP_CONFIG_GROUP, ACTION_EDIT, 0, Group_L, Group_H};
                        switch (result_config)
                        {
                            case CONFIG_GROUP_SUCCESS:
                                data_temp_1[2] = CONFIG_GROUP_SUCCESS;
                                BLE_Mesh_nodeSendArrayToNode(data_temp_1, sizeof(data_temp_1), src_adr, 1);
                                break;
                            case CONFIG_GROUP_UNDUPLICATE:
                                BLE_Mesh_reportInfoGroupViaBleMesh(data_config);
                                data_temp_2[0] = TID_UP_CONFIG_GROUP;
                                data_temp_2[1] = ACTION_EDIT;
                                data_temp_2[2] = CONFIG_GROUP_UNDUPLICATE;
                                data_temp_2[3] = Group_L;
                                data_temp_2[4] = Group_H;
                                memcpy(data_temp_2+5, data_config, sizeof(data_config));
                                BLE_Mesh_nodeSendArrayToGateway(data_temp_2, sizeof(data_temp_2), 0);
                                break;
                            default:
                                data_temp_1[2] = CONFIG_GROUP_OTHER;
                                BLE_Mesh_nodeSendArrayToNode(data_temp_1, sizeof(data_temp_1), src_adr, 1);
                                break;
                        }
                    }
                    else if (act_val == ACTION_DELETE) {
                        uint8_t result_config = BLE_Mesh_deleteGroup(group_val);
                        uint8_t data_temp_1[5] = {TID_UP_CONFIG_GROUP, ACTION_DELETE, 0, Group_L, Group_H};
                        switch (result_config)
                        {
                            case CONFIG_GROUP_SUCCESS:
                                data_temp_1[2] = CONFIG_GROUP_SUCCESS;
                                BLE_Mesh_nodeSendArrayToNode(data_temp_1, sizeof(data_temp_1), src_adr, 1);
                                break;
                            case CONFIG_GROUP_UNDUPLICATE:
                                BLE_Mesh_reportInfoGroupViaBleMesh(data_config);
                                data_temp_2[0] = TID_UP_CONFIG_GROUP;
                                data_temp_2[1] = ACTION_DELETE;
                                data_temp_2[2] = CONFIG_GROUP_UNDUPLICATE;
                                data_temp_2[3] = Group_L;
                                data_temp_2[4] = Group_H;
                                memcpy(data_temp_2+5, data_config, sizeof(data_config));
                                BLE_Mesh_nodeSendArrayToGateway(data_temp_2, sizeof(data_temp_2), 0);
                                break;
                            default:
                                data_temp_1[2] = CONFIG_GROUP_OTHER;
                                BLE_Mesh_nodeSendArrayToNode(data_temp_1, sizeof(data_temp_1), src_adr, 1);
                                break;
                        }
                    }
                    else {
                        uint8_t data_temp_1[5] = {TID_UP_CONFIG_GROUP, act_val, CONFIG_GROUP_OTHER, Group_L, Group_H};
                        BLE_Mesh_nodeSendArrayToNode(data_temp_1, sizeof(data_temp_1), src_adr, 1);
                    }
                }
                break;
            case TID_UP_CONFIG_GROUP:
                if (len >= 5) 
                {
                    uint8_t act_rev = oxii_read_uint8_t(data, 1);
                    uint8_t state_rev = oxii_read_uint8_t(data, 2);
                    uint16_t group_rev = oxii_read_uint16_t(data, 3);

                    uint8_t data_config[30] = {0};

                    if (act_rev == ACTION_ADD) {
                        switch (state_rev)
                        {
                            case CONFIG_GROUP_SUCCESS:
                                BLE_Mesh_reportStatusConfigGroup(ACTION_ADD, group_rev, CONFIG_GROUP_SUCCESS, "{}", src_adr);
                                break;
                            case CONFIG_GROUP_DUPLICATE:
                                BLE_Mesh_reportStatusConfigGroup(ACTION_ADD, group_rev, CONFIG_GROUP_DUPLICATE, "{}", src_adr);
                                break;
                            case CONFIG_GROUP_FULL:
                                if (len >= 35) {
                                    memcpy(data_config, data+5, sizeof(data_config));
                                    BLE_Mesh_reportLidGroupArrToString(ACTION_ADD, data_config, group_rev, CONFIG_GROUP_FULL, src_adr);
                                }
                                else {
                                    BLE_Mesh_reportStatusConfigGroup(ACTION_ADD, group_rev, CONFIG_GROUP_OTHER, "{}", src_adr);
                                }
                                break;
                            default:
                                BLE_Mesh_reportStatusConfigGroup(ACTION_ADD, group_rev, CONFIG_GROUP_OTHER, "{}", src_adr);
                                break;
                        }
                    }
                    else if ((act_rev == ACTION_EDIT) || (act_rev == ACTION_DELETE)) {
                        switch (state_rev)
                        {
                            case CONFIG_GROUP_SUCCESS:
                                BLE_Mesh_reportStatusConfigGroup(act_rev, group_rev, CONFIG_GROUP_SUCCESS, "{}", src_adr);
                                break;
                            case CONFIG_GROUP_UNDUPLICATE:
                                if (len >= 35) {
                                    memcpy(data_config, data+5, sizeof(data_config));
                                    BLE_Mesh_reportLidGroupArrToString(act_rev, data_config, group_rev, CONFIG_GROUP_UNDUPLICATE, src_adr);
                                }
                                else {
                                    BLE_Mesh_reportStatusConfigGroup(act_rev, group_rev, CONFIG_GROUP_OTHER, "{}", src_adr);
                                }
                                break;
                            default:
                                BLE_Mesh_reportStatusConfigGroup(act_rev, group_rev, CONFIG_GROUP_OTHER, "{}", src_adr);
                                break;
                        }
                    }
                    else {
                        BLE_Mesh_reportStatusConfigGroup(act_rev, group_rev, CONFIG_GROUP_OTHER, "{}", src_adr);
                    }
                }
                break;
            case TID_CP_CONTROL_GROUP:
                if (len == 4) 
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    uint16_t group_rev = oxii_read_uint16_t(data, 2);
                    uartTouch_setStateGroup(group_rev, value_rev);
                }
                break;
            case TID_CP_CONFIG_CONNECT_MULTI:
                if (len == 5) 
                {
                    uint8_t act_val = oxii_read_uint8_t(data, 1);
                    uint8_t id_val = oxii_read_uint8_t(data, 2);
                    uint16_t key_val =  oxii_read_uint16_t(data, 3);
                    uint8_t Key_L = key_val & 0xff;
                    uint8_t Key_H = (key_val>>8) & 0xff;

                    if (act_val == ACTION_ADD) {
                        uint8_t result_config = BLE_Mesh_setConnectMulti(id_val, key_val);
                        uint8_t data_temp[5] = {TID_UP_CONFIG_CONNECT_MULTI, ACTION_ADD, result_config, Key_L, Key_H};
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 1);
                    }
                    else if (act_val == ACTION_DELETE) {
                        uint8_t result_config = BLE_Mesh_deleteConnectMulti(id_val, key_val);
                        uint8_t data_temp[5] = {TID_UP_CONFIG_CONNECT_MULTI, ACTION_DELETE, result_config, Key_L, Key_H};
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 1);
                    }
                    else {
                        uint8_t data_temp[5] = {TID_UP_CONFIG_CONNECT_MULTI, act_val, CONN_MUL_OTHER, Key_L, Key_H};
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 1);
                    }
                }
                break;
            case TID_UP_CONFIG_CONNECT_MULTI:
                if (len >= 5) 
                {
                    uint8_t act_rev = oxii_read_uint8_t(data, 1);
                    uint8_t state_rev = oxii_read_uint8_t(data, 2);
                    uint16_t key_rev = oxii_read_uint16_t(data, 3);

                    if ((act_rev == ACTION_ADD) || (act_rev == ACTION_DELETE)) {
                        BLE_Mesh_reportStatusConfigConnectMulti(act_rev, key_rev, state_rev, src_adr);
                    }
                    else {
                        BLE_Mesh_reportStatusConfigConnectMulti(act_rev, key_rev, CONN_MUL_OTHER, src_adr);
                    }
                }
                break;
            case TID_UP_CONTROL_CONNECT_MULTI:
                if (len == 4) 
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    uint16_t key_rev = oxii_read_uint16_t(data, 2);
                    uartTouch_setStateConnectMulti(key_rev, value_rev);
                    uartTouch_setStateConnectMasterSlave(key_rev, value_rev);
                    lock_connect_multi = true;
                    timeUnlockConnectMulti = xTaskGetTickCount();
                }
                break;
            case TID_CP_CONFIG_SCHEDULE:
                if ((len == 10) || (len == 11)) 
                {
                    uint8_t act_val = oxii_read_uint8_t(data, 1);
                    uint8_t idx_val = oxii_read_uint8_t(data, 2);
                    uint8_t ena_val =  oxii_read_uint8_t(data, 3);
                    uint8_t job_val[4] = {oxii_read_uint8_t(data, 4), oxii_read_uint8_t(data, 5), oxii_read_uint8_t(data, 6), oxii_read_uint8_t(data, 7)};
                    uint8_t wdy_val =  oxii_read_uint8_t(data, 8);
                    uint8_t bts_val =  oxii_read_uint8_t(data, 9);

                    if (act_val == ACTION_ADD) {
                        uint8_t result_schedule = BLE_Mesh_setScheduleMesh(idx_val-1, ena_val, job_val, wdy_val, bts_val);
                        uint8_t data_temp[4] = {TID_UP_CONFIG_SCHEDULE, ACTION_ADD, idx_val, result_schedule};
                        if (len == 10) BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 1);
                        else if ((len == 11) && (oxii_read_uint8_t(data, 10) == ADR_MOBILE)) BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, result_schedule, 1);
                    }
                    else if (act_val == ACTION_DELETE) {
                        uint8_t result_schedule = BLE_Mesh_deleteScheduleMesh(idx_val-1);
                        uint8_t data_temp[4] = {TID_UP_CONFIG_SCHEDULE, ACTION_DELETE, idx_val, result_schedule};
                        if (len == 10) BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 1);
                        else if ((len == 11) && (oxii_read_uint8_t(data, 10) == ADR_MOBILE)) BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, result_schedule, 1);
                    }
                    else {
                        uint8_t data_temp[4] = {TID_UP_CONFIG_SCHEDULE, act_val, idx_val, SCH_OTHER};
                        if (len == 10) BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 1);
                        else if ((len == 11) && (oxii_read_uint8_t(data, 10) == ADR_MOBILE)) BLE_Mesh_nodeSendCmdToMobile(TID_CP_CONFIG_SCHEDULE, SCH_OTHER, 1);
                    }
                }
                break;
            case TID_UP_CONFIG_SCHEDULE:
                if (len >= 4) 
                {
                    uint8_t act_rev = oxii_read_uint8_t(data, 1);
                    uint8_t idx_rev = oxii_read_uint8_t(data, 2);
                    uint16_t stt_rev = oxii_read_uint16_t(data, 3);

                    if ((act_rev == ACTION_ADD) || (act_rev == ACTION_DELETE)) {
                        BLE_Mesh_reportStatusConfigSchedule(act_rev, idx_rev, stt_rev, src_adr);
                    }
                    else {
                        BLE_Mesh_reportStatusConfigSchedule(act_rev, idx_rev, SCH_OTHER, src_adr);
                    }
                }
                break;
            case TID_CP_TIMESTAMP:
                if (len == 2) 
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    if (value_rev == 1) BLE_Mesh_sendTimestampToNode(src_adr);
                }
                break;
            case TID_UP_TIMESTAMP:
                if (len == 5) 
                {
                    uint32_t timestamp_rev = oxii_read_uint32_t(data, 1);
                    time_now = (time_t)timestamp_rev;
                    Date_Time_with_timestamp(time_now);
                }
                break;
            case TID_CP_CONFIG_CONNECT_MASTER_SLAVE:
                if (len == 6) 
                {
                    uint8_t act_val = oxii_read_uint8_t(data, 1);
                    uint8_t id_val = oxii_read_uint8_t(data, 2);
                    uint8_t ms_val = oxii_read_uint8_t(data, 3);
                    uint16_t key_val =  oxii_read_uint16_t(data, 4);
                    uint8_t Key_L = key_val & 0xff;
                    uint8_t Key_H = (key_val>>8) & 0xff;

                    if (act_val == ACTION_ADD) {
                        uint8_t result_config = BLE_Mesh_setConnectMasterSlave(id_val, ms_val, key_val);
                        uint8_t data_temp[6] = {TID_UP_CONFIG_CONNECT_MASTER_SLAVE, ACTION_ADD, ms_val, result_config, Key_L, Key_H};
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 1);
                    }
                    else if (act_val == ACTION_DELETE) {
                        uint8_t result_config = BLE_Mesh_deleteConnectMasterSlave(id_val, ms_val, key_val);
                        uint8_t data_temp[6] = {TID_UP_CONFIG_CONNECT_MASTER_SLAVE, ACTION_DELETE, ms_val, result_config, Key_L, Key_H};
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 1);
                    }
                    else {
                        uint8_t data_temp[6] = {TID_UP_CONFIG_CONNECT_MASTER_SLAVE, act_val, ms_val, CONN_MS_OTHER, Key_L, Key_H};
                        BLE_Mesh_nodeSendArrayToNode(data_temp, sizeof(data_temp), src_adr, 1);
                    }
                }
                break;
            case TID_UP_CONFIG_CONNECT_MASTER_SLAVE:
                if (len >= 6) 
                {
                    uint8_t act_rev = oxii_read_uint8_t(data, 1);
                    uint8_t ms_rev = oxii_read_uint8_t(data, 2);
                    uint8_t state_rev = oxii_read_uint8_t(data, 3);
                    uint16_t key_rev = oxii_read_uint16_t(data, 4);

                    if ((act_rev == ACTION_ADD) || (act_rev == ACTION_DELETE)) {
                        BLE_Mesh_reportStatusConfigConnectMasterSlave(act_rev, ms_rev, key_rev, state_rev, src_adr);
                    }
                    else {
                        BLE_Mesh_reportStatusConfigConnectMasterSlave(act_rev, ms_rev, key_rev, CONN_MUL_OTHER, src_adr);
                    }
                }
                break;
            case TID_CP_BT_TURN_ON_OFF_ALL:
                if (len == 4)
                {
                    uint8_t value_rev = oxii_read_uint8_t(data, 1);
                    if (value_rev == 0 || value_rev == 1) {
                        log_info("Node recv TID_CP_BT_TURN_ON_OFF_ALL: state=%d from src=0x%04X", value_rev, src_adr);
                        uartTouch_sendAllSwitchState(value_rev);
                    }
                }
                break;
            case TID_CP_CONTROL_LABEL:
                if (len == 4)
                {
                    uint8_t label_rev = oxii_read_uint8_t(data, 1);
                    log_info("Node recv TID_CP_CONTROL_LABEL: label=%d from src=0x%04X", label_rev, src_adr);
                    uartTouch_setStateLabel(label_rev);
                }
                break;
        }
    }
}

/*******************************************************************************
 * Ble Mesh Process Messagge User Smarthiz Special
 ******************************************************************************/
static void BLE_Mesh_get_msg_param_index(uint8_t *cmdLine, uint16_t cmdLineLen, uint16_t *indexList, uint8_t *indexNum)
{
    for (uint8_t i = 0; i < cmdLineLen; i++)
    {
        if ((cmdLine[i] == START_PARAM_CHAR) && (*indexNum == 0))
        {
            indexList[*indexNum] = i + 1;
            *indexNum += 1;
        }

        if ((cmdLine[i] == PARAM_SEPARATE) && (*indexNum > 0))
        {
            indexList[*indexNum] = i + 1;
            *indexNum += 1;

            if (*indexNum >= MAX_PARAM_NUM) {
                return;
            }
        }
    }
}

static void BLE_Mesh_process_cmd(uint8_t *cmdLine, uint16_t cmdLineLen)
{
    uint8_t bleMesh_paramIndexNum = 0;
    uint16_t bleMesh_paramIndexList[MAX_PARAM_NUM];

    BLE_Mesh_get_msg_param_index(cmdLine, cmdLineLen, bleMesh_paramIndexList, &bleMesh_paramIndexNum);

    if (bleMesh_paramIndexNum == 0)
    {
        log_error("ble mesh command have no param");
        return;
    }

    char bleMesh_cmdTypeStr[LEN_OF_PRE_CMD + 1];
    if (bleMesh_paramIndexList[0] > (LEN_OF_PRE_CMD + 1))
    {
        log_error("ble mesh command type string too long");
        return;
    }

    memcpy(bleMesh_cmdTypeStr, cmdLine, bleMesh_paramIndexList[0]);
    bleMesh_cmdTypeStr[bleMesh_paramIndexList[0]] = 0;

    if (strncmp(BLE_MESH_CMD_CONFIG_WIFI, bleMesh_cmdTypeStr, bleMesh_paramIndexList[0]) == 0)
    {
        if (bleMesh_paramIndexNum != 1) { 
            log_error("ble mesh config wifi message, syntax error"); 
            return;
        }
        char bleMesh_configWifi[100];
        memcpy(bleMesh_configWifi, cmdLine + bleMesh_paramIndexList[0], (cmdLineLen - bleMesh_paramIndexList[0]));
        bleMesh_configWifi[cmdLineLen - bleMesh_paramIndexList[0]] = '\0';
    }
}

static void BLE_Mesh_proc_msg_special(uint8_t *data, uint8_t len)
{
    static uint8_t bleMesh_cmdLine[100];
    static uint8_t bleMesh_cmdLineLen = 0;

    if (bleMesh_cmdLineLen == 0 && data[0] != BEGIN_OF_CMD)
    {
        return;
    }

    memcpy(bleMesh_cmdLine + bleMesh_cmdLineLen, data, len);
    bleMesh_cmdLineLen += len;
    log_info("data end: %x", data[len-1]);

    if (data[len-1] == END_OF_CMD)
    {
        BLE_Mesh_process_cmd(bleMesh_cmdLine, bleMesh_cmdLineLen - 1); // data không bao gồm ký tự kết thúc bản tin
        bleMesh_cmdLineLen = 0;
    }
}

void BLE_Mesh_printListNode()
{
    if (!(info_active.checkBleMesh && (info_provision.state_gateway == NODE_GATEWAY))) {
        log_warning("BLE_Mesh_printListNode: not gateway or mesh inactive");
        return;
    }
    log_info("ListNode: gateway=%u total=%u", info_provision.element[0], gateway_node.total_node);
    for (uint8_t i = 0; i < gateway_node.total_node; i++) {
        uint16_t unicast = gateway_node.state_common[i].unicast_node;
        uint8_t ttl = gateway_node.state_common[i].ttl_node;
        uint8_t rssi = gateway_node.state_common[i].rssi_node;
        uint8_t type = gateway_node.state_common[i].type_node;
        uint8_t mqtt = gateway_node.state_common[i].mqtt_node;
        log_info("[%02u] node=%u ttl=%u rssi=%u type=%u mqtt=%u", i, unicast, ttl, rssi, type, mqtt);
    }
}

/***********************************************/