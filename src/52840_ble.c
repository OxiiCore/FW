#include <stddef.h>
#include <string.h>
#include <errno.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/kernel.h>

#include <zephyr/settings/settings.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/services/bas.h>
#include <zephyr/bluetooth/services/hrs.h>
#include <zephyr/bluetooth/services/ias.h>




#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/kernel.h>
#include "model_handler.h"
#include "52840_nvs.h"
#include "52840_SMT_Protocol.h"
#include "52840_mesh.h"

#define MSG_SIZE 32
// extern struct nvs_data data;
extern bool reset_required;
extern struct nvs_data data; 
extern struct nvs_fs fs;
extern struct flash_pages_info info;

K_MSGQ_DEFINE(uart_msgq, MSG_SIZE, 20, 4);
static uint8_t ct[256];

extern bool ble;
extern bool app_mesh;
extern bool reset_user;

#define PREFIX "SMT-"
#define SUFFIX_M1 "-M1"
#define SUFFIX_RS "-W1RS"
#define SUFFIX_RS2 "-W1RS2"
#define SUFFIX_M1OTA "-1OTA"
bool delete_config_messh();

uint16_t adrr_gw = 0;
uint16_t adrr_gw_tesst = 0;
uint8_t count_alive = 0;


char* get_bt_address() {
    bt_addr_le_t addr;
    static char addr_str[BT_ADDR_LE_STR_LEN]; // Đảm bảo rằng biến này được duy trì
    // Lấy địa chỉ BLE
    bt_id_get(&addr, NULL);
    // Chuyển đổi địa chỉ thành chuỗi
    bt_addr_le_to_str(&addr, addr_str, sizeof(addr_str));
    // In ra địa chỉ Bluetooth
    printk("MAC: %s\n", addr_str);
    return addr_str;
}
char result[30];

void get_seri(){
	char* address = get_bt_address();
	if(data.mesh ==0){
		snprintf(result, sizeof(result), "%s%s%s", PREFIX, address, SUFFIX_RS);
		printf("result0 %s", address);

	}else if(data.mesh==MESH_RS||data.mesh==9||data.mesh==3){
		snprintf(result, sizeof(result), "%s%s%s", PREFIX, address, SUFFIX_RS);
	}
	else{
		snprintf(result, sizeof(result), "%s%s%s", PREFIX, address, SUFFIX_M1);
	}

}
char result_new[30] ="";
void get_seri_new(){
    printk("[get_seri_new] data.mesh_RS: %d\n", data.mesh_RS);
	char* address = get_bt_address();
	if(data.mesh_RS==0||data.mesh_RS==15||data.mesh_RS==11){
		snprintf(result_new, sizeof(result_new), "%s%s%s", PREFIX, address, SUFFIX_RS);
		printk("address_rs0:  %s\n", address);

	}
	else if(data.mesh_RS==1){
		snprintf(result_new, sizeof(result_new), "%s%s%s", PREFIX, address, SUFFIX_M1);
		printk("address_rs1: %s\n", address);
	}

}


void send_to_app_cts_notify(void);
void send_to_app_infor_to_app_notify(uint8_t state_on_off, uint8_t HW, uint16_t FW, uint16_t Common_v, uint8_t model, uint16_t BH_ative );
static void ct_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	/* TODO: Handle value */
}
static ssize_t read_ct(struct bt_conn *conn, const struct bt_gatt_attr *attr,
		       void *buf, uint16_t len, uint16_t offset)
{
	const char *value = attr->user_data;

	printk("[BLE] GATT READ: len=%d\n", len);

	return bt_gatt_attr_read(conn, attr, buf, len, offset, value,
				 sizeof(ct));
}
int delete_mesh;
static ssize_t write_ct(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			const void *buf, uint16_t len, uint16_t offset,
			uint8_t flags)
{
	uint8_t *value = attr->user_data;

	printk("[BLE] GATT WRITE: len=%d\n", len);

	if (offset + len > sizeof(ct)) {
		printk("[BLE] ERROR: Invalid offset/length\n");
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}
	memcpy(value + offset, buf, len);
	/* In ra giá trị nhận được */
	printk("[BLE] Data: ");
	for (int i = 0; i < len; i++) {
		uint8_t byte = ((const uint8_t*)buf)[i];
		if (byte >= 32 && byte <= 126) {  // Printable ASCII
			printk("%c", byte);
		} else {
			printk("\\x%02X", byte);
		}
	}
	printk("\n");
	processString_timer(buf,len );
	if (len == 7 && memcmp(buf, "_RST:OK", 7) == 0){
		send_to_app_cts_notify();
		printk("Sent to the App\n"); // Đã gửi đến App 
		memset(buf, 0, sizeof(buf));
	}

    // [BLE] Data: _SGW:3,183
    if (len >= 7 && memcmp(buf, "_SGW:", 5) == 0){
       // địa chỉ gateway: 183
        adrr_gw = 0;
        for (int i = 7; i < len; i++) {
            if (((const uint8_t*)buf)[i] >= '0' && ((const uint8_t*)buf)[i] <= '9') {
                adrr_gw = adrr_gw * 10 + (((const uint8_t*)buf)[i] - '0');
            } else {
                break; // Dừng nếu gặp ký tự không phải số
            }
        }
        printk("Received Gateway Address: %d\n", adrr_gw);
        adrr_gw_tesst = adrr_gw;
        count_alive = 0;
        data.GW_ADDR = adrr_gw;
        memset(buf, 0, sizeof(buf));
    }

	if (len >= 8 && memcmp(buf, "_INFOR:OK", 9) == 0){
		update_led_send_to_app();
		send_to_app_infor_to_app_notify(data.send_data_led,HW_VER, FW_VER, COMMON_VER,MODEL_V3, data.BH_nvs  );
		
		memset(buf, 0, sizeof(buf));
	}

    if (len >= 4 && memcmp(buf, "_OTA", 4) == 0){
        
        smp_dfu_init();
        // /* Confirm the image and mark it as applied after the mesh started. */
        dfu_mesh_target_image_confirm();
        
        memset(buf, 0, sizeof(buf));
    }

    if (len >= 4 && memcmp(buf, "_DEL", 4) == 0){
        printk("xoas MESSH \n");
        memset(buf, 0, sizeof(buf));
    }
	
	if (len >= 5 && memcmp(buf, "_END:", 5) == 0 ) {
   		send_to_app_cts_notify();
		data.mesh_RS=1;
        data.mesh_app=true;
        data.Child_look=0;
        delete_data_group();
        k_sleep(K_MSEC(100));
        write_data(); 
        
        app_mesh = true;

        memset(buf, 0, sizeof(buf));
		return len;
	}
}



static uint8_t hrs_blsc;

static void hrmc_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);

	bool notif_enabled = (value == BT_GATT_CCC_NOTIFY);

	printk("HRS notifications %s\n", notif_enabled ? "enabled" : "disabled");
}

static ssize_t read_blsc(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			 void *buf, uint16_t len, uint16_t offset)
{
	return bt_gatt_attr_read(conn, attr, buf, len, offset, &hrs_blsc,
				 sizeof(hrs_blsc));
}

BT_GATT_SERVICE_DEFINE(bt_svc,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_16(0x12AB)),
	BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_16(0xAB02), BT_GATT_CHRC_READ |
				BT_GATT_CHRC_NOTIFY | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
				BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
				read_ct, write_ct, ct),
		BT_GATT_CCC(hrmc_ccc_cfg_changed,
		    (0x01 | 0x02)),
	BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_16(0x12AC)),
);

static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA_BYTES(BT_DATA_UUID16_ALL, BT_UUID_16_ENCODE(0x12AB),BT_UUID_16_ENCODE(0x12AC)),
};
bool connected_ble =false;
struct bt_conn *conn_app;
static void connected(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		printk("[BLE] Connection failed (err 0x%02x)\n", err);
	} else {
		printk("[BLE] ===== CONNECTED =====\n");
		printk("[BLE] Connection handle: %d\n", bt_conn_index(conn));
		printk("[BLE] Connection role: Peripheral\n");
		
		// if(data.time_BH_nvs==true){
		//     send_data_to_level_mobile(7, data.BH_nvs, 0x0001);
		// }
		connected_ble=true;  
		conn_app = conn;
		printk("[BLE] App connection established\n");
	}
}
static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	printk("[BLE] ===== DISCONNECTED =====\n");
	printk("[BLE] Reason: 0x%02x\n", reason);
	printk("[BLE] Connection handle: %d\n", bt_conn_index(conn));
	connected_ble=false;
}
BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
};
// bt_gatt_indicate
uint8_t count_ble_noty =0;
void send_to_app_infor_to_app_notify(uint8_t state_on_off, uint8_t HW, uint16_t FW, uint16_t Common_v, uint8_t model, uint16_t BH_active )
{
	printk("[BLE] Sending info to app\n");
	 char data_infor[50]; // Khai báo mảng để chứa chuỗi, điều chỉnh kích thước phù hợp
    // Định dạng và gán các giá trị vào chuỗi
	

	sprintf(data_infor, "%02X%02X%04X%04X%02X%06X",
    state_on_off, HW, FW, Common_v, model, BH_active);
	size_t data_len_infor = strlen(data_infor);
	
	if (data_len_infor <= sizeof(ct)) {
		memcpy(ct, data_infor, data_len_infor);
	} else {
		printk("[BLE] ERROR: Data too large\n");
		// Xử lý khi dữ liệu quá lớn để truyền đi
	}
    int err = bt_gatt_notify(NULL, &bt_svc.attrs[1], &ct, data_len_infor);
    printk("[BLE] Notify sent, err: %d\n", err);    
}

void send_to_app_cts_notify(void)
{ 
	printk("[BLE] Sending CTS notify\n");
	const char *data = "Reset_OK";
	size_t data_len = strlen(data);
	
	if (data_len <= sizeof(ct)) {
		memcpy(ct, data, data_len);
	} else {
		printk("[BLE] ERROR: Data too large\n");
		// Xử lý khi dữ liệu quá lớn để truyền đi
	}
    int err = bt_gatt_notify(NULL, &bt_svc.attrs[1], &ct, data_len);
    printk("[BLE] CTS sent, err: %d\n", err);    
}
static void bt_ready(int err)
{
	char new_name[20];
	if (err) {
		printk("[BLE] Bluetooth init failed (err %d)\n", err);
		return;
	}
	printk("[BLE] Bluetooth initialized\n");

	err = bt_mesh_init(bt_mesh_dk_prov_init(), model_handler_init());
	if (err) {
		printk("[BLE] Mesh init failed (err %d)\n", err);
		return;
	}
	printk("[BLE] Mesh initialized\n");
	
	if (IS_ENABLED(CONFIG_SETTINGS)) {
		settings_load();
	}

	get_seri_new();
	bt_set_name(result_new);
	printk("[BLE] Device name: %s\n", result_new);
	
	/* This will be a no-op if settings_load() loaded provisioning info */
	bt_mesh_prov_enable(BT_MESH_PROV_ADV | BT_MESH_PROV_GATT);
	printk("[BLE] Mesh provisioning enabled\n");
		// 	/* Start advertising SMP BT service. */
	smp_dfu_init();
	// /* Confirm the image and mark it as applied after the mesh started. */
	dfu_mesh_target_image_confirm();
}

bool delete_config_messh(){
    printk("khoi tao mesh 2 %d\n", data.mesh);
    bt_enable(bt_ready);
    k_sleep(K_SECONDS(1));
        for (int i =0; i<=2; i++){
        printk("cho 2 - giay thu:%d\n", i);
        k_sleep(K_SECONDS(1));
            }
    // bool del_mesh = bt_mesh_reset_del();
    bool del_mesh = true;
    if(del_mesh==true){
        ble=true;
    }   
    printk("xoa mesh thanh cong %d\n", del_mesh);
    
    return 1;
}

int init_ble(void)
{
	printk("=====init_ble=====\n");
	char new_name_rs[20];
	// them dieu kien de xóa mesh
	if(data.mesh==MESH_DEL){
		if(delete_config_messh()){
			printk("xoa mesh:\n");

		}else{
			printk("chay ble:\n");
		}
	}
	struct bt_gatt_attr *vnd_ind_attr;
	char str[BT_UUID_STR_LEN];
	bt_enable(NULL);
	
    if (IS_ENABLED(CONFIG_SETTINGS)) {
		settings_load();
	}

	get_seri();
    if (  data.mesh==2 ||data.mesh==10|| data.mesh==9|| data.mesh==3||data.button_0==2){
        bt_set_name(result);
        printf("result2 %s", result);
	}
	else {
        bt_set_name(result);
        printf("result3 %s", result);
	}
 
    printk("[BLE] Starting advertising\n");
    int err = bt_le_adv_start(BT_LE_ADV_CONN_NAME, ad, ARRAY_SIZE(ad), NULL, 0);
	if (err) {
		printk("[BLE] ERROR: Advertising failed (err %d)\n", err);
		return 0;
	}
	printk("[BLE] Advertising started\n");
	return 1;
}


void ble_re_init(){
	printk("===========ble_re_init==========\n");
	bt_enable(NULL);
	
    if (IS_ENABLED(CONFIG_SETTINGS)) {
		settings_load();
	}

    get_seri();
    
    if (data.mesh==2 ||data.mesh==10|| data.mesh==9|| data.mesh==3){
        bt_set_name(result);
        printf("result2 %s", result);
	} else {
        bt_set_name(result);
        printf("result3 %s", result);
	}

	bt_le_adv_start(BT_LE_ADV_CONN_NAME, ad, ARRAY_SIZE(ad), NULL, 0);
}

void mesh_init(void){

    if((data.mesh!=5)&&(data.ble!=5)){
        bt_le_adv_stop();
        printk("Mesh initialing...\n");
        bt_disable();
        bt_enable(bt_ready);
        printk("mesh_init ==> Mesh initialized\n");	
    }
}

void mesh_init_new(void){

    if((data.mesh!=5)&&(data.ble!=5)){
        bt_le_adv_stop();
        printk("Mesh initialing...\n");
        bt_disable();
        bt_enable(bt_ready);
        printk("mesh_init_new ==> Mesh initialized\n");	
    }
}

bool app_start(){
	printk("3. app_start \n");

	if(data.mesh==MESH_OFF||data.ble==MESH_OFF){	
		printk(" chay BLE \n");
		init_ble();	
	}
	else if(data.mesh==MESH_ON){
		printk(" chay MESH \n");
		mesh_init();		
	}
	return 1;
}




extern uint8_t count_rs_mesh;

int init_ble_new(void)
{
	char new_name_rs[20];
	// them dieu kien de xóa mesh
	printk("===========init ble new===========\n");
	if(data.mesh_RS==11){
		if(delete_config_messh()){
			printk("xoa mesh:\n");

		}else{
			printk("chay ble:\n");
		}
	}

	struct bt_gatt_attr *vnd_ind_attr;
	char str[BT_UUID_STR_LEN];
	int err;
	err = bt_enable(NULL);
	
		if (IS_ENABLED(CONFIG_SETTINGS)) {
		settings_load();
	}
	get_seri_new();
    bt_set_name(result_new);

	err = bt_le_adv_start(BT_LE_ADV_CONN_NAME, ad, ARRAY_SIZE(ad), NULL, 0);
	if (err) {
		printk("Advertising failed to start (err %d)\n", err);
		return;
	}

	return 1;
}
uint8_t app_start_test(){
	printk("4. app_start test \n");
	if(data.mesh_RS ==MESH_RS){
		if((data.mesh==MESH_OFF||data.ble==MESH_OFF)){	
		printk(" chay BLE test\n");
		init_ble_test();	
		
		}
		else {
			printk(" chay MESH test \n");
			mesh_init();		
		}
}else {
	app_start();
}
	
	return 1;
}



uint8_t app_start_tan(uint8_t mode){
	if(mode==0){// ble
	init_ble();	

	}else if(mode ==1){// resset
	init_reset_mode(1);

	}else if(mode ==2){// mesh
	mesh_init();

	}else if(mode ==3){
		bt_le_adv_stop();
		init_ble_test();	
	}
	return 1;
}





