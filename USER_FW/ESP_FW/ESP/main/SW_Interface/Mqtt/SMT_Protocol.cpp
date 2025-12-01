/**
 ******************************************************************************
 * @file    SMT_Protocol.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "SMT_Protocol.h"
#include "OutputControl.h"
#include "DateTime.h"
#include "MqttHandler.h"
#include "OTA_http.h"
#include "HTG_Utility.h"
#include "MqttHandler.h"
#include "HttpHandler.h"
#include "FlashHandler.h"
#include "BLE_handler.h"
#include "UartTouch.h"
#include "myCronJob.h"
#include "wifi_repeater.h"
#include "gateway_config.h"
#include "timeCheck.h"
#include "WatchDog.h"
#include "BLE_Mesh_flash.h"
#include "BLE_Mesh_handler.h"
#include "BLE_lock_client.h"
#include <ctype.h>
#include <esp_random.h>
#include <inttypes.h>
#include <time.h>
#include "tsm12.h"
#include "et6034a.h"   // LED driver
#include "hc595.h"     // Relay driver
#include "FlashHandler.h"  // Flash save/load

// Forward declarations removed - lock control now handled via control/config topics

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "SMT_Protocol"

#ifndef DISABLE_LOG_ALL
#define SMT_PROTOCOL_LOG_INFO_ON
#endif

#ifdef SMT_PROTOCOL_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

#define EVT_CONTROL_PROPERTY 	"CP"
#define EVT_UPDATE_FIRMWARE 	"UF"
#define EVT_CHECK_CONNECT 		"CC"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool begin_active_device, end_active_device;
extern bool needCheckVersionEspOta;
extern bool isHardReset;
extern bool checkStateIrSendCmd;
extern bool g_mqttHaveNewCertificate;
extern char topic_filter[4][30];
extern char g_product_Id[PRODUCT_ID_LEN];
// Voice feature removed - ra_mcu_firm was in BLD_mcuVoice.cpp
// extern uint16_t ra_mcu_firm;
extern "C" { static uint16_t ra_mcu_firm = 0; } // Stub variable - Voice feature removed
extern uint16_t msp_mcu_firm;
extern info_repeater_t info_repeater;
extern ble_mesh_info_active info_active;
extern ble_mesh_info_provision info_provision;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool s_taskUpdateFirmware = false;
bool checkStateOtaEsp = false , checkStateOtaRa = false, checkStateOtaMsp = false;
char *linkFileEsp = NULL, *linkFileRa = NULL, *linkFileMsp = NULL;
char *valueMd5Esp = NULL, *valueMd5Ra = NULL, *valueMd5Msp = NULL;
uint16_t lenCert = 0;
uint16_t lenKey = 0;
versionFwOld versionFwOld_t = {0, 0, 0, -1};
confirmEndOta confirmEndOta_t;
mqtt_certKey_t *pMqttCertKey = NULL;

// Variables for lock control from MQTT topics
typedef enum {
	LOCK_CMD_NONE = 0,
	LOCK_CMD_UNLOCK,
	LOCK_CMD_ADD_PASSWORD,
	LOCK_CMD_ADD_CARD,
	LOCK_CMD_DELETE_PASSWORD
} lock_command_type_t;

// Parameter structures for different command types
typedef struct {
			int unlock_action;  // 0 = close, 1 = open
} lock_unlock_params_t;

typedef struct {
			char password[7];
			uint32_t valid_from;
			uint32_t valid_to;
			uint32_t key_id;  // Key ID from MQTT or 0 if not provided (will use random)
} lock_password_params_t;

typedef struct {
			int card_action;  // 0 = delete, 1 = add
} lock_card_params_t;

typedef struct {
			uint32_t key_id;  // Key ID to delete
			uint8_t key_type; // Key type (1=password, 2=card, 3=fingerprint, etc.)
} lock_delete_password_params_t;

// Main command structure for pending MQTT lock commands
typedef struct {
	uint8_t mac[6];
	uint8_t secret_key[16];
	lock_command_type_t command_type;
	char lock_name[33];  // Device name from BLE scan (max 32 chars + null terminator)
	union {
		lock_unlock_params_t unlock;
		lock_password_params_t password;
		lock_card_params_t card;
		lock_delete_password_params_t delete_password;
	} params;
	bool is_valid;
} lock_mqtt_command_t;

static lock_mqtt_command_t pending_lock_command = {0};

// Forward declarations
static void lock_scan_result_handler(esp_ble_gap_cb_param_t *scan_result);
static void execute_lock_command_task(void *pvParameters);

/*******************************************************************************
 * Helper function: Check if we're already processing the same MAC
 * Returns: true if we're connected, connecting, or scanning for the same MAC
 ******************************************************************************/
static bool is_already_processing_same_mac(const uint8_t *target_mac)
{
	ble_lock_state_t current_state = BLE_LockClient_getState();
	
	// Check if connected to the same MAC
	if (current_state == BLE_LOCK_STATE_CONNECTED) {
		uint8_t connected_mac[6] = {0};
		if (BLE_LockClient_getConnectedMac(connected_mac)) {
			if (memcmp(connected_mac, target_mac, 6) == 0) {
				return true;
			}
		}
	}
	
	// Check if connecting to the same MAC
	if (current_state == BLE_LOCK_STATE_CONNECTING) {
		uint8_t connected_mac[6] = {0};
		if (BLE_LockClient_getConnectedMac(connected_mac)) {
			if (memcmp(connected_mac, target_mac, 6) == 0) {
				return true;
			}
		}
	}
	
	// Check if scanning for the same MAC (pending command exists with same MAC)
	if (BLE_isScanning() && pending_lock_command.is_valid) {
		if (memcmp(pending_lock_command.mac, target_mac, 6) == 0) {
			return true;
		}
	}
	
	return false;
}

/*******************************************************************************
 * Helper function: Check if we need to switch to a different lock
 * Returns: true if we need to disconnect and reconnect to a different MAC
 ******************************************************************************/
static bool need_to_switch_lock(const uint8_t *target_mac)
{
	ble_lock_state_t current_state = BLE_LockClient_getState();
	
	// If not connected, no need to switch
	if (current_state != BLE_LOCK_STATE_CONNECTED && 
	    current_state != BLE_LOCK_STATE_CONNECTING) {
		return false;
	}
	
	// Get currently connected MAC
	uint8_t connected_mac[6] = {0};
	if (!BLE_LockClient_getConnectedMac(connected_mac)) {
		// Can't get MAC, assume we need to switch
		return true;
	}
	
	// Compare MACs
	if (memcmp(connected_mac, target_mac, 6) == 0) {
		// Same MAC, no need to switch
		return false;
	}
	
	// Different MAC, need to switch
	return true;
}

/*******************************************************************************
 * Helper function: Disconnect from current lock and cleanup
 * This ensures clean state before connecting to a new lock
 ******************************************************************************/
static void disconnect_current_lock(void)
{
	ble_lock_state_t current_state = BLE_LockClient_getState();
	
	// Step 1: Stop any ongoing scan FIRST (before disconnect)
	// This prevents memory issues from scan results being processed during disconnect
	if (BLE_isScanning()) {
		log_info("Control topic: Stopping existing scan before switching locks...");
		BLE_stopScanning();
		
		// Wait for scan to fully stop - BLE stack needs time to cleanup
		// Retry checking if scan is stopped
		int retry_count = 0;
		const int max_wait_retries = 10;  // Wait up to 1 second
		while (BLE_isScanning() && retry_count < max_wait_retries) {
			vTaskDelay(100 / portTICK_PERIOD_MS);
			retry_count++;
		}
		
		if (BLE_isScanning()) {
			log_warning("Control topic: Scan still running after stop attempt, continuing anyway...");
		} else {
			log_info("Control topic: Scan stopped successfully");
		}
		
		// Additional delay to ensure BLE stack cleanup completes
		vTaskDelay(300 / portTICK_PERIOD_MS);
	}
	
	// Step 2: Disconnect from current lock
	if (current_state == BLE_LOCK_STATE_CONNECTED || 
	    current_state == BLE_LOCK_STATE_CONNECTING) {
		log_info("Control topic: Disconnecting from current lock before switching...");
		BLE_LockClient_disconnect();
		
		// Wait for disconnect to complete
		vTaskDelay(500 / portTICK_PERIOD_MS);
	}
	
	// Step 3: Clear any pending commands from previous lock
	pending_lock_command.is_valid = false;
	
	log_info("Control topic: Cleanup completed, ready for new lock");
}

/*******************************************************************************
 * Helper function: Prepare to scan and connect to a new lock
 * Sets up the scan callback and starts scanning for target MAC
 ******************************************************************************/
static esp_err_t prepare_scan_for_lock(const uint8_t *target_mac, const uint8_t *secret_key, 
                                       lock_command_type_t command_type, void *command_params)
{
	log_info("Control topic: Target lock MAC=%02X:%02X:%02X:%02X:%02X:%02X",
	         target_mac[0], target_mac[1], target_mac[2], 
	         target_mac[3], target_mac[4], target_mac[5]);
	
	// Check if already scanning for the same MAC
	// If so, just update pending command and return (don't restart scan)
	if (BLE_isScanning() && pending_lock_command.is_valid) {
		if (memcmp(pending_lock_command.mac, target_mac, 6) == 0) {
			log_info("Control topic: Already scanning for same MAC, updating pending command only");
			
			// Update pending command with new parameters
			memcpy(pending_lock_command.mac, target_mac, 6);
			memcpy(pending_lock_command.secret_key, secret_key, 16);
			pending_lock_command.command_type = command_type;
			pending_lock_command.is_valid = true;
			
			// Copy command-specific parameters
			if (command_type == LOCK_CMD_UNLOCK) {
				lock_unlock_params_t *unlock_params = (lock_unlock_params_t *)command_params;
				pending_lock_command.params.unlock.unlock_action = unlock_params->unlock_action;
			} else if (command_type == LOCK_CMD_ADD_PASSWORD) {
				lock_password_params_t *pass_params = (lock_password_params_t *)command_params;
				strncpy(pending_lock_command.params.password.password, pass_params->password, 6);
				pending_lock_command.params.password.password[6] = '\0';
				pending_lock_command.params.password.valid_from = pass_params->valid_from;
				pending_lock_command.params.password.valid_to = pass_params->valid_to;
				pending_lock_command.params.password.key_id = pass_params->key_id;
			} else if (command_type == LOCK_CMD_DELETE_PASSWORD) {
				lock_delete_password_params_t *del_params = (lock_delete_password_params_t *)command_params;
				pending_lock_command.params.delete_password.key_id = del_params->key_id;
				pending_lock_command.params.delete_password.key_type = del_params->key_type;
			} else if (command_type == LOCK_CMD_ADD_CARD) {
				lock_card_params_t *card_params = (lock_card_params_t *)command_params;
				pending_lock_command.params.card.card_action = card_params->card_action;
			}
			
			return ESP_OK;
		}
	}
	
	// Save command to pending - will execute after connection
	memcpy(pending_lock_command.mac, target_mac, 6);
	memcpy(pending_lock_command.secret_key, secret_key, 16);
	pending_lock_command.command_type = command_type;
	pending_lock_command.is_valid = true;
	
	// Copy command-specific parameters
	if (command_type == LOCK_CMD_UNLOCK) {
		lock_unlock_params_t *unlock_params = (lock_unlock_params_t *)command_params;
		pending_lock_command.params.unlock.unlock_action = unlock_params->unlock_action;
	} else if (command_type == LOCK_CMD_ADD_PASSWORD) {
		lock_password_params_t *pass_params = (lock_password_params_t *)command_params;
		strncpy(pending_lock_command.params.password.password, pass_params->password, 6);
		pending_lock_command.params.password.password[6] = '\0';
		pending_lock_command.params.password.valid_from = pass_params->valid_from;
		pending_lock_command.params.password.valid_to = pass_params->valid_to;
		pending_lock_command.params.password.key_id = pass_params->key_id;
	} else if (command_type == LOCK_CMD_DELETE_PASSWORD) {
		lock_delete_password_params_t *del_params = (lock_delete_password_params_t *)command_params;
		pending_lock_command.params.delete_password.key_id = del_params->key_id;
		pending_lock_command.params.delete_password.key_type = del_params->key_type;
	} else if (command_type == LOCK_CMD_ADD_CARD) {
		lock_card_params_t *card_params = (lock_card_params_t *)command_params;
		pending_lock_command.params.card.card_action = card_params->card_action;
	}
	
	// Ensure scan is stopped before starting new scan (only if scanning for different MAC)
	// This prevents memory issues and ensures clean state
	if (BLE_isScanning()) {
		log_info("Control topic: Stopping existing scan (different MAC) before starting new scan...");
		BLE_stopScanning();
		
		// Wait for scan to fully stop
		int retry_count = 0;
		const int max_wait_retries = 10;  // Wait up to 1 second
		while (BLE_isScanning() && retry_count < max_wait_retries) {
			vTaskDelay(100 / portTICK_PERIOD_MS);
			retry_count++;
		}
		
		if (BLE_isScanning()) {
			log_error("Control topic: Failed to stop existing scan, cannot start new scan");
			return ESP_ERR_INVALID_STATE;
		}
		
		// Additional delay to ensure BLE stack cleanup completes
		vTaskDelay(200 / portTICK_PERIOD_MS);
	}
	
	// Set scan callback to handle lock discovery
	BLE_setScanResultCallback(lock_scan_result_handler);
	
	// Start scanning for the target MAC
	BLE_startScanning(10);  // Scan for 10 seconds
	log_info("Control topic: BLE scan started, looking for target lock...");
	
	// Create task to handle timeout
	xTaskCreate(execute_lock_command_task, "exec_lock_cmd", 4096, NULL, 5, NULL);
	
	return ESP_OK;
}

/*******************************************************************************
 * Scan handler for lock control from MQTT topics
 * This handler is called when scanning for a specific MAC from MQTT
 * It will only process scan results that match the pending_lock_command.mac
 ******************************************************************************/
static void lock_scan_result_handler(esp_ble_gap_cb_param_t *scan_result)
{
	if (!pending_lock_command.is_valid) {
		return;  // No pending command, ignore scan results
	}
	
	uint8_t *bda = scan_result->scan_rst.bda;
	int8_t rssi = scan_result->scan_rst.rssi;
	
	// Check if this is the target MAC
	if (memcmp(bda, pending_lock_command.mac, 6) != 0) {
		return;  // Not the target MAC, ignore
	}
	
	log_info("*** TARGET LOCK FOUND FROM MQTT! ***");
	log_info(">>> BLE LOCK: MAC=%02X:%02X:%02X:%02X:%02X:%02X, RSSI=%d dBm",
	         bda[0], bda[1], bda[2], bda[3], bda[4], bda[5], rssi);
	
	// Parse and save device name from scan result
	char device_name[33] = {0};
	if (scan_result->scan_rst.adv_data_len > 0) {
		uint8_t *adv_data = scan_result->scan_rst.ble_adv;
		uint16_t adv_data_len = scan_result->scan_rst.adv_data_len;
		uint8_t *p = adv_data;
		uint8_t *end = adv_data + adv_data_len;
		
		while (p < end) {
			uint8_t len = *p++;
			if (len == 0 || p + len > end) break;
			
			uint8_t type = *p++;
			len--;
			
			// Type 0x08 = Shortened Local Name, 0x09 = Complete Local Name
			if ((type == 0x08 || type == 0x09) && len > 0) {
				uint8_t name_len = len < 32 ? len : 32;
				memcpy(device_name, p, name_len);
				device_name[name_len] = '\0';
				break;
			}
			
			p += len;
		}
	}
	
	// Save device name to pending command
	if (strlen(device_name) > 0) {
		strncpy(pending_lock_command.lock_name, device_name, 32);
		pending_lock_command.lock_name[32] = '\0';
		log_info("    Device name: %s", device_name);
	} else {
		pending_lock_command.lock_name[0] = '\0';
		log_info("    Device name: (none)");
	}
	
	// Check if it's a lock device (has service UUID 0xFFF0)
	bool has_service_fff0 = false;
	if (scan_result->scan_rst.adv_data_len > 0) {
		has_service_fff0 = BLE_parseServiceUUID_FFF0(
			scan_result->scan_rst.ble_adv, 
			scan_result->scan_rst.adv_data_len
		);
	}
	
	if (!has_service_fff0 && scan_result->scan_rst.rssi > -100) {
		// Still try to connect even if service UUID not in adv data
		log_info("    Service UUID 0xFFF0 not found in adv data, will try to connect anyway");
	}
	
	// Stop scanning - this is critical to prevent memory issues
	BLE_stopScanning();
	
	// Wait for scan to fully stop before proceeding
	// This prevents calloc failures from scan results being processed
	int retry_count = 0;
	const int max_wait_retries = 10;  // Wait up to 1 second
	while (BLE_isScanning() && retry_count < max_wait_retries) {
		vTaskDelay(100 / portTICK_PERIOD_MS);
		retry_count++;
	}
	
	if (BLE_isScanning()) {
		log_warning("Scan still running after stop, but continuing with connection...");
	}
	
	// Additional delay to ensure BLE stack cleanup completes
	// This helps prevent memory allocation failures
	vTaskDelay(300 / portTICK_PERIOD_MS);
	
	// Set comm_key
	esp_err_t ret = BLE_LockClient_setCommKey(pending_lock_command.secret_key, true);
	if (ret != ESP_OK) {
		log_error("Failed to set comm_key: %s", esp_err_to_name(ret));
		pending_lock_command.is_valid = false;
		return;
	}
	
	// Connect to lock
	log_info("    Connecting to lock from MQTT command...");
	ret = BLE_LockClient_connect(bda);
	if (ret != ESP_OK) {
		log_error("    Failed to connect: %s", esp_err_to_name(ret));
		pending_lock_command.is_valid = false;
		return;
	}
	
	log_info("    Connection initiated, will execute command after connection...");
	// Command will be executed in connection callback
}

/*******************************************************************************
 * Execute pending lock command (called after CMD_CONNECT succeeds)
 * This function should be called when session_key is available
 ******************************************************************************/
void PROTO_executePendingLockCommand(void)
{
	if (!pending_lock_command.is_valid) {
		return;  // No pending command
	}
	
	log_info("PROTO_executePendingLockCommand: Executing pending command type=%d", pending_lock_command.command_type);
	
	// Execute command based on type
	esp_err_t ret = ESP_OK;
	
	switch (pending_lock_command.command_type) {
		case LOCK_CMD_UNLOCK: {
			if (pending_lock_command.params.unlock.unlock_action == 1) {
				log_info("*** Executing UNLOCK command (0x06) from MQTT control topic ***");
				log_info("Lock is already activated, using session_key from CMD_CONNECT response");
				ret = BLE_LockClient_cmdUnlock();
				if (ret != ESP_OK) {
					log_error("Failed to send unlock command (0x06): %s", esp_err_to_name(ret));
				} else {
					log_info("*** UNLOCK command (0x06) sent successfully - door should open now ***");
				}
			} else {
				log_info("UNLOCK=0, no action (lock remains closed)");
			}
			break;
		}
			
		case LOCK_CMD_ADD_PASSWORD: {
			log_info("Executing ADD_PASSWORD command from MQTT...");
			
			// Use key_id from MQTT if provided, otherwise generate random
			uint32_t key_id = pending_lock_command.params.password.key_id;
			if (key_id == 0) {
				// No key_id provided, generate random
				key_id = 0x80000000 | (esp_random() & 0x7FFFFFFF);
				log_info("Using random KeyID: 0x%08" PRIx32, key_id);
			} else {
				log_info("Using KeyID from MQTT: 0x%08" PRIx32 " (%" PRIu32 ")", key_id, key_id);
			}
			
			uint32_t valid_from_device = (pending_lock_command.params.password.valid_from > 0) ? 
				BLE_LockClient_convertTimestamp(pending_lock_command.params.password.valid_from) : 0;
			uint32_t valid_to_device = (pending_lock_command.params.password.valid_to > 0) ? 
				BLE_LockClient_convertTimestamp(pending_lock_command.params.password.valid_to) : 0;
			
			ret = BLE_LockClient_cmdAddPassword(
				key_id, KEY_PERM_ADMIN, 1, 0,  // key_id, permission, enable, duress
				valid_from_device, valid_to_device, 
				pending_lock_command.params.password.password, 6
			);
			if (ret != ESP_OK) {
				log_error("Failed to send add password command: %s", esp_err_to_name(ret));
			} else {
				log_info("Add password command sent successfully");
			}
			break;
		}
			
		case LOCK_CMD_ADD_CARD: {
			if (pending_lock_command.params.card.card_action == 1) {
				log_info("Executing ADD_CARD command from MQTT config topic...");
				uint32_t key_id = 0x80000000 | (esp_random() & 0x7FFFFFFF);
				ret = BLE_LockClient_cmdAddLocalKey(
					key_id, KEY_PERM_ADMIN, 1, 0,  // key_id, permission, enable, duress
					0, 0,  // valid_from, valid_to (0 = unlimited)
					KEY_TYPE_CARD  // key_type = Card
				);
				if (ret != ESP_OK) {
					log_error("Failed to send add card command: %s", esp_err_to_name(ret));
				} else {
					log_info("Add card command sent successfully");
				}
			} else {
				log_info("DELETE card action (CARD=0) - Not implemented yet");
			}
			break;
		}
			
		case LOCK_CMD_DELETE_PASSWORD: {
			log_info("Executing DELETE_PASSWORD command from MQTT...");
			
			uint32_t key_id = pending_lock_command.params.delete_password.key_id;
			uint8_t key_type = pending_lock_command.params.delete_password.key_type;
			
			log_info("Using KeyID: 0x%08" PRIx32 " (%" PRIu32 "), KeyType: %d", key_id, key_id, key_type);
			
			ret = BLE_LockClient_cmdDeleteKey(key_type, key_id);
			if (ret != ESP_OK) {
				log_error("Failed to send delete key command: %s", esp_err_to_name(ret));
			} else {
				log_info("Delete key command sent successfully");
			}
			break;
		}
			
		default: {
			log_error("Unknown lock command type: %d", pending_lock_command.command_type);
			break;
		}
	}
	
	// Clear pending command after execution
	pending_lock_command.is_valid = false;
}

/*******************************************************************************
 * Get pending password information (for publishing success response)
 * Returns true if there's a valid password command pending
 ******************************************************************************/
bool PROTO_getPendingPasswordInfo(char* password, uint32_t* valid_from, uint32_t* valid_to, char* lock_name, uint32_t* key_id)
{
	if (!pending_lock_command.is_valid || 
	    pending_lock_command.command_type != LOCK_CMD_ADD_PASSWORD) {
		return false;
	}
	
	if (password) {
		strncpy(password, pending_lock_command.params.password.password, 6);
		password[6] = '\0';
	}
	if (valid_from) {
		*valid_from = pending_lock_command.params.password.valid_from;
	}
	if (valid_to) {
		*valid_to = pending_lock_command.params.password.valid_to;
	}
	if (lock_name) {
		strncpy(lock_name, pending_lock_command.lock_name, 32);
		lock_name[32] = '\0';
	}
	if (key_id) {
		*key_id = pending_lock_command.params.password.key_id;
	}
	
	return true;
}

/*******************************************************************************
 * Get pending delete password information (for publishing success response)
 * Returns true if there's a valid delete password command pending
 ******************************************************************************/
bool PROTO_getPendingDeletePasswordInfo(uint32_t* key_id, uint8_t* key_type, char* lock_name)
{
	if (!pending_lock_command.is_valid || 
	    pending_lock_command.command_type != LOCK_CMD_DELETE_PASSWORD) {
		return false;
	}
	
	if (key_id) {
		*key_id = pending_lock_command.params.delete_password.key_id;
	}
	if (key_type) {
		*key_type = pending_lock_command.params.delete_password.key_type;
	}
	if (lock_name) {
		strncpy(lock_name, pending_lock_command.lock_name, 32);
		lock_name[32] = '\0';
	}
	
	return true;
}

void PROTO_clearPendingLockCommand(void)
{
	pending_lock_command.is_valid = false;
}

/*******************************************************************************
 * Get pending lock MAC address
 * Returns true if there's a valid pending command with MAC
 ******************************************************************************/
bool PROTO_getPendingLockMac(uint8_t* mac)
{
	if (mac == NULL) {
		return false;
	}
	
	if (!pending_lock_command.is_valid) {
		return false;
	}
	
	memcpy(mac, pending_lock_command.mac, 6);
	return true;
}

/*******************************************************************************
 * Save MAC address for publishing when disconnect
 * This allows publishing disconnect status even if lock_device.mac is cleared
 ******************************************************************************/
void PROTO_saveLockMacForDisconnect(uint8_t* mac)
{
	// This function will be called from SRT_SW_main.cpp to save MAC
	// We'll use a static variable in SRT_SW_main.cpp instead
	// This is just a placeholder to match the interface
	(void)mac;
}

static void execute_lock_command_task(void *pvParameters)
{
	// Wait for connection - increase timeout to 15 seconds to handle slow connections
	int timeout = 0;
	bool lock_found = false;
	
	// First, wait for scan to complete (10 seconds) and check if lock was found
	while (BLE_isScanning() && timeout < 100) {
		vTaskDelay(100 / portTICK_PERIOD_MS);
		timeout++;
	}
	
	// Check if lock was found (connection initiated)
	if (BLE_LockClient_getState() == BLE_LOCK_STATE_CONNECTING || 
	    BLE_LockClient_getState() == BLE_LOCK_STATE_CONNECTED) {
		lock_found = true;
		log_info("Lock found during scan, waiting for connection...");
	} else {
		// Scan completed but lock not found
		log_warning("Scan completed but lock not found - lock may be powered off");
		
		// Publish connection failure (lock not found)
		if (pending_lock_command.is_valid) {
			uint8_t lock_mac[6] = {0};
			if (PROTO_getPendingLockMac(lock_mac)) {
				char mac_str[13] = {0};
				sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
				        lock_mac[0], lock_mac[1], lock_mac[2],
				        lock_mac[3], lock_mac[4], lock_mac[5]);
				MQTT_PublishLockConnection(mac_str, false);
				log_info("LOCK: Published connection failure (lock not found): connected=0, MAC=%s", mac_str);
			}
		}
		
		pending_lock_command.is_valid = false;
		vTaskDelete(NULL);
		return;
	}
	
	// If lock was found, wait for connection to complete
	timeout = 0;
	while (BLE_LockClient_getState() != BLE_LOCK_STATE_CONNECTED && timeout < 50) {
		vTaskDelay(100 / portTICK_PERIOD_MS);
		timeout++;
	}
	
	if (BLE_LockClient_getState() != BLE_LOCK_STATE_CONNECTED) {
		log_warning("Lock connection timeout after %d seconds", (timeout + 100) / 10);
		
		// Publish connection timeout
		if (pending_lock_command.is_valid) {
			uint8_t lock_mac[6] = {0};
			if (PROTO_getPendingLockMac(lock_mac)) {
				char mac_str[13] = {0};
				sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
				        lock_mac[0], lock_mac[1], lock_mac[2],
				        lock_mac[3], lock_mac[4], lock_mac[5]);
				MQTT_PublishLockConnection(mac_str, false);
				log_info("LOCK: Published connection timeout: connected=0, MAC=%s", mac_str);
			}
		}
		
		log_warning("Keeping pending command for callback if connection succeeds later");
		vTaskDelete(NULL);
		return;
	}
	
	log_info("Connection established, waiting for service discovery and CMD_CONNECT...");
	
	// Wait for service discovery and CMD_CONNECT to complete
	// CMD_CONNECT response contains session_key which is needed for unlock
	// Wait up to 10 seconds for CMD_CONNECT to complete
	timeout = 0;
	while (timeout < 100) {
		vTaskDelay(100 / portTICK_PERIOD_MS);
		timeout++;
		// Check if command was already executed by callback
		if (!pending_lock_command.is_valid) {
			log_info("Pending command already executed by callback, task exiting");
			vTaskDelete(NULL);
			return;
		}
	}
	
	// If we get here, callback didn't execute the command (shouldn't happen normally)
	// Execute it as fallback
	log_warning("Fallback: Executing pending command from task (callback should have handled this)");
	PROTO_executePendingLockCommand();
	
	vTaskDelete(NULL);
}

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void PROTO_getCronJob(uint8_t valueSend)
{
	char data[10]= "";
	sprintf(data, "%d",valueSend);
	MQTT_publishData((char *)data, PRO_CODE_F_CRONJOB);
}

void PROTO_getJobCounDown(uint8_t valueSend)
{
	char data[10]= "";
	sprintf(data, "%d",valueSend);
	MQTT_publishData((char *)data, PRO_CODE_COUNTDOWN);
}

// IR feature removed
void PROTO_replyIrSend(char* data)
{
	// IR feature removed - function stub
	// MQTT_publishWithData(data, PRO_CODE_F_IR_SEND);
}

void PROTO_replyIrHvac(char* data)
{
	// IR feature removed - function stub
	// MQTT_publishWithData(data, PRO_CODE_F_IR_HVAC);
}

void PROTO_replyIrErrorCode(int error, char* propertyCode)
{
	// IR feature removed - function stub
	// char buf[30];
	// sprintf(buf, "%d",error);
	// MQTT_publishData(buf, propertyCode);
}

/*******************************************************************************
 * Task Process Update Firmware
 ******************************************************************************/
static void task_processUF(void *arg)
{
	s_taskUpdateFirmware = true;
	log_warning("Begin task process update firmware");
	switch (versionFwOld_t.caseUpdateFw)
	{
		case 1: // OTA ESP
			{
				log_warning(" --> OTA For ESP");
				if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_MAIN) == true)
				{
					char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
					MQTT_PublishStateUpdateFirmware(data_send);

					needCheckVersionEspOta = false;
					checkStateOtaEsp = true;
					Flash_saveStateOtaEsp();
					
					OTA_Http_Do_Ota(PHASE_OTA_MCU_MAIN);
					OTA_Program_Esp();
				}
				else 
				{
					char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Fail\"}";
					MQTT_PublishStateUpdateFirmware(data_send);
					reportOtaFailure();
				}
			}
			break;
		case 2:	// OTA ESP & RA
			{
				uint8_t step_ota = 1;
				switch (step_ota)
				{
					case 1: // OTA For RA
						log_warning(" --> OTA For RA");
						if (OTA_Md5_Checksum_File(linkFileRa, PHASE_OTA_MCU_VOICE) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Ra_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaRa = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_VOICE);

							while (checkStateOtaRa)
							{
								log_warning(" --> Updating Firmware Mcu RA...");
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/ portTICK_PERIOD_MS); // chờ 5s để quá trình OTA RA kết thúc hoàn toàn

							if (versionFwOld_t.old_version_ra != ra_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Ra_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_ra = ra_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 2;
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Ra_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_ra = ra_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Ra_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 2: // OTA For ESP
						log_warning(" --> OTA For ESP");
						if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_MAIN) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							needCheckVersionEspOta = false;
							checkStateOtaEsp = true;
							Flash_saveStateOtaEsp();
							
							OTA_Http_Do_Ota(PHASE_OTA_MCU_MAIN);
							OTA_Program_Esp();
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
						break;
				}
			}
			break;
		case 3: // OTA ESP & MSP
			{
				uint8_t step_ota = 1;
				switch (step_ota)
				{
					case 1: // OTA For MSP
						log_warning(" --> OTA For MSP");
						if (OTA_Md5_Checksum_File(linkFileMsp, PHASE_OTA_MCU_TOUCH) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Msp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaMsp = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_TOUCH);

							while (checkStateOtaMsp)
							{
								log_warning(" --> Updating Firmware Mcu MSP...");
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/ portTICK_PERIOD_MS); // chờ 5s để quá trình OTA MSP kết thúc hoàn toàn

							if (versionFwOld_t.old_version_msp != msp_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Msp_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_msp = msp_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 2;
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Msp_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_msp = msp_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Msp_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 2: // OTA For ESP
						log_warning(" --> OTA For ESP");
						if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_MAIN) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							needCheckVersionEspOta = false;
							checkStateOtaEsp = true;
							Flash_saveStateOtaEsp();
							
							OTA_Http_Do_Ota(PHASE_OTA_MCU_MAIN);
							OTA_Program_Esp();
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
						break;
				}
			}
			break;
		case 4:	// OTA ESP & RA & MSP
			{
				uint8_t step_ota = 1;
				switch (step_ota)
				{
					case 1: // OTA For MSP
						log_warning(" --> OTA For MSP");
						if (OTA_Md5_Checksum_File(linkFileMsp, PHASE_OTA_MCU_TOUCH) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Msp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaMsp = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_TOUCH);

							while (checkStateOtaMsp)
							{
								log_warning(" --> Updating Firmware Mcu MSP...");
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/ portTICK_PERIOD_MS); // chờ 5s để quá trình OTA MSP kết thúc hoàn toàn

							if (versionFwOld_t.old_version_msp != msp_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Msp_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_msp = msp_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 2;
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Msp_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_msp = msp_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Msp_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 2: // OTA For RA
						log_warning(" --> OTA For RA");
						if (OTA_Md5_Checksum_File(linkFileRa, PHASE_OTA_MCU_VOICE) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Ra_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							checkStateOtaRa = true;
							OTA_Http_Do_Ota(PHASE_OTA_MCU_VOICE);

							while (checkStateOtaRa)
							{
								log_warning(" --> Updating Firmware Mcu RA...");
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							vTaskDelay(5000/ portTICK_PERIOD_MS); // chờ 5s để quá trình OTA RA kết thúc hoàn toàn

							if (versionFwOld_t.old_version_ra != ra_mcu_firm)
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Ra_Success\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_ra = ra_mcu_firm;
								Flash_saveOldVersionFirmware();

								step_ota = 3;
								vTaskDelay(5000/ portTICK_PERIOD_MS);
							}
							else 
							{
								char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Ota_Ra_Fail\"}";
								MQTT_PublishStateUpdateFirmware(data_send);

								versionFwOld_t.old_version_ra = ra_mcu_firm;
								Flash_saveOldVersionFirmware();
								reportOtaFailure();
								break;
							}
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Ra_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
					case 3: // OTA For ESP
						log_warning(" --> OTA For ESP");
						if (OTA_Md5_Checksum_File(linkFileEsp, PHASE_OTA_MCU_MAIN) == true)
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Ok\"}";
							MQTT_PublishStateUpdateFirmware(data_send);

							needCheckVersionEspOta = false;
							checkStateOtaEsp = true;
							Flash_saveStateOtaEsp();
							
							OTA_Http_Do_Ota(PHASE_OTA_MCU_MAIN);
							OTA_Program_Esp();
						}
						else 
						{
							char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data_Esp_Fail\"}";
							MQTT_PublishStateUpdateFirmware(data_send);
							reportOtaFailure();
						}
						break;
				}
			}
			break;
	}

	vTaskDelay(1000/portTICK_PERIOD_MS);
	log_warning("Delete task process update firmware");
	s_taskUpdateFirmware = false;
    vTaskDelete(NULL);
}

void PROTO_progressUpdateFirmware()
{
	if (s_taskUpdateFirmware) 
	{
		log_error("Task process update firmware is running");
		return;
	}

	confirmEndOta_t.state = false;
	strcpy(confirmEndOta_t.dataSend, "");
	Flash_saveStateEndOta();

	char data_send[100] = "{\"Begin\":1,\"End\":0,\"Status\":\"Check_Data\"}";
	MQTT_PublishStateUpdateFirmware(data_send);

	versionFwOld_t.old_version_esp = FIRM_VER;
	versionFwOld_t.old_version_ra = ra_mcu_firm;
	versionFwOld_t.old_version_msp = msp_mcu_firm;
	Flash_saveOldVersionFirmware();

	if (info_active.checkBleMesh) BLE_Mesh_releaseBleMesh();
	else BLE_releaseBle();

	xTaskCreatePinnedToCore(task_processUF, "task_processUF", 7*1024, (void *)CPU_CORE_0, 3, NULL, CPU_CORE_0);
}

static void task_checkStateServer(void *arg) 
{
	uint8_t delayTimeSendStateOta = 0;

	log_warning("Begin task check state server");

	while (confirmEndOta_t.state)
	{
		vTaskDelay(1000/portTICK_PERIOD_MS);
		delayTimeSendStateOta++;
		if (delayTimeSendStateOta > 60)
		{
			delayTimeSendStateOta = 0;
			MQTT_PublishStateUpdateFirmware(confirmEndOta_t.dataSend);
		}
	}

	log_warning("Delete task check state server");
	vTaskDelay(100/portTICK_PERIOD_MS);
	vTaskDelete(NULL);
}

void checkEndOtaFromServer()
{
    xTaskCreatePinnedToCore(task_checkStateServer, "task_checkStateServer", 2*1024, (void *)CPU_CORE_0, 5, NULL, CPU_CORE_0);
}

void checkUpdateVerFwEsp()
{
    if (versionFwOld_t.old_version_esp != FIRM_VER)
    {
		char data_send[100] = "{\"Begin\":0,\"End\":1,\"Status\":\"Success\"}";
	    MQTT_PublishStateUpdateFirmware(data_send);

		confirmEndOta_t.state = true;
		strcpy(confirmEndOta_t.dataSend, data_send);
		Flash_saveStateEndOta();

        versionFwOld_t.old_version_esp = FIRM_VER;
        Flash_saveOldVersionFirmware();

		checkStateOtaEsp = false;
    	Flash_saveStateOtaEsp();
    }
	else
	{
		reportOtaFailure();
	}
}

bool checkLinkFileOta(char* link, char* mcu_name)
{
	char *findStrMcu = NULL, *findInfoVersion = NULL;
	char *infoMcu = NULL, *infoModel = NULL, *infoVersionCommon = NULL, *infoVersionEsp = NULL, *infoVersionRa = NULL, *infoVersionMSP = NULL;

	findStrMcu = strstr(link, mcu_name);
	if (findStrMcu == NULL) 
	{
		log_error("Link file %s invalid", mcu_name);
		return false;
	}
	else 
	{
		log_info("Name file: %s", findStrMcu);
		
		infoMcu = strtok(findStrMcu, "-");
		log_info("MCU name: %s", infoMcu);

		infoModel = strtok(NULL, "-");
		if (infoModel == NULL) {
			log_error("Link file %s invalid", mcu_name);
			return false;
		}
		else {
			if (strcmp(infoModel, MODEL_NAME) == 0) {
				log_info("Model: %s", infoModel);

				infoVersionCommon = strtok(NULL, "-");
				if ((infoVersionCommon == NULL) || (strlen(infoVersionCommon) < MIN_LEN_COMMON) || (strlen(infoVersionCommon) > MAX_LEN_COMMON)) {
					log_error("Link file %s invalid", mcu_name);
					return false;
				}
				infoVersionEsp = strtok(NULL, "-");
				if ((infoVersionEsp == NULL) || (strlen(infoVersionEsp) < MIN_LEN_ESP) || (strlen(infoVersionEsp) > MAX_LEN_ESP)) {
					log_error("Link file %s invalid", mcu_name);
					return false;
				}
				infoVersionRa = strtok(NULL, "-");
				if ((infoVersionRa == NULL) || (strlen(infoVersionRa) < MIN_LEN_RA) || (strlen(infoVersionRa) > MAX_LEN_RA)) {
					log_error("Link file %s invalid", mcu_name);
					return false;
				}
				infoVersionMSP = strtok(NULL, "-");
				if ((infoVersionMSP == NULL) || (strlen(infoVersionMSP) < MIN_LEN_MSP) || (strlen(infoVersionMSP) > MAX_LEN_MSP)) {
					log_error("Link file %s invalid", mcu_name);
					return false;
				}
				else {
					log_info("Common verion name: %s", infoVersionCommon);
					log_info("ESP verion name: %s", infoVersionEsp);
					log_info("RA verion name: %s", infoVersionRa);
					log_info("MSP verion name: %s", infoVersionMSP);

					findInfoVersion = strtok(infoVersionCommon, "_");
					if (infoVersionCommon == NULL) {
						log_error("Link file %s invalid", mcu_name);
						return false;
					}
					else {
						if (strcmp(findInfoVersion, "CVER") == 0) {
							log_info("Type verion: %s", findInfoVersion);
							
							findInfoVersion = strtok(NULL, "_");
							if (findInfoVersion != NULL) {
								int checkVerCommon_Temp = atoi(findInfoVersion);
								if (checkVerCommon_Temp > COMMON_VER) {
									log_info("Common verion: %d", checkVerCommon_Temp);
									return true;
								}
								else {
									log_error("Common version invalid");
									return false;
								}
							}
							else {
								log_error("Common version invalid");
								return false;
							}
						}
						else {
							log_error("Common version name invalid");
							return false;
						}
					}
				}
			}
			else {
				log_error("Model invalid");
				return false;
			}
		}
	}
}

bool checkConditionOta()
{
	char linkFileEsp_t[250], linkFileRa_t[250], linkFileMsp_t[250];
	bool checkLinkFileEsp = false, checkLinkFileRa = false, checkLinkFileMsp = false;

	if ((linkFileEsp == NULL) || (linkFileRa == NULL) || (linkFileMsp == NULL) || (valueMd5Esp == NULL) || (valueMd5Ra == NULL) || (valueMd5Msp == NULL)) 
	{
		versionFwOld_t.caseUpdateFw = -1;
	}
	else if (strcmp(linkFileEsp, "none") == 0) 
	{
		versionFwOld_t.caseUpdateFw = -1; // nếu gửi không có link esp thì không hợp lệ
	}
	else 
	{
		if ((strcmp(linkFileRa, "none") == 0) && (strcmp(linkFileMsp, "none") == 0)) versionFwOld_t.caseUpdateFw = 1; // update mình esp
		else if ((strcmp(linkFileRa, "none") != 0) && (strcmp(linkFileMsp, "none") == 0)) versionFwOld_t.caseUpdateFw = 2; // update esp và ra
		else if ((strcmp(linkFileRa, "none") == 0) && (strcmp(linkFileMsp, "none") != 0)) versionFwOld_t.caseUpdateFw = 3; // update esp và msp
		else if ((strcmp(linkFileRa, "none") != 0) && (strcmp(linkFileMsp, "none") != 0)) versionFwOld_t.caseUpdateFw = 4; // update cả esp,ra,msp
		else versionFwOld_t.caseUpdateFw = -1;
	}

	if (versionFwOld_t.caseUpdateFw == -1) 
	{
		log_error("Link file invalid");
		return false;
	}
	else if (versionFwOld_t.caseUpdateFw == 1) 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkLinkFileOta(linkFileEsp_t, "ESP-");
		return checkLinkFileEsp;
	}
	else if (versionFwOld_t.caseUpdateFw == 2) 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkLinkFileOta(linkFileEsp_t, "ESP-");

		strcpy(linkFileRa_t, linkFileRa);
		checkLinkFileRa = checkLinkFileOta(linkFileRa_t, "RA-");

		if (checkLinkFileEsp && checkLinkFileRa) return true;
		else return false;
	}
	else if (versionFwOld_t.caseUpdateFw == 3) 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkLinkFileOta(linkFileEsp_t, "ESP-");

		strcpy(linkFileMsp_t, linkFileMsp);
		checkLinkFileMsp = checkLinkFileOta(linkFileMsp_t, "MSP-");

		if (checkLinkFileEsp && checkLinkFileMsp) return true;
		else return false;
	}
	else if (versionFwOld_t.caseUpdateFw == 4) 
	{
		strcpy(linkFileEsp_t, linkFileEsp);
		checkLinkFileEsp = checkLinkFileOta(linkFileEsp_t, "ESP-");

		strcpy(linkFileRa_t, linkFileRa);
		checkLinkFileRa = checkLinkFileOta(linkFileRa_t, "RA-");

		strcpy(linkFileMsp_t, linkFileMsp);
		checkLinkFileMsp = checkLinkFileOta(linkFileMsp_t, "MSP-");

		if (checkLinkFileEsp && checkLinkFileRa && checkLinkFileMsp) return true;
		else return false;
	}
	return false;
}

void reportOtaCheckLinkInvalid()
{
	char data_send[100] = "{\"Begin\":0,\"End\":1,\"Status\":\"Check_Link_Invalid\"}";
	MQTT_PublishStateUpdateFirmware(data_send);

	free(linkFileEsp);
	free(valueMd5Esp);
	free(linkFileRa);
	free(valueMd5Ra);
	free(linkFileMsp);
	free(valueMd5Msp);
}

void reportOtaFailure()
{
	char data_send[100] = "{\"Begin\":0,\"End\":1,\"Status\":\"Fail\"}";
	MQTT_PublishStateUpdateFirmware(data_send);

	confirmEndOta_t.state = true;
	strcpy(confirmEndOta_t.dataSend, data_send);
	Flash_saveStateEndOta();

	checkStateOtaEsp = false;
	Flash_saveStateOtaEsp();
	Restart_Switch(true);
}

/*******************************************************************************
 * Process Data Receive From Server
 ******************************************************************************/
void PROTO_processCmd(char *data)
{
	cJSON *msgObject = cJSON_Parse(data);
	if (msgObject == NULL)
	{
		log_info("CJSON_Parse unsuccess!");
		return;
	}

	// event type: control property (CP)
	if (strcmp(topic_filter[EVENT_TYPE], EVT_CONTROL_PROPERTY) == 0)
	{
		if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_ACTIVE_DEVICE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) end_active_device = true;
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_WIFI_REPEATER) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				Wifi_changeModeWifi(cJSON_GetObjectItem(msgObject,"d")->valueint);
			}
		}
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_SMART_REPEATER) == 0)
		// {
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		Wifi_changeStateSmartRepeater(cJSON_GetObjectItem(msgObject,"d")->valueint);
		// 	}
		// }
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_CHANGE_WIFI) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) GatewayConfig_configWifiInit();
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_USER_DATA) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* userData = cJSON_GetObjectItem(msgObject,"d");
				if (cJSON_HasObjectItem(userData,"userId") && cJSON_HasObjectItem(userData,"removeDevice"))
				{
					if (cJSON_GetObjectItem(userData,"removeDevice")->valueint)
					{
						GatewayConfig_removeUser(cJSON_GetObjectItem(userData,"userId")->valueint);
					}
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_W_SWITCH) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				uint8_t id = atoi(topic_filter[LOCAL_ID]);
				uint8_t state = (uint8_t)cJSON_GetObjectItem(msgObject,"d")->valueint;

				// Kiểm tra nếu có Mesh và biết Gateway thì gửi qua Mesh, không publish MQTT
				bool hasMeshGateway = (info_active.checkBleMesh && BLE_Mesh_checkNodeProvisioned() && (info_provision.adr_gateway != 0));

				if (id == TID_CP_BT_TURN_ON_OFF_ALL) 
				{
					if (hasMeshGateway)
					{
						log_info("Switch Control via Mesh: AllSwitchState=%d", state);
						// Gửi qua Mesh thay vì WiFi
						uint8_t data_mesh[3] = {TID_CP_BT_TURN_ON_OFF_ALL, state, 0};
						BLE_Mesh_nodeSendArrayToNode(data_mesh, sizeof(data_mesh), info_provision.adr_gateway, 0);
					}
					else
					{
						log_info("Switch Control via WiFi: AllSwitchState=%d (no Mesh)", state);
						uartTouch_sendAllSwitchState(state);
						MQTT_PublishAllSwitchState(state);
					}
				}
				else if (id == TID_CP_BT_SUM) 
				{
					if (hasMeshGateway)
					{
						log_info("Switch Control via Mesh: StateSum=%d", state);
						uint8_t data_mesh[3] = {TID_CP_BT_SUM, state, 0};
						BLE_Mesh_nodeSendArrayToNode(data_mesh, sizeof(data_mesh), info_provision.adr_gateway, 0);
					}
					else
					{
						log_info("Switch Control via WiFi: StateSum=%d (no Mesh)", state);
						uartTouch_sendStateSum(state); 
						MQTT_PublishSwitchState(TID_CP_BT_SUM, state);
					}
				}
				else 
				{
					if (hasMeshGateway)
					{   
						log_info("Switch Control via Mesh: Switch id=%d, state=%d", id, state);
						// Tính TID dựa trên id (1->TID_CP_BT_ID1, 2->TID_CP_BT_ID2, ...)
						uint8_t tid_switch = TID_CP_BT_ID1 + (id - 1);
						uint8_t data_mesh[3] = {tid_switch, state, 0};
						BLE_Mesh_nodeSendArrayToNode(data_mesh, sizeof(data_mesh), info_provision.adr_gateway, 0);
					}
					else
					{
						log_info("Switch Control via WiFi: Switch id=%d, state=%d (no Mesh)", id, state);
						
						// Điều khiển trực tiếp LED và Relay trong ESP32
						if (id >= 1 && id <= 4) {
							// LED mapping: switch 1->{4,5}, switch 2->{6,7}, switch 3->{0,1}, switch 4->{2,3}
							uint8_t led_red, led_green;
							uint8_t switch_index = id - 1;  // Convert to 0-based index
							
							if (id == 1) {
								led_red = 6;   // LED4 (R3)
								led_green = 7; // LED5 (G3)
							}
							else if (id == 2) {
								led_red = 0;   // LED6 (R4)
								led_green = 1; // LED7 (G4)
							}
							else if (id == 3) {
								led_red = 4;   // LED0 (R1)
								led_green = 5; // LED1 (G1)
							}
							else if (id == 4) {
								led_red = 2;   // LED2 (R2)
								led_green = 3; // LED3 (G2)
							}
							
							// Set LED and Relay based on state
							if (state == 1) {
								// TRẠNG THÁI "BẬT" → LED XANH + RELAY ON
								et6034a_set_led(led_green, 0x7F);  // LED xanh ON
								et6034a_set_led(led_red, 0x00);    // LED đỏ OFF
								hc595_set_relay(switch_index, true);  // Relay ON
								log_info("Switch %d: ON (GREEN LED, Relay ON)", id);
							}
							else {
								// TRẠNG THÁI "TẮT" → LED ĐỎ + RELAY OFF
								et6034a_set_led(led_red, 0x7F);    // LED đỏ ON
								et6034a_set_led(led_green, 0x00);  // LED xanh OFF
								hc595_set_relay(switch_index, false);  // Relay OFF
								log_info("Switch %d: OFF (RED LED, Relay OFF)", id);
							}
							
							// Đọc trạng thái hiện tại từ flash
							uint8_t switch_states[4] = {0, 0, 0, 0};
							FlashHandler_getSwitchState(switch_states);
							
							// Cập nhật trạng thái switch vừa thay đổi
							switch_states[switch_index] = state;
							
							// Lưu lại vào flash
							FlashHandler_saveSwitchState(switch_states);
							log_info("Saved switch state to flash: switch%d = %d, all states=[%d,%d,%d,%d]", 
							         id, state, switch_states[0], switch_states[1], switch_states[2], switch_states[3]);
						}
						
						// Gửi qua UART đến MCU (nếu cần)
						uartTouch_sendSwitchState(id, state, false);
						
						// Publish trạng thái lên MQTT
						MQTT_PublishSwitchState(id, state);
					}
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_LOCK_TOUCH) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				uint8_t lock_state = cJSON_GetObjectItem(msgObject,"d")->valueint;
				uartTouch_sendLockTouch(cJSON_GetObjectItem(msgObject,"d")->valueint);
				tsm12_set_touch_lock(lock_state);
				log_info("Set touch lock state to: %d", lock_state);
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_STATE_MODE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{   
				uint8_t state_mode = cJSON_GetObjectItem(msgObject,"d")->valueint;
				FlashHandler_saveStateMode(state_mode);
				char stateStr[4]; // Enough for 1 digit + null terminator
				itoa(state_mode, stateStr, 10); // Convert number to string
				
				// Publish the state mode
				MQTT_PublishDataCommon(stateStr, (char*)PROPERTY_CODE_STATE_MODE);
								log_info("State mode set to: %d (%s)", state_mode, 
				         state_mode == 0 ? "Always OFF" : 
				         state_mode == 1 ? "Always ON" : "Recover state");
			}
		}
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_RC_LEARN) == 0)
		// {
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		remoteControl_learnRequest(cJSON_GetObjectItem(msgObject,"d")->valueint);
		// 	}
		// }
		// IR feature removed
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_RC_TEST) == 0)
		// {
		// 	if (checIrSendCommand()) goto deleteMsgObject;
		// 	remoteControl_testRc(cJSON_GetObjectItem(msgObject,"d")->valuestring);
		// }
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_F_CRONJOB_SETTING) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* bleMesh_cronJobList = cJSON_GetObjectItem(msgObject,"d");
				myCronJob_getJobCallbackBleMesh(bleMesh_cronJobList);
			}
		}
		// else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_COUNTDOWN_SETTING) == 0)
		// {
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		cJSON* jobCountDown = cJSON_GetObjectItem(msgObject,"d");
		// 		if (myCronJob_countDownCallback(jobCountDown) == true)
		// 		{
		// 			myCronJob_reportAllJobCountDown();
		// 		}
		// 		else PROTO_getJobCounDown(0);
		// 	}
		// }
		// Voice feature removed
		// else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_VOICE_SETTING) == 0)
		// {
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		cJSON* voiceSetting = cJSON_GetObjectItem(msgObject,"d");
		// 		if (voiceAuto_parseRule(voiceSetting) == true)
		// 		{
		// 			voiceAuto_reportVoiceAutoSetting();
		// 		}
		// 	}
		// }
		// IR feature removed
		// else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_IR_SEND) == 0)
		// {
		// 	if (checIrSendCommand()) goto deleteMsgObject;
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		cJSON* irSend = cJSON_GetObjectItem(msgObject,"d");
		// 		int error = irRemoteLib_controlIrSend(irSend); 
		// 		if (error == 0)
		// 		{
		// 			PROTO_replyIrSend(data);
		// 		}
		// 		else
		// 		{
		// 			checkStateIrSendCmd = false;
		// 			PROTO_replyIrErrorCode(error, PRO_CODE_F_IR_SEND);
		// 		}
		// 	}
		// }
		// else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_F_IR_HVAC) == 0)
		// {
		// 	if (checIrSendCommand()) goto deleteMsgObject;
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		cJSON* irHvac = cJSON_GetObjectItem(msgObject,"d");
		// 		int error = irRemoteLib_controlIrHvac(irHvac); 
		// 		if (error == 0)
		// 		{
		// 			PROTO_replyIrHvac(data);
		// 		}
		// 		else
		// 		{
		// 			checkStateIrSendCmd = false;
		// 			PROTO_replyIrErrorCode(error, PRO_CODE_F_IR_HVAC);
		// 		}
		// 	}
		// }
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_SAVE_IR_NONAC) == 0)
		// {
		// 	remoteControl_processIrNonAcSaveLocal(data);
		// }
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_SAVE_IR_AC) == 0)
		// {
		// 	remoteControl_processIrAcSaveLocal(data);
		// }
		// else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_IR_LOCAL_SETTING) == 0)
		// {
		// 	remoteControl_processDeleteAllIrLocal(data);
		// }
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_UPDATE_FIRMWARE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) 
				{
					confirmEndOta_t.state = false;
					strcpy(confirmEndOta_t.dataSend,"");
					Flash_saveStateEndOta();
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_DEVICE_RESET) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				Restart_Switch(cJSON_GetObjectItem(msgObject,"d")->valueint);
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_CONTROL) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* bleMeshData = cJSON_GetObjectItem(msgObject,"d");
				if (cJSON_HasObjectItem(bleMeshData,"adr") && cJSON_HasObjectItem(bleMeshData,"tid") && cJSON_HasObjectItem(bleMeshData,"level"))
				{
					BLE_Mesh_processCommandFromServer(cJSON_GetObjectItem(bleMeshData,"tid")->valueint, cJSON_GetObjectItem(bleMeshData,"level")->valueint, cJSON_GetObjectItem(bleMeshData,"adr")->valueint);
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_INFO) == 0)
		{
			BLE_Mesh_processPropertyFromServer(data);
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_WIFI_WAKEUP) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				cJSON* bleMeshData = cJSON_GetObjectItem(msgObject,"d");
				if (cJSON_HasObjectItem(bleMeshData,"adr") && cJSON_HasObjectItem(bleMeshData,"wifi_wakeUp"))
				{
					if (cJSON_GetObjectItem(bleMeshData,"wifi_wakeUp")->valueint) BLE_Mesh_serverControlWifiWakeUp(cJSON_GetObjectItem(bleMeshData,"adr")->valueint);
				}
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_MODE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (BLE_Mesh_comMode(cJSON_GetObjectItem(msgObject,"d")->valueint)) ESP_resetChip();
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_SET_GATEWAY) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (BLE_Mesh_setNode(cJSON_GetObjectItem(msgObject,"d")->valueint)) ESP_resetChip();
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], BLE_MESH_GET_LIST_NODE) == 0)
		{
			if (cJSON_HasObjectItem(msgObject,"d"))
			{
				if (cJSON_GetObjectItem(msgObject,"d")->valueint) BLE_Mesh_resetListNodeGateway();
			}
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_CONTROL) == 0)
		{
			// Handle control property code from standard topic
			PROTO_processControlTopic(data);
		}
		else if (strcmp(topic_filter[PROPERTY_CODE], PROPERTY_CODE_CONFIG) == 0)
		{
			// Handle config property code from standard topic
			PROTO_processConfigTopic(data);
		}
		// else if (strcmp(topic_filter[PROPERTY_CODE], PRO_CODE_ACTIVE_VOICE) == 0)
		// {
		// 	if (cJSON_HasObjectItem(msgObject,"d"))
		// 	{
		// 		if (voiceAuto_modeActiveVoice(cJSON_GetObjectItem(msgObject,"d")->valueint)) ESP_resetChip();
		// 	}
		// }
	}
	// event type: update firmware (UF)
	else if ((strcmp(topic_filter[EVENT_TYPE], EVT_UPDATE_FIRMWARE) == 0) && (strcmp(topic_filter[USER_NAME], USER_NAME_MQTT_SMARTHIZ) == 0))
	{
		if (cJSON_HasObjectItem(msgObject, "linkOTAesp") && cJSON_HasObjectItem(msgObject, "linkOTAmcu") && cJSON_HasObjectItem(msgObject, "linkOTAmcu2") && 	\
			cJSON_HasObjectItem(msgObject, "md5Esp") && cJSON_HasObjectItem(msgObject, "md5Mcu") && cJSON_HasObjectItem(msgObject, "md5Mcu2"))
		{
			linkFileEsp = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAesp")->valuestring) + 1);
            strcpy(linkFileEsp, cJSON_GetObjectItem(msgObject, "linkOTAesp")->valuestring);
			log_warning("linkOTAesp: %s", linkFileEsp);

			valueMd5Esp = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "md5Esp")->valuestring) + 1);
            strcpy(valueMd5Esp, cJSON_GetObjectItem(msgObject, "md5Esp")->valuestring);
			log_info(" --> valueMd5Esp: %s", valueMd5Esp);

			linkFileRa = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAmcu")->valuestring) + 1);
            strcpy(linkFileRa, cJSON_GetObjectItem(msgObject, "linkOTAmcu")->valuestring);
			log_warning("linkOTAmcu: %s", linkFileRa);

			valueMd5Ra = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "md5Mcu")->valuestring) + 1);
            strcpy(valueMd5Ra, cJSON_GetObjectItem(msgObject, "md5Mcu")->valuestring);
			log_info(" --> valueMd5Ra: %s", valueMd5Ra);

			linkFileMsp = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "linkOTAmcu2")->valuestring) + 1);
            strcpy(linkFileMsp, cJSON_GetObjectItem(msgObject, "linkOTAmcu2")->valuestring);
			log_warning("linkOTAmcu2: %s", linkFileMsp);

			valueMd5Msp = (char*) malloc(strlen(cJSON_GetObjectItem(msgObject, "md5Mcu2")->valuestring) + 1);
            strcpy(valueMd5Msp, cJSON_GetObjectItem(msgObject, "md5Mcu2")->valuestring);
			log_info(" --> valueMd5Msp: %s", valueMd5Msp);
        }
		else 
		{
			reportOtaCheckLinkInvalid();
			goto deleteMsgObject;
		}

		if (checkConditionOta() == true) PROTO_progressUpdateFirmware();
		else reportOtaCheckLinkInvalid();
	}
	// event type: check connect (CC)
	else if ((strcmp(topic_filter[EVENT_TYPE], EVT_CHECK_CONNECT) == 0) && (strcmp(topic_filter[USER_NAME], USER_NAME_MQTT_SMARTHIZ) == 0))
	{
		// Node chỉ gửi alive qua WiFi khi không có Mesh hoặc chưa biết Gateway
		// Ưu tiên gửi qua Mesh khi đã provisioned và biết adr_gateway
		if (!info_active.checkBleMesh || !BLE_Mesh_checkNodeProvisioned() || (info_provision.adr_gateway == 0))
		{
			log_info("MQTT CheckAlive: Mesh inactive or no Gateway, sending via WiFi");
			MQTT_PublishCheckAlive();
		}
		else
		{
			log_info("MQTT CheckAlive: Mesh active with Gateway, skipping WiFi (use Mesh instead)");
		}
	}

deleteMsgObject:
	cJSON_Delete(msgObject);
}

/*******************************************************************************
 * Helper function: Parse MAC address from string
 * Format: "A4:C1:38:E1:EC:4D" or "A4C138E1EC4D"
 ******************************************************************************/
static bool parse_mac_address(const char *mac_str, uint8_t *mac_bytes)
{
	if (mac_str == NULL || mac_bytes == NULL) {
		return false;
	}
	
	char mac_clean[18] = {0};
	int j = 0;
	
	// Remove colons and convert to uppercase
	for (int i = 0; mac_str[i] != '\0' && j < 17; i++) {
		if (mac_str[i] != ':' && mac_str[i] != '-') {
			if ((mac_str[i] >= '0' && mac_str[i] <= '9') || 
			    (mac_str[i] >= 'A' && mac_str[i] <= 'F') ||
			    (mac_str[i] >= 'a' && mac_str[i] <= 'f')) {
				mac_clean[j++] = toupper(mac_str[i]);
			}
		}
	}
	
	if (j != 12) {
		log_error("Invalid MAC format: %s (expected 12 hex chars)", mac_str);
		return false;
	}
	
	// Convert hex string to bytes
	for (int i = 0; i < 6; i++) {
		char hex_str[3] = {mac_clean[i*2], mac_clean[i*2+1], '\0'};
		mac_bytes[i] = (uint8_t)strtoul(hex_str, NULL, 16);
	}
	
	return true;
}

/*******************************************************************************
 * Helper function: Parse SECRET_KEY from string (16 bytes)
 ******************************************************************************/
static bool parse_secret_key(const char *key_str, uint8_t *key_bytes)
{
	if (key_str == NULL || key_bytes == NULL) {
		return false;
	}
	
	size_t len = strlen(key_str);
	if (len != 16) {
		log_error("Invalid SECRET_KEY length: %d (expected 16)", len);
		return false;
	}
	
	memcpy(key_bytes, key_str, 16);
	return true;
}

/*******************************************************************************
 * Process Control Topic
 * Format: {"UNLOCK": "1", "SECRET_KEY": "1234567891234567", "MAC": "A4:C1:38:E1:EC:4D"}
 ******************************************************************************/
void PROTO_processControlTopic(char *data)
{
	log_info("Processing control topic message: %s", data);
	
	if (data == NULL || strlen(data) == 0) {
		log_error("Control topic: Empty data");
		return;
	}
	
	// Parse lớp JSON ngoài: {"d":"..."}
	cJSON *outer_json = cJSON_Parse(data);
	if (outer_json == NULL) {
		log_error("Control topic: Invalid JSON format (outer)");
		return;
	}
	
	// Lấy field "d" (là một JSON string)
	if (!cJSON_HasObjectItem(outer_json, "d")) {
		log_error("Control topic: Field 'd' not found in outer JSON");
		cJSON_Delete(outer_json);
		return;
	}
	
	cJSON *d_item = cJSON_GetObjectItem(outer_json, "d");
	if (!cJSON_IsString(d_item)) {
		log_error("Control topic: Field 'd' must be a string");
		cJSON_Delete(outer_json);
		return;
	}
	
	// Parse lớp JSON trong từ giá trị của "d"
	char *inner_json_str = d_item->valuestring;
	log_info("Control topic: Inner JSON string: %s", inner_json_str);
	
	cJSON *json = cJSON_Parse(inner_json_str);
	if (json == NULL) {
		log_error("Control topic: Invalid JSON format (inner)");
		cJSON_Delete(outer_json);
		return;
	}
	
	// Parse MAC address
	uint8_t mac[6] = {0};
	if (!cJSON_HasObjectItem(json, "MAC")) {
		log_error("Control topic: MAC field not found");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	cJSON *mac_item = cJSON_GetObjectItem(json, "MAC");
	if (!cJSON_IsString(mac_item)) {
		log_error("Control topic: MAC must be a string");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	if (!parse_mac_address(mac_item->valuestring, mac)) {
		log_error("Control topic: Failed to parse MAC address");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	log_info("Control topic: MAC = %02X:%02X:%02X:%02X:%02X:%02X", 
	         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
	
	// ========================================================================
	// IMMEDIATE ACTION: Disconnect from current lock if it's a different MAC
	// This ensures we disconnect immediately when switching to a new lock
	// ========================================================================
	if (need_to_switch_lock(mac)) {
		log_info("Control topic: Different lock detected, disconnecting from current lock immediately...");
		disconnect_current_lock();
	}
	
	// Parse SECRET_KEY
	uint8_t secret_key[16] = {0};
	if (!cJSON_HasObjectItem(json, "SECRET_KEY")) {
		log_error("Control topic: SECRET_KEY field not found");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	cJSON *key_item = cJSON_GetObjectItem(json, "SECRET_KEY");
	if (!cJSON_IsString(key_item)) {
		log_error("Control topic: SECRET_KEY must be a string");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	if (!parse_secret_key(key_item->valuestring, secret_key)) {
		log_error("Control topic: Failed to parse SECRET_KEY");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	log_info("Control topic: SECRET_KEY received (16 bytes)");
	
	// Set comm_key from SECRET_KEY
	esp_err_t ret = BLE_LockClient_setCommKey(secret_key, true);  // is_activated = true
	if (ret != ESP_OK) {
		log_error("Control topic: Failed to set comm_key: %s", esp_err_to_name(ret));
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	log_info("Control topic: comm_key set successfully");
	
	// ========================================================================
	// Check command type: UNLOCK or PASS
	// ========================================================================
	bool has_unlock = cJSON_HasObjectItem(json, "UNLOCK");
	bool has_pass = cJSON_HasObjectItem(json, "PASS");
	bool has_del_pass = cJSON_HasObjectItem(json, "DEL_PASS");
	
	if (!has_unlock && !has_pass && !has_del_pass) {
		log_error("Control topic: Neither UNLOCK, PASS, nor DEL_PASS field found");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	
	// Handle DEL_PASS command (delete password) - priority over PASS
	if (has_del_pass) {
		cJSON *del_pass_item = cJSON_GetObjectItem(json, "DEL_PASS");
		int del_pass_action = 0;
		
		if (cJSON_IsNumber(del_pass_item)) {
			del_pass_action = del_pass_item->valueint;
		} else if (cJSON_IsString(del_pass_item)) {
			del_pass_action = (strcmp(del_pass_item->valuestring, "1") == 0) ? 1 : 0;
		} else {
			log_error("Control topic: DEL_PASS must be number or string");
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		
		if (del_pass_action != 1) {
			log_info("Control topic: DEL_PASS=0, ignoring");
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		
		log_info("Control topic: DEL_PASS = 1 (DELETE PASSWORD)");
		
		// Parse KEYID (required for delete)
		uint32_t key_id = 0;
		if (cJSON_HasObjectItem(json, "KEYID")) {
			cJSON *keyid_item = cJSON_GetObjectItem(json, "KEYID");
			if (cJSON_IsString(keyid_item)) {
				char *endptr = NULL;
				unsigned long parsed_key_id = strtoul(keyid_item->valuestring, &endptr, 10);
				
				// Validate: check for parse errors (endptr should point to end of string)
				if (endptr != NULL && *endptr == '\0' && parsed_key_id != ULONG_MAX && parsed_key_id > 0 && parsed_key_id <= 0xFFFFFFFFUL) {
					key_id = (uint32_t)parsed_key_id;
					log_info("Control topic: KEYID from MQTT (string): 0x%08" PRIx32 " (%" PRIu32 ")", key_id, key_id);
				} else {
					log_error("Control topic: Invalid KEYID string '%s' for DEL_PASS", keyid_item->valuestring);
					cJSON_Delete(json);
					cJSON_Delete(outer_json);
					return;
				}
			} else if (cJSON_IsNumber(keyid_item)) {
				long long num_value = keyid_item->valueint;
				if (num_value > 0 && num_value <= 0xFFFFFFFFLL) {
					key_id = (uint32_t)num_value;
					log_info("Control topic: KEYID from MQTT (number): 0x%08" PRIx32 " (%" PRIu32 ")", key_id, key_id);
				} else {
					log_error("Control topic: Invalid KEYID number %lld (out of range) for DEL_PASS", num_value);
					cJSON_Delete(json);
					cJSON_Delete(outer_json);
					return;
				}
			} else {
				log_error("Control topic: KEYID item is not string or number for DEL_PASS");
				cJSON_Delete(json);
				cJSON_Delete(outer_json);
				return;
			}
		} else {
			log_error("Control topic: KEYID is required for DEL_PASS");
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		
		// Key type: 1 = Password (default for DEL_PASS)
		uint8_t key_type = KEY_TYPE_PASSWORD;
		
		// Check if already connected to target lock
		bool is_connected_to_target = false;
		uint8_t connected_mac[6] = {0};
		
		if (BLE_LockClient_getState() == BLE_LOCK_STATE_CONNECTED) {
			if (BLE_LockClient_getConnectedMac(connected_mac)) {
				if (memcmp(connected_mac, mac, 6) == 0) {
					is_connected_to_target = true;
					log_info("Control topic: Already connected to target lock MAC=%02X:%02X:%02X:%02X:%02X:%02X",
					         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
				}
			}
		}
		
		// If connected and has session_key, send command immediately
		if (is_connected_to_target && BLE_LockClient_hasSessionKey()) {
			log_info("Control topic: Connected and has session_key, sending DELETE_KEY command immediately...");
			
			// Save to pending command FIRST so response callback can publish the result
			memcpy(pending_lock_command.mac, mac, 6);
			memcpy(pending_lock_command.secret_key, secret_key, 16);
			pending_lock_command.command_type = LOCK_CMD_DELETE_PASSWORD;
			pending_lock_command.params.delete_password.key_id = key_id;
			pending_lock_command.params.delete_password.key_type = key_type;
			pending_lock_command.is_valid = true;
			
			esp_err_t ret = BLE_LockClient_cmdDeleteKey(key_type, key_id);
			
			if (ret != ESP_OK) {
				log_error("Control topic: Failed to send delete key command: %s", esp_err_to_name(ret));
				// Keep pending command for retry
			} else {
				log_info("Control topic: *** DELETE_KEY command (0x11) sent successfully to connected lock ***");
				log_info("Control topic: Pending command saved - response callback will publish result");
			}
		} else {
			// Not connected or no session_key - need to scan and connect first
			log_info("Control topic: Need to connect to lock first, then delete password");
			
			// Prepare delete password command parameters
			lock_delete_password_params_t del_params = {
				.key_id = key_id,
				.key_type = key_type
			};
			
			// Check if already processing same MAC
			if (is_already_processing_same_mac(mac)) {
				log_info("Control topic: Already processing same MAC, updating pending command...");
				
				// Update pending command
				memcpy(pending_lock_command.mac, mac, 6);
				memcpy(pending_lock_command.secret_key, secret_key, 16);
				pending_lock_command.command_type = LOCK_CMD_DELETE_PASSWORD;
				pending_lock_command.params.delete_password.key_id = key_id;
				pending_lock_command.params.delete_password.key_type = key_type;
				pending_lock_command.is_valid = true;
				
				log_info("Control topic: Pending command updated - will delete password after connection");
			} else {
				// Start scanning for the target lock
				esp_err_t scan_ret = prepare_scan_for_lock(mac, secret_key, LOCK_CMD_DELETE_PASSWORD, &del_params);
				if (scan_ret != ESP_OK) {
					log_error("Control topic: Failed to prepare scan: %s", esp_err_to_name(scan_ret));
					pending_lock_command.is_valid = false;
				} else {
					log_info("Control topic: Will delete password after connection");
				}
			}
		}
		
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	
	// Handle PASS command (add password)
	if (has_pass) {
		cJSON *pass_item = cJSON_GetObjectItem(json, "PASS");
		if (!cJSON_IsString(pass_item)) {
			log_error("Control topic: PASS must be a string");
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		
		const char *pass_str = pass_item->valuestring;
		log_info("Control topic: PASS = %s", pass_str);
		
		// Parse PASS string: 
		// - "021196,0,0" (permanent password, no time limit)
		// - "021196,1764295983,1764299583" (temporary password with Unix timestamp in seconds)
		// - "021196,1764141300000,1764141600000" (temporary password with Unix timestamp in milliseconds)
		char password[7] = {0};
		uint32_t valid_from = 0;
		uint32_t valid_to = 0;
		
		// Parse password string
		char *pass_copy = (char *)malloc(strlen(pass_str) + 1);
		if (pass_copy == NULL) {
			log_error("Control topic: Memory allocation failed");
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		strcpy(pass_copy, pass_str);
		
		// Parse password (first 6 digits)
		char *token = strtok(pass_copy, ",");
		if (token == NULL || strlen(token) != 6) {
			log_error("Control topic: Invalid password format in PASS");
			free(pass_copy);
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		strncpy(password, token, 6);
		password[6] = '\0';
		
		// Parse valid_from timestamp
		// If > 2147483648 (2^31), assume it's milliseconds and convert to seconds
		// Otherwise, assume it's already in seconds (Unix timestamp)
		token = strtok(NULL, ",");
		if (token != NULL && strcmp(token, "0") != 0) {
			uint64_t valid_from_raw = strtoull(token, NULL, 10);
			if (valid_from_raw > 2147483648ULL) {
				// Timestamp in milliseconds, convert to seconds
				valid_from = (uint32_t)(valid_from_raw / 1000);
				log_info("Control topic: ValidFrom parsed as milliseconds: %llu -> %" PRIu32 " seconds", 
				         valid_from_raw, valid_from);
			} else {
				// Timestamp already in seconds (Unix timestamp)
				valid_from = (uint32_t)valid_from_raw;
				log_info("Control topic: ValidFrom parsed as seconds: %" PRIu32, valid_from);
			}
		}
		
		// Parse valid_to timestamp
		// If > 2147483648 (2^31), assume it's milliseconds and convert to seconds
		// Otherwise, assume it's already in seconds (Unix timestamp)
		token = strtok(NULL, ",");
		if (token != NULL && strcmp(token, "0") != 0) {
			uint64_t valid_to_raw = strtoull(token, NULL, 10);
			if (valid_to_raw > 2147483648ULL) {
				// Timestamp in milliseconds, convert to seconds
				valid_to = (uint32_t)(valid_to_raw / 1000);
				log_info("Control topic: ValidTo parsed as milliseconds: %llu -> %" PRIu32 " seconds", 
				         valid_to_raw, valid_to);
			} else {
				// Timestamp already in seconds (Unix timestamp)
				valid_to = (uint32_t)valid_to_raw;
				log_info("Control topic: ValidTo parsed as seconds: %" PRIu32, valid_to);
			}
		}
		
		free(pass_copy);
		
		if (valid_from > 0 || valid_to > 0) {
			log_info("Control topic: Password=%s (TEMPORARY), ValidFrom=%" PRIu32 " (Unix timestamp), ValidTo=%" PRIu32 " (Unix timestamp)", 
			         password, valid_from, valid_to);
		} else {
			log_info("Control topic: Password=%s (PERMANENT), ValidFrom=0 (unlimited), ValidTo=0 (unlimited)", password);
		}
		
		// Parse KEYID if provided (optional)
		uint32_t key_id = 0x80000000 | (esp_random() & 0x7FFFFFFF);  // Default: random
		if (cJSON_HasObjectItem(json, "KEYID")) {
			cJSON *keyid_item = cJSON_GetObjectItem(json, "KEYID");
			if (cJSON_IsString(keyid_item)) {
				char *endptr = NULL;
				unsigned long parsed_key_id = strtoul(keyid_item->valuestring, &endptr, 10);
				
				// Validate: check for parse errors (endptr should point to end of string)
				if (endptr != NULL && *endptr == '\0' && parsed_key_id != ULONG_MAX && parsed_key_id > 0 && parsed_key_id <= 0xFFFFFFFFUL) {
					key_id = (uint32_t)parsed_key_id;
					log_info("Control topic: KEYID from MQTT (string): 0x%08" PRIx32 " (%" PRIu32 ")", key_id, key_id);
				} else {
					log_error("Control topic: Invalid KEYID string '%s', using random instead", keyid_item->valuestring);
					key_id = 0x80000000 | (esp_random() & 0x7FFFFFFF);
				}
			} else if (cJSON_IsNumber(keyid_item)) {
				long long num_value = keyid_item->valueint;
				if (num_value > 0 && num_value <= 0xFFFFFFFFLL) {
					key_id = (uint32_t)num_value;
					log_info("Control topic: KEYID from MQTT (number): 0x%08" PRIx32 " (%" PRIu32 ")", key_id, key_id);
				} else {
					log_error("Control topic: Invalid KEYID number %lld (out of range), using random instead", num_value);
					key_id = 0x80000000 | (esp_random() & 0x7FFFFFFF);
				}
			} else {
				log_error("Control topic: KEYID item is not string or number, using random instead");
				key_id = 0x80000000 | (esp_random() & 0x7FFFFFFF);
			}
		} else {
			log_info("Control topic: KEYID not provided, using random: 0x%08" PRIx32, key_id);
		}
		
		// Check if already connected to target lock
		bool is_connected_to_target = false;
		uint8_t connected_mac[6] = {0};
		
		if (BLE_LockClient_getState() == BLE_LOCK_STATE_CONNECTED) {
			if (BLE_LockClient_getConnectedMac(connected_mac)) {
				if (memcmp(connected_mac, mac, 6) == 0) {
					is_connected_to_target = true;
					log_info("Control topic: Already connected to target lock MAC=%02X:%02X:%02X:%02X:%02X:%02X",
					         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
				}
			}
		}
		
		// If connected and has session_key, send command immediately
		if (is_connected_to_target && BLE_LockClient_hasSessionKey()) {
			log_info("Control topic: Connected and has session_key, sending ADD_PASSWORD command immediately...");
			
			// Save to pending command FIRST so response callback can publish the result
			memcpy(pending_lock_command.mac, mac, 6);
			memcpy(pending_lock_command.secret_key, secret_key, 16);
			pending_lock_command.command_type = LOCK_CMD_ADD_PASSWORD;
			strncpy(pending_lock_command.params.password.password, password, 6);
			pending_lock_command.params.password.password[6] = '\0';
			pending_lock_command.params.password.valid_from = valid_from;
			pending_lock_command.params.password.valid_to = valid_to;
			pending_lock_command.params.password.key_id = key_id;
			pending_lock_command.is_valid = true;
			
			// Convert timestamps to device time format
			uint32_t valid_from_device = (valid_from > 0) ? 
				BLE_LockClient_convertTimestamp(valid_from) : 0;
			uint32_t valid_to_device = (valid_to > 0) ? 
				BLE_LockClient_convertTimestamp(valid_to) : 0;
			
			esp_err_t ret = BLE_LockClient_cmdAddPassword(
				key_id, KEY_PERM_ADMIN, 1, 0,  // key_id, permission, enable, duress
				valid_from_device, valid_to_device, 
				password, 6
			);
			
			if (ret != ESP_OK) {
				log_error("Control topic: Failed to send add password command: %s", esp_err_to_name(ret));
				// Keep pending command for retry
			} else {
				log_info("Control topic: *** ADD_PASSWORD command (0x0D) sent successfully to connected lock ***");
				log_info("Control topic: Pending command saved - response callback will publish result");
			}
		} else {
			// Not connected or no session_key - need to scan and connect first
			log_info("Control topic: Need to connect to lock first, then add password");
			
			// Prepare password command parameters
			lock_password_params_t pass_params = {
				.password = {0},
				.valid_from = valid_from,
				.valid_to = valid_to,
				.key_id = key_id
			};
			strncpy(pass_params.password, password, 6);
			pass_params.password[6] = '\0';
			
			// Check if already processing same MAC
			if (is_already_processing_same_mac(mac)) {
				log_info("Control topic: Already processing same MAC, updating pending command...");
				
				// Update pending command
				memcpy(pending_lock_command.mac, mac, 6);
				memcpy(pending_lock_command.secret_key, secret_key, 16);
				pending_lock_command.command_type = LOCK_CMD_ADD_PASSWORD;
				strncpy(pending_lock_command.params.password.password, password, 6);
				pending_lock_command.params.password.password[6] = '\0';
				pending_lock_command.params.password.valid_from = valid_from;
				pending_lock_command.params.password.valid_to = valid_to;
				pending_lock_command.params.password.key_id = key_id;
				pending_lock_command.is_valid = true;
				
				log_info("Control topic: Pending command updated - will add password after connection");
			} else {
				// Start scanning for the target lock
				esp_err_t scan_ret = prepare_scan_for_lock(mac, secret_key, LOCK_CMD_ADD_PASSWORD, &pass_params);
				if (scan_ret != ESP_OK) {
					log_error("Control topic: Failed to prepare scan: %s", esp_err_to_name(scan_ret));
					pending_lock_command.is_valid = false;
				} else {
					log_info("Control topic: Will add password after connection");
				}
			}
		}
		
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	
	// Handle UNLOCK command (if PASS not present)
	if (!has_unlock) {
		log_error("Control topic: UNLOCK field not found");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	
	cJSON *unlock_item = cJSON_GetObjectItem(json, "UNLOCK");
	int unlock_action = 0;  // 0 = đóng, 1 = mở
	
	if (cJSON_IsNumber(unlock_item)) {
		unlock_action = unlock_item->valueint;
	} else if (cJSON_IsString(unlock_item)) {
		unlock_action = (strcmp(unlock_item->valuestring, "1") == 0) ? 1 : 0;
	} else {
		log_error("Control topic: UNLOCK must be number or string");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	
	log_info("Control topic: UNLOCK = %d (%s)", unlock_action, unlock_action == 1 ? "OPEN" : "CLOSE");
	
	// Note: If UNLOCK=0, we will still connect to the lock but won't send unlock command
	// This allows the system to connect to different locks flexibly based on MQTT data
	
	// ========================================================================
	// STEP 1: Check if we're already connected to the target lock
	// ========================================================================
	bool is_connected_to_target = false;
	uint8_t connected_mac[6] = {0};
	
	if (BLE_LockClient_getState() == BLE_LOCK_STATE_CONNECTED) {
		if (BLE_LockClient_getConnectedMac(connected_mac)) {
			if (memcmp(connected_mac, mac, 6) == 0) {
				is_connected_to_target = true;
				log_info("Control topic: Already connected to target lock MAC=%02X:%02X:%02X:%02X:%02X:%02X",
				         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
			}
		}
	}
	
	// ========================================================================
	// STEP 2: If connected to target lock, handle command based on UNLOCK value
	// ========================================================================
	if (is_connected_to_target) {
		// Update comm_key in case it changed
		esp_err_t ret = BLE_LockClient_setCommKey(secret_key, true);
		if (ret != ESP_OK) {
			log_error("Control topic: Failed to update comm_key: %s", esp_err_to_name(ret));
		} else {
			log_info("Control topic: comm_key updated successfully");
		}
		
		// Only send unlock command if UNLOCK=1
		if (unlock_action == 1) {
			// Check if we have session_key (from previous CMD_CONNECT)
			if (BLE_LockClient_hasSessionKey()) {
				// Have session_key, can send unlock immediately
				log_info("Control topic: Has session_key, sending unlock (0x06) command directly...");
				ret = BLE_LockClient_cmdUnlock();
				if (ret != ESP_OK) {
					log_error("Control topic: Failed to send unlock command: %s", esp_err_to_name(ret));
					// Save to pending for retry
					memcpy(pending_lock_command.mac, mac, 6);
					memcpy(pending_lock_command.secret_key, secret_key, 16);
					pending_lock_command.command_type = LOCK_CMD_UNLOCK;
					pending_lock_command.params.unlock.unlock_action = unlock_action;
					pending_lock_command.is_valid = true;
				} else {
					log_info("Control topic: *** UNLOCK command (0x06) sent successfully to connected lock ***");
				}
			} else {
				// No session_key, need to send CMD_CONNECT first
				log_info("Control topic: No session_key, need to send CMD_CONNECT first, then unlock");
				// Save command to pending for execution after CMD_CONNECT
	memcpy(pending_lock_command.mac, mac, 6);
	memcpy(pending_lock_command.secret_key, secret_key, 16);
	pending_lock_command.command_type = LOCK_CMD_UNLOCK;
	pending_lock_command.params.unlock.unlock_action = unlock_action;
	pending_lock_command.is_valid = true;
	
				// Send CMD_CONNECT to get session_key
				time_t now;
				time(&now);
				uint32_t current_time = (now > 0) ? (uint32_t)now : 0;
				ret = BLE_LockClient_cmdConnect(current_time);
				if (ret != ESP_OK) {
					log_error("Control topic: Failed to send CMD_CONNECT: %s", esp_err_to_name(ret));
					pending_lock_command.is_valid = false;
				} else {
					log_info("Control topic: CMD_CONNECT sent, will unlock after receiving session_key");
				}
			}
		} else {
			// UNLOCK=0: Publish lock status = "lock" (close lock)
			log_info("Control topic: UNLOCK=0, lock command (close lock)");
			
			// Format MAC address as string without colons: A4C138D5CCD3
			char mac_str[13] = {0};
			sprintf(mac_str, "%02X%02X%02X%02X%02X%02X",
	         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
	
			// Get current timestamp in milliseconds
			time_t now;
			time(&now);
			uint64_t timestamp_ms = (uint64_t)now * 1000;  // Convert to milliseconds
			
			// Publish lock status
			MQTT_PublishLockStatus("lock", mac_str, timestamp_ms);
			log_info("Control topic: Lock status published: lock, MAC=%s, timestamp=%llu", mac_str, timestamp_ms);
			
			// Clear any pending command since we don't need to do anything
			pending_lock_command.is_valid = false;
		}
		
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	
	// ========================================================================
	// STEP 3: Not connected to target lock - need to scan and connect
	// ========================================================================
	log_info("Control topic: Need to connect to target lock MAC=%02X:%02X:%02X:%02X:%02X:%02X",
	         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
	
	// Check if we're already processing the same MAC (scanning or connecting)
	if (is_already_processing_same_mac(mac)) {
		log_info("Control topic: Already processing same MAC, updating pending command...");
		
		// Update pending command with new parameters
		memcpy(pending_lock_command.mac, mac, 6);
		memcpy(pending_lock_command.secret_key, secret_key, 16);
		pending_lock_command.command_type = LOCK_CMD_UNLOCK;
		pending_lock_command.params.unlock.unlock_action = unlock_action;
		pending_lock_command.is_valid = true;
		
		if (unlock_action == 1) {
			log_info("Control topic: Pending command updated - will send unlock after connection");
	} else {
			log_info("Control topic: Pending command updated - will connect but not unlock (UNLOCK=0)");
		}
		
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	
	// Note: Disconnect was already handled at the beginning if needed
	// Prepare unlock command parameters
	// Note: We save unlock_action even if it's 0, so we know not to send unlock command after connection
	lock_unlock_params_t unlock_params = {
		.unlock_action = unlock_action
	};
	
	// Start scanning for the target lock
	// This will connect to the lock, and after CMD_CONNECT succeeds,
	// PROTO_executePendingLockCommand() will check unlock_action:
	// - If unlock_action=1: send unlock command
	// - If unlock_action=0: do nothing (just connected, no command sent)
	esp_err_t scan_ret = prepare_scan_for_lock(mac, secret_key, LOCK_CMD_UNLOCK, &unlock_params);
	if (scan_ret != ESP_OK) {
		log_error("Control topic: Failed to prepare scan: %s", esp_err_to_name(scan_ret));
		pending_lock_command.is_valid = false;
	} else {
		if (unlock_action == 1) {
			log_info("Control topic: Will send unlock command after connection");
		} else {
			log_info("Control topic: Will connect to lock but not send unlock command (UNLOCK=0)");
		}
	}
	
	cJSON_Delete(json);
	cJSON_Delete(outer_json);
}

/*******************************************************************************
 * Process Lock Status Topic
 * Format: {"d":"{\"SECRET_KEY\":\"1234567891234567\",\"MAC\":\"A4:C1:38:E1:EC:4D\"}"}
 * Purpose: Connect to lock (no command, just establish connection)
 ******************************************************************************/
void PROTO_processLockStatusTopic(char *data)
{
	log_info("Processing lock_status topic message: %s", data);
	
	if (data == NULL || strlen(data) == 0) {
		log_error("Lock status topic: Empty data");
		return;
	}
	
	// Parse lớp JSON ngoài: {"d":"..."}
	cJSON *outer_json = cJSON_Parse(data);
	if (outer_json == NULL) {
		log_error("Lock status topic: Invalid JSON format (outer)");
		return;
	}
	
	// Lấy field "d" (là một JSON string)
	if (!cJSON_HasObjectItem(outer_json, "d")) {
		log_error("Lock status topic: Field 'd' not found in outer JSON");
		cJSON_Delete(outer_json);
		return;
	}
	
	cJSON *d_item = cJSON_GetObjectItem(outer_json, "d");
	if (!cJSON_IsString(d_item)) {
		log_error("Lock status topic: Field 'd' must be a string");
		cJSON_Delete(outer_json);
		return;
	}
	
	// Parse lớp JSON trong từ giá trị của "d"
	char *inner_json_str = d_item->valuestring;
	log_info("Lock status topic: Inner JSON string: %s", inner_json_str);
	
	cJSON *json = cJSON_Parse(inner_json_str);
	if (json == NULL) {
		log_error("Lock status topic: Invalid JSON format (inner)");
		cJSON_Delete(outer_json);
		return;
	}
	
	// Parse MAC address
	uint8_t mac[6] = {0};
	if (!cJSON_HasObjectItem(json, "MAC")) {
		log_error("Lock status topic: MAC field not found");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	cJSON *mac_item = cJSON_GetObjectItem(json, "MAC");
	if (!cJSON_IsString(mac_item)) {
		log_error("Lock status topic: MAC must be a string");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	if (!parse_mac_address(mac_item->valuestring, mac)) {
		log_error("Lock status topic: Failed to parse MAC address");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	log_info("Lock status topic: MAC = %02X:%02X:%02X:%02X:%02X:%02X", 
	         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
	
	// Parse SECRET_KEY
	uint8_t secret_key[16] = {0};
	if (!cJSON_HasObjectItem(json, "SECRET_KEY")) {
		log_error("Lock status topic: SECRET_KEY field not found");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	cJSON *key_item = cJSON_GetObjectItem(json, "SECRET_KEY");
	if (!cJSON_IsString(key_item)) {
		log_error("Lock status topic: SECRET_KEY must be a string");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	if (!parse_secret_key(key_item->valuestring, secret_key)) {
		log_error("Lock status topic: Failed to parse SECRET_KEY");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	log_info("Lock status topic: SECRET_KEY received (16 bytes)");
	
	// Set comm_key from SECRET_KEY
	esp_err_t ret = BLE_LockClient_setCommKey(secret_key, true);  // is_activated = true
	if (ret != ESP_OK) {
		log_error("Lock status topic: Failed to set comm_key: %s", esp_err_to_name(ret));
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	log_info("Lock status topic: comm_key set successfully");
	
	// Check if already connected to target lock
	bool is_connected_to_target = false;
	uint8_t connected_mac[6] = {0};
	
	if (BLE_LockClient_getState() == BLE_LOCK_STATE_CONNECTED) {
		if (BLE_LockClient_getConnectedMac(connected_mac)) {
			if (memcmp(connected_mac, mac, 6) == 0) {
				is_connected_to_target = true;
				log_info("Lock status topic: Already connected to target lock MAC=%02X:%02X:%02X:%02X:%02X:%02X",
				         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
			}
		}
	}
	
	// If already connected to target, just update comm_key and return
	if (is_connected_to_target) {
		log_info("Lock status topic: Already connected to target lock, comm_key updated");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	
	// Check if need to disconnect from current lock
	if (need_to_switch_lock(mac)) {
		log_info("Lock status topic: Different lock detected, disconnecting from current lock immediately...");
		disconnect_current_lock();
	}
	
	// Check if already processing same MAC
	if (is_already_processing_same_mac(mac)) {
		log_info("Lock status topic: Already processing same MAC, updating pending command...");
		
		// Update pending command (just connection, no specific command)
		memcpy(pending_lock_command.mac, mac, 6);
		memcpy(pending_lock_command.secret_key, secret_key, 16);
		pending_lock_command.command_type = LOCK_CMD_NONE;
		pending_lock_command.is_valid = true;
		
		log_info("Lock status topic: Pending command updated - will connect to lock");
	} else {
		// Start scanning for the target lock (no command, just connect)
		lock_unlock_params_t dummy_params = {0};  // Dummy params for LOCK_CMD_NONE
		esp_err_t scan_ret = prepare_scan_for_lock(mac, secret_key, LOCK_CMD_NONE, &dummy_params);
		if (scan_ret != ESP_OK) {
			log_error("Lock status topic: Failed to prepare scan: %s", esp_err_to_name(scan_ret));
			pending_lock_command.is_valid = false;
		} else {
			log_info("Lock status topic: Will connect to lock after scan");
		}
	}
	
	cJSON_Delete(json);
	cJSON_Delete(outer_json);
}

/*******************************************************************************
 * Process Config Topic
 * Format: {"PASS": "225588,0,0", "SECRET_KEY": "1234567891234567", "MAC": "A4:C1:38:E1:EC:4D"}
 *         {"CARD": 1, "SECRET_KEY": "1234567891234567", "MAC": "A4:C1:38:E1:EC:4D"}
 ******************************************************************************/
void PROTO_processConfigTopic(char *data)
{
	log_info("Processing config topic message: %s", data);
	
	if (data == NULL || strlen(data) == 0) {
		log_error("Config topic: Empty data");
		return;
	}
	
	// Parse lớp JSON ngoài: {"d":"..."}
	cJSON *outer_json = cJSON_Parse(data);
	if (outer_json == NULL) {
		log_error("Config topic: Invalid JSON format (outer)");
		return;
	}
	
	// Lấy field "d" (là một JSON string)
	if (!cJSON_HasObjectItem(outer_json, "d")) {
		log_error("Config topic: Field 'd' not found in outer JSON");
		cJSON_Delete(outer_json);
		return;
	}
	
	cJSON *d_item = cJSON_GetObjectItem(outer_json, "d");
	if (!cJSON_IsString(d_item)) {
		log_error("Config topic: Field 'd' must be a string");
		cJSON_Delete(outer_json);
		return;
	}
	
	// Parse lớp JSON trong từ giá trị của "d"
	char *inner_json_str = d_item->valuestring;
	log_info("Config topic: Inner JSON string: %s", inner_json_str);
	
	cJSON *json = cJSON_Parse(inner_json_str);
	if (json == NULL) {
		log_error("Config topic: Invalid JSON format (inner)");
		cJSON_Delete(outer_json);
		return;
	}
	
	// Parse MAC address
	uint8_t mac[6] = {0};
	if (!cJSON_HasObjectItem(json, "MAC")) {
		log_error("Config topic: MAC field not found");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	cJSON *mac_item = cJSON_GetObjectItem(json, "MAC");
	if (!cJSON_IsString(mac_item)) {
		log_error("Config topic: MAC must be a string");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	if (!parse_mac_address(mac_item->valuestring, mac)) {
		log_error("Config topic: Failed to parse MAC address");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	log_info("Config topic: MAC = %02X:%02X:%02X:%02X:%02X:%02X", 
	         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
	
	// ========================================================================
	// IMMEDIATE ACTION: Disconnect from current lock if it's a different MAC
	// This ensures we disconnect immediately when switching to a new lock
	// ========================================================================
	if (need_to_switch_lock(mac)) {
		log_info("Config topic: Different lock detected, disconnecting from current lock immediately...");
		disconnect_current_lock();
	}
	
	// Parse SECRET_KEY
	uint8_t secret_key[16] = {0};
	if (!cJSON_HasObjectItem(json, "SECRET_KEY")) {
		log_error("Config topic: SECRET_KEY field not found");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	cJSON *key_item = cJSON_GetObjectItem(json, "SECRET_KEY");
	if (!cJSON_IsString(key_item)) {
		log_error("Config topic: SECRET_KEY must be a string");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	if (!parse_secret_key(key_item->valuestring, secret_key)) {
		log_error("Config topic: Failed to parse SECRET_KEY");
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	log_info("Config topic: SECRET_KEY received (16 bytes)");
	
	// Set comm_key from SECRET_KEY
	esp_err_t ret = BLE_LockClient_setCommKey(secret_key, true);  // is_activated = true
	if (ret != ESP_OK) {
		log_error("Config topic: Failed to set comm_key: %s", esp_err_to_name(ret));
		cJSON_Delete(json);
		cJSON_Delete(outer_json);
		return;
	}
	log_info("Config topic: comm_key set successfully");
	
	// Handle PASS command
	if (cJSON_HasObjectItem(json, "PASS")) {
		cJSON *pass_item = cJSON_GetObjectItem(json, "PASS");
		if (!cJSON_IsString(pass_item)) {
			log_error("Config topic: PASS must be a string");
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		
		const char *pass_str = pass_item->valuestring;
		log_info("Config topic: PASS = %s", pass_str);
		
		// Parse PASS string: "225588,0,0" or "668899,1764141300000,1764141600000"
		char password[7] = {0};
		uint32_t valid_from = 0;
		uint32_t valid_to = 0;
		
		// Parse password string
		char *pass_copy = (char *)malloc(strlen(pass_str) + 1);
		if (pass_copy == NULL) {
			log_error("Config topic: Memory allocation failed");
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		strcpy(pass_copy, pass_str);
		
		// Parse password (first 6 digits)
		char *token = strtok(pass_copy, ",");
		if (token == NULL || strlen(token) != 6) {
			log_error("Config topic: Invalid password format in PASS");
			free(pass_copy);
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		strncpy(password, token, 6);
		password[6] = '\0';
		
		// Parse valid_from
		token = strtok(NULL, ",");
		if (token != NULL) {
			uint64_t valid_from_raw = strtoull(token, NULL, 10);
			if (valid_from_raw > 2147483648ULL) {
				valid_from = (uint32_t)(valid_from_raw / 1000);
			} else {
				valid_from = (uint32_t)valid_from_raw;
			}
		}
		
		// Parse valid_to
		token = strtok(NULL, ",");
		if (token != NULL) {
			uint64_t valid_to_raw = strtoull(token, NULL, 10);
			if (valid_to_raw > 2147483648ULL) {
				valid_to = (uint32_t)(valid_to_raw / 1000);
			} else {
				valid_to = (uint32_t)valid_to_raw;
			}
		}
		
		free(pass_copy);
		
		log_info("Config topic: Password=%s, ValidFrom=%" PRIu32 ", ValidTo=%" PRIu32, 
		         password, valid_from, valid_to);
		
		// Parse KEYID if provided (optional)
		uint32_t key_id = 0;  // 0 = not provided, will use random in execute function
		if (cJSON_HasObjectItem(json, "KEYID")) {
			cJSON *keyid_item = cJSON_GetObjectItem(json, "KEYID");
			if (cJSON_IsString(keyid_item)) {
				char *endptr = NULL;
				unsigned long parsed_key_id = strtoul(keyid_item->valuestring, &endptr, 10);
				
				// Validate: check for parse errors (endptr should point to end of string)
				if (endptr != NULL && *endptr == '\0' && parsed_key_id != ULONG_MAX && parsed_key_id > 0 && parsed_key_id <= 0xFFFFFFFFUL) {
					key_id = (uint32_t)parsed_key_id;
					log_info("Config topic: KEYID from MQTT (string): 0x%08" PRIx32 " (%" PRIu32 ")", key_id, key_id);
				} else {
					log_error("Config topic: Invalid KEYID string '%s', will use random instead", keyid_item->valuestring);
					key_id = 0;  // Will use random in execute function
				}
			} else if (cJSON_IsNumber(keyid_item)) {
				long long num_value = keyid_item->valueint;
				if (num_value > 0 && num_value <= 0xFFFFFFFFLL) {
					key_id = (uint32_t)num_value;
					log_info("Config topic: KEYID from MQTT (number): 0x%08" PRIx32 " (%" PRIu32 ")", key_id, key_id);
				} else {
					log_error("Config topic: Invalid KEYID number %lld (out of range), will use random instead", num_value);
					key_id = 0;  // Will use random in execute function
				}
			} else {
				log_error("Config topic: KEYID item is not string or number, will use random instead");
				key_id = 0;  // Will use random in execute function
			}
		} else {
			log_info("Config topic: KEYID not provided, will use random");
		}
		
		// Check if we're already processing the same MAC
		if (is_already_processing_same_mac(mac)) {
			log_info("Config topic: Already processing same MAC, updating pending command...");
			
			// Update pending command with new parameters
		memcpy(pending_lock_command.mac, mac, 6);
		memcpy(pending_lock_command.secret_key, secret_key, 16);
		pending_lock_command.command_type = LOCK_CMD_ADD_PASSWORD;
		strncpy(pending_lock_command.params.password.password, password, 6);
		pending_lock_command.params.password.password[6] = '\0';
		pending_lock_command.params.password.valid_from = valid_from;
		pending_lock_command.params.password.valid_to = valid_to;
			pending_lock_command.params.password.key_id = key_id;
		pending_lock_command.is_valid = true;
		
			log_info("Config topic: Pending command updated - will add password after connection");
			
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		
		// Note: Disconnect was already handled at the beginning if needed
		// Prepare password command parameters
		lock_password_params_t pass_params = {
			.password = {0},
			.valid_from = valid_from,
			.valid_to = valid_to,
			.key_id = key_id
		};
		strncpy(pass_params.password, password, 6);
		pass_params.password[6] = '\0';
		
		// Start scanning for the target lock
		esp_err_t scan_ret = prepare_scan_for_lock(mac, secret_key, LOCK_CMD_ADD_PASSWORD, &pass_params);
		if (scan_ret != ESP_OK) {
			log_error("Config topic: Failed to prepare scan: %s", esp_err_to_name(scan_ret));
			pending_lock_command.is_valid = false;
		}
	}
	// Handle CARD command
	else if (cJSON_HasObjectItem(json, "CARD")) {
		cJSON *card_item = cJSON_GetObjectItem(json, "CARD");
		int card_action = 0;
		
		if (cJSON_IsNumber(card_item)) {
			card_action = card_item->valueint;
		} else if (cJSON_IsString(card_item)) {
			card_action = (strcmp(card_item->valuestring, "1") == 0) ? 1 : 0;
		} else {
			log_error("Config topic: CARD must be number or string");
			cJSON_Delete(json);
			cJSON_Delete(outer_json);
			return;
		}
		
		log_info("Config topic: CARD = %d (%s)", card_action, card_action == 1 ? "ADD" : "DELETE");
		
		if (card_action == 1) {
			// Check if we're already processing the same MAC
			if (is_already_processing_same_mac(mac)) {
				log_info("Config topic: Already processing same MAC, updating pending command...");
				
				// Update pending command with new parameters
			memcpy(pending_lock_command.mac, mac, 6);
			memcpy(pending_lock_command.secret_key, secret_key, 16);
			pending_lock_command.command_type = LOCK_CMD_ADD_CARD;
			pending_lock_command.params.card.card_action = card_action;
			pending_lock_command.is_valid = true;
			
				log_info("Config topic: Pending command updated - will add card after connection");
				
				cJSON_Delete(json);
				cJSON_Delete(outer_json);
				return;
			}
			
			// Note: Disconnect was already handled at the beginning if needed
			// Prepare card command parameters
			lock_card_params_t card_params = {
				.card_action = card_action
			};
			
			// Start scanning for the target lock
			esp_err_t scan_ret = prepare_scan_for_lock(mac, secret_key, LOCK_CMD_ADD_CARD, &card_params);
			if (scan_ret != ESP_OK) {
				log_error("Config topic: Failed to prepare scan: %s", esp_err_to_name(scan_ret));
				pending_lock_command.is_valid = false;
			}
		} else {
			log_info("Config topic: DELETE card action (CARD=0) - Not implemented yet");
		}
	} else {
		log_error("Config topic: Neither PASS nor CARD field found");
	}
	
	cJSON_Delete(json);
	cJSON_Delete(outer_json);
}

/*******************************************************************************
 * Process Certificate
 ******************************************************************************/
void PROTO_processCertificate(char* topic, char* data)
{
	char* part1 = NULL, *part2 = NULL, *part3 = NULL;
	part1 = strtok(topic, "/");if(part1 == NULL) return;
	part2 = strtok(NULL, "/");if(part2 == NULL) return;
	part3 = strtok(NULL, "/");if(part3 == NULL) return;
#ifdef AWS_PHASE_PRODUCTION
	log_info("%s %s %s", part1, part2, part3);
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	char *part4 = NULL;
	part4 = strtok(NULL, "/");if(part4 == NULL) return;
	log_info("%s %s %s %s", part1, part2, part3, part4);
#endif
	//can sua lai theo fomat moi co filter product Id
#ifdef AWS_PHASE_PRODUCTION
	if(strcmp(part3, g_product_Id) != 0) return;
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	if(strcmp(part4, g_product_Id) != 0) return;
#endif

#ifdef AWS_PHASE_PRODUCTION
	if(strcmp(part2, "getcert") == 0)
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	if(strcmp(part3, "getcert") == 0)
#endif
	{
		cJSON *msgObject = cJSON_Parse(data);
		if(msgObject == NULL) return;
		if(cJSON_HasObjectItem(msgObject, "status"))
		{
			int status = cJSON_GetObjectItem(msgObject, "status")->valueint;
			log_info("status get cert: %d", status);
			if(status == 1)
			{
				log_info("only get cert one time for code test");
				if (info_active.checkBleMesh) BLE_Mesh_releaseBleMesh();
				else BLE_releaseBle();
				if(cJSON_HasObjectItem(msgObject, "payload"))
				{
					cJSON *payload = cJSON_GetObjectItem(msgObject, "payload");
					if(cJSON_HasObjectItem(payload, "link"))
					{
						cJSON *link = cJSON_GetObjectItem(payload, "link");
						if(link->type == cJSON_Array)
						{
							if(cJSON_GetArraySize(link) == 2)
							{
								char* link1 = cJSON_GetStringValue(cJSON_GetArrayItem(link, 0));
								char* link2 = cJSON_GetStringValue(cJSON_GetArrayItem(link, 1));
								char* linkCert = NULL; char* linkKey = NULL;
								if(strstr(link1, ".crt") != NULL && strstr(link2, ".key") != NULL)
								{
									linkCert = link1;
									linkKey = link2;
								}
								else if(strstr(link1, ".key") != NULL && strstr(link2, ".crt") != NULL){
									linkCert = link2;
									linkKey = link1;
								}
								if(linkCert != NULL && linkKey != NULL && pMqttCertKey == NULL)
								{
									pMqttCertKey = (mqtt_certKey_t*)calloc(1,sizeof(mqtt_certKey_t));
									if(pMqttCertKey != NULL)
									{	
										lenCert = 0;
										lenKey = 0;
										log_info("link cert: %s",linkCert);
										if(Http_downloadFileCertificate(linkCert) == true)
										{
											log_info("%s",pMqttCertKey->cert);
											// log_info("Free heap: %d bytes\n", xPortGetFreeHeapSize());
											log_info("link key: %s", linkKey);

											if(Http_downloadFileKeyMqtt(linkKey) == true)
											{
												log_info("%s",pMqttCertKey->key);
												log_info("%d %d",lenCert, lenKey);
												MqttHandle_startCheckNewCerificate();
											}
										}
										// free(pMqttCertKey);
									}
								}
							}
						}
					}
				}
			}
		}
		cJSON_Delete(msgObject);
	}
#ifdef AWS_PHASE_PRODUCTION
	else if(strcmp(part2, "confirm") == 0)
#elif defined(AWS_PHASE_DEVERLOP) || defined(AWS_PHASE_STAGING)
	else if(strcmp(part3, "confirm") == 0)
#endif
	{
		cJSON *msgObject = cJSON_Parse(data);
		if(msgObject == NULL) return;
		if(cJSON_HasObjectItem(msgObject, "status"))
		{
			int status = cJSON_GetObjectItem(msgObject, "status")->valueint;
			log_info("status confirm: %d", status);
			if(status == 1)
			{
				if(cJSON_HasObjectItem(msgObject, "payload"))
				{
					cJSON *payload = cJSON_GetObjectItem(msgObject, "payload");
					if(cJSON_HasObjectItem(payload,"message"))
					{
						if(strcmp("OK",cJSON_GetObjectItem(payload, "message")->valuestring) == 0)
						{
							log_info("confirm ok");
							if(FlashHandler_saveCertKeyMqttInStore() == true)
							{
								FlashHandler_saveEnvironmentMqttInStore();
								g_mqttHaveNewCertificate = true;
								log_info("restart esp after 1s");
                                vTaskDelay(1000/portTICK_PERIOD_MS);
								ESP_resetChip();
							}
						}
					}
				}
			}
		}
		cJSON_Delete(msgObject);
	}
	else return;
}

/*******************************************************************************
 * Flash Functions
 ******************************************************************************/
bool Flash_saveOldVersionFirmware()
{
    if (FlashHandler_setData(NAME_VERSION_FW_OLD, KEY_VERSION_FW_OLD, &versionFwOld_t, sizeof(versionFwOld_t))){
        log_info("Set old version firmware success");
		return true;
    }
    else {
        log_error("Set old version firmware fail");
		return false;
    }
}

bool Flash_saveStateOtaEsp()
{
    if (FlashHandler_setData(NAME_VERSION_FW_ESP, KEY_VERSION_FW_OLD, &checkStateOtaEsp, sizeof(checkStateOtaEsp))){
        log_info("Set state ota esp success");
		return true;
    }
    else {
        log_error("Set state ota esp fail");
		return false;
    }
}

bool Flash_saveStateEndOta()
{
    if (FlashHandler_setData(NAME_CONFIRM_END_OTA, KEY_VERSION_FW_OLD, &confirmEndOta_t, sizeof(confirmEndOta_t))){
        log_info("Set state end ota success");
		return true;
    }
    else {
        log_error("Set state end ota fail");
		return false;
    }
}

/***********************************************/