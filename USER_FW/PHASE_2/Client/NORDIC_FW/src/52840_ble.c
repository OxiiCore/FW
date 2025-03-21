
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/kernel.h>
#include "model_handler.h"
#include "52840_nvs.h"
#include "52840_SMT_Protocol.h"
#define MSG_SIZE 32
// extern struct nvs_data data;
extern bool reset_required;
extern struct nvs_data data; 
extern struct nvs_fs fs;
extern struct flash_pages_info info;
extern uint64_t time_mesh_test;
K_MSGQ_DEFINE(uart_msgq, MSG_SIZE, 20, 4);
static uint8_t ct[256];

extern bool ble;
extern bool app_mesh;

#define PREFIX "SMT-"
#define SUFFIX_M1 "-M1"
#define SUFFIX_RS "-W1RS"
char* get_bt_address() {
    bt_addr_le_t addr;
    static char addr_str[BT_ADDR_LE_STR_LEN]; // Đảm bảo rằng biến này được duy trì
    // Lấy địa chỉ BLE
    bt_id_get(&addr, NULL);
    // Chuyển đổi địa chỉ thành chuỗi
    bt_addr_le_to_str(&addr, addr_str, sizeof(addr_str));
    // In ra địa chỉ Bluetooth
    printk("SN: %s\n", addr_str);
    return addr_str;
}
char result[30];
void get_seri(){
char* address = get_bt_address();
if(data.mesh ==0){
	snprintf(result, sizeof(result), "%s%s%s", PREFIX, address, SUFFIX_RS);
	printf("result0 %s", address);

}
else{
	snprintf(result, sizeof(result), "%s%s%s", PREFIX, address, SUFFIX_M1);
}

}


void send_to_app_cts_notify(void);
static void ct_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	/* TODO: Handle value */
}
static ssize_t read_ct(struct bt_conn *conn, const struct bt_gatt_attr *attr,
		       void *buf, uint16_t len, uint16_t offset)
{
	const char *value = attr->user_data;

	return bt_gatt_attr_read(conn, attr, buf, len, offset, value,
				 sizeof(ct));
}
int delete_mesh;
static ssize_t write_ct(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			const void *buf, uint16_t len, uint16_t offset,
			uint8_t flags)
{
	uint8_t *value = attr->user_data;

	if (offset + len > sizeof(ct)) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}
	memcpy(value + offset, buf, len);
	// printk("Received value: %.*s\n", len, (const char *)buf);
	char *received_data = (char *)malloc(len + 1);
	if (received_data != NULL) {
    snprintf(received_data, len + 1, "%.*s", len, (const char *)buf);
	printk("data lake %s\n", received_data);
	
	processString(received_data,time_mesh_test );
	processByteArray(buf,len, received_data);


	
    received_data[len] = '\0';
    free(received_data);
	}
	
	if (len == 7 && memcmp(buf, "_RST:OK", 7) == 0){
		send_to_app_cts_notify();
		printk("da gui tin den app\n");
		memset(buf, 0, sizeof(buf));
	}
		if (len >= 5 && memcmp(buf, "_END:", 5) == 0 ) {
    	send_to_app_cts_notify();
		app_mesh = true;
		memset(buf, 0, sizeof(buf));
		return len;
	}
	
}

BT_GATT_SERVICE_DEFINE(bt_svc,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_16(0x12AC)),
	BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_16(0x12AB)),
	BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_16(0xAB02), BT_GATT_CHRC_READ |
				BT_GATT_CHRC_NOTIFY | BT_GATT_CHRC_WRITE,
				BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
				read_ct, write_ct, ct),
);
static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA_BYTES(BT_DATA_UUID16_ALL, BT_UUID_16_ENCODE(0x12AB),BT_UUID_16_ENCODE(0x12AC)),
};
bool connected_ble =false;
static void connected(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		printk("Connection failed (err 0x%02x)\n", err);
	} else {
		printk("Connected 1\n");
		if(data.time_BH_nvs==true){
		// send_data_to_level_mobile(7, data.BH_nvs, 0x0001);
		}
		connected_ble=true;

		  
	}
}
static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	printk("Disconnected (reason 0x%02x)\n", reason);
}
BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
};

void send_to_app_cts_notify(void)
{
	const char *data = "Reset_OK";
	size_t data_len = strlen(data);
	if (data_len <= sizeof(ct)) {
		memcpy(ct, data, data_len);
	} else {
		printk("Data is too large to fit in the buffer\n");
		// Xử lý khi dữ liệu quá lớn để truyền đi
	}
    int err = bt_gatt_notify(NULL, &bt_svc.attrs[2], &ct, data_len);
    printk("%d gui app %d\n", data_len, err);    
}
static void bt_ready(int err)
{
	char new_name[20];
	if (err) {
		printk("Bluetooth init failed (err %d)\n", err);
		return;
	}
	// printk("Bluetooth initialized \n");

	err = bt_mesh_init(bt_mesh_dk_prov_init(), model_handler_init());
	if (err) {
		printk("Initializing mesh failed (err %d)\n", err);
		return;
	}
	if (IS_ENABLED(CONFIG_SETTINGS)) {
		settings_load();
	}

	get_seri();
	bt_set_name(result);
	printf("result1 %s", result);

		// bt_set_name("SMT-KD-0100 m");
	// SMT-KD-0100
	// SMT-TD-0102
	// SMT-TN-0104
	// SMT-CH-0106
	// SMT-R1-0108
	// SMT-R2-010A

	// bt_set_name("SMT-MCT528301-M1");
	/* This will be a no-op if settings_load() loaded provisioning info */
	bt_mesh_prov_enable(BT_MESH_PROV_ADV | BT_MESH_PROV_GATT);
	// printk("Mesh initialized\n");

		// 	/* Start advertising SMP BT service. */
	smp_dfu_init();

	// /* Confirm the image and mark it as applied after the mesh started. */
	dfu_target_image_confirm();
}

bool delete_config_messh(){
			// printk("khoi tao méh %d\n", data.mesh);
			bt_enable(bt_ready);
			k_sleep(K_SECONDS(1));
				for (int i =0; i<=1; i++){
				printk("cho 2 giay 2:%d\n", i);
				k_sleep(K_SECONDS(1));
					}
			bool del_mesh = bt_mesh_reset_del();
            if(del_mesh==true){
                ble=true;
            }
		
		return 1;
}

int init_ble(void)
{
	
	char new_name_rs[20];
	
	if(data.mesh==MESH_DEL){
		// delete_config_messh();
		if(delete_config_messh()){
			
			printk("xoa mesh:\n");
		}else{
			printk("chay ble:\n");
		}
	}
	// 

	
	struct bt_gatt_attr *vnd_ind_attr;
	char str[BT_UUID_STR_LEN];
	int err;
	err = bt_enable(NULL);
	
		if (IS_ENABLED(CONFIG_SETTINGS)) {
		settings_load();
	}

	get_seri();
		if (  data.mesh==2  ){
	bt_set_name(result);
	// printf("result2 %s", result);
	}
	
	else {
	bt_set_name(result);
	// printf("result3 %s", result);
	}
	// bt_set_name("SMT-KD-0100");
	err = bt_le_adv_start(BT_LE_ADV_CONN_NAME, ad, ARRAY_SIZE(ad), NULL, 0);
	if (err) {
		printk("Advertising failed to start (err %d)\n", err);
		return;
	}


	return 1;
}
void mesh_init(void){
	
	if((data.mesh!=5)&&(data.ble!=5)){
	bt_le_adv_stop();
	// printk("Mesh initialing...");
	bt_disable();
	bt_enable(bt_ready);
	printk("Mesh initialized 2 ");	
	}
}
bool app_start(){
	printk("3. app_start \n");

	if(data.mesh==MESH_OFF||data.ble==MESH_OFF){	
		
		init_ble();	
	}
	else if(data.mesh==MESH_ON){
		mesh_init();		
	}
	return 1;
}