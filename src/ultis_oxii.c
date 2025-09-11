#include <zephyr/kernel.h>

#include <cJSON.h>
#include "52840_SMT_Protocol.h"
#include "52840_timer.h"
#include <stdio.h>
#include <stdlib.h>  // Để sử dụng hàm malloc
#include "52840_nvs.h"
#include <string.h>
#include "model_handler.h"
#include "ultis_oxii.h"
#include "52840_mesh.h"

extern bool app_mesh;
extern void mesh_init(void);

uint8_t updateStatus(uint8_t bt1, uint8_t bt2, uint8_t bt3,uint8_t number_bt) {
    uint8_t status_bt = 0;  // Khởi tạo status_bt với giá trị 0
    // Cập nhật bit 1 theo bt1
    if (bt1 == 1) {
        status_bt |= (1 << 1);  // Đặt bit 1 của status_bt thành 1
    } else {
        status_bt &= ~(1 << 1); // Đặt bit 1 của status_bt thành 0
    }
    // Cập nhật bit 2 theo bt2
    if (bt2 == 1) {
        status_bt |= (1 << 2);  // Đặt bit 2 của status_bt thành 1
    } else {
        status_bt &= ~(1 << 2); // Đặt bit 2 của status_bt thành 0
    }
    // Cập nhật bit 3 theo bt3
    if (bt3 == 1) {
        status_bt |= (1 << 3);  // Đặt bit 3 của status_bt thành 1
    } else {
        status_bt &= ~(1 << 3); // Đặt bit 3 của status_bt thành 0
    }
    // Gán giá trị number_bt vào 3 bit từ bit 5 đến bit 7 của status_bt
    status_bt &= ~(0b111 << 5);       // Xóa sạch các bit từ 5 đến 7
    status_bt |= (number_bt << 5);    // Gán number_bt vào các bit từ 5 đến 7

    return status_bt;
}

bool has_led_state_changed(int led_1, int led_2, int led_3) {
    static int last_led_1 = -1;
    static int last_led_2 = -1;
    static int last_led_3 = -1;
    
    // Kiểm tra sự thay đổi của bất kỳ LED nào
    if (led_1 != last_led_1 || led_2 != last_led_2 || led_3 != last_led_3) {
        // Cập nhật trạng thái trước đó
        last_led_1 = led_1;
        last_led_2 = led_2;
        last_led_3 = led_3;
        return true;
    }
    
    return false;
}


void BLE_Mesh_user_smarthiz_send_data_BH_active(  uint8_t *data, uint8_t length, uint16_t node)
{
    // struct bt_mesh_lvl_cli *cli;
    uint8_t err = 0;
    struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = node,
        .send_rel = false,
        .send_ttl = 7,
    };

	BT_MESH_MODEL_BUF_DEFINE(msg, 0x4D, length);
	bt_mesh_model_msg_init(&msg, 0x4D);
	net_buf_simple_add_u8(&msg, 11); //opcode
    net_buf_simple_add_u8(&msg, data[0]); 

    // printk("gui tin thanh cong");
    err = send_data_to_level_server_alive(11,1, ctx2.addr);
    if (err) {
        printk("user_smarthiz level serve1r: %d\n", err);
    }
	else {
		printk("user_smarthiz to gateway: addr-[%d]\n",  ctx2.addr);
	}
}
extern bool connected_ble;
void check_led_state_and_send_data(uint8_t seconds_count, uint16_t adrr_gw_node)
{
    uint8_t high_bits = 0b01110000; 
    uint8_t low_bits = (data.led_3 << 2) | (data.led_2 << 1) | data.led_1;
    data.send_data_led = high_bits | low_bits;

    // uint8_t er =0;
    // Chỉ kiểm tra nếu seconds_count là số chẵn
    if (seconds_count % 2 == 0) {
        // Kiểm tra nếu trạng thái của các đèn LED có thay đổi
        if (has_led_state_changed(data.led_1, data.led_2, data.led_3)) {
            printk("check_changed data 0x%02X, ButtonValue[%d-%d-%d], gw_addr: 0x%04X\n", 
            data.send_data_led, data.led_1, data.led_2, data.led_3,adrr_gw_node );
            // Gửi dữ liệu đến máy chủ 
            if(connected_ble){
                send_data_to_level_mobile_new(22,data.send_data_led, 0x0001);
            }
            // if(er==0){
            //     printk("update mobuile data.send_data_led \n");
            //     return;
            // }else {
                send_data_to_server_on_off_server(23, data.send_data_led, adrr_gw_node);
            //     printk("update GW data.send_data_led \n");
            //     return;
            // }
            // In thông tin trạng thái thay đổi của các đèn LED         
        }
    }
}

uint8_t check_state_mode(uint8_t level){
    static uint8_t statse =0;
    switch(level){
            case 0: 
            statse =  OFF_BUTTON;
                break;
            case 1:
            statse =ON_BUTTON ;
                break;
            case 2:
            statse =RECOVER ;

                break;
    }
    return statse;
   
}

void printk_label(){
   for (int i = 0; i < 3; i++) {
        printk("i - [%d]: ON   %d\n", i, data_label[i].state_label_on);
        printk("i - [%d]: OFF  %d\n", i, data_label[i].state_label_off);
    }
}


void handle_timing_logic_ble_to_mesh(void)
{
    static int count_tesst = 0; // Khai báo biến count_tesst với trạng thái tĩnh

    // Tăng giá trị count_tesst
    count_tesst++;

    // Kiểm tra nếu count_tesst lớn hơn hoặc bằng 60
    if (count_tesst >= 60) {
        int err = 0;

        // Chuyển đổi trạng thái của button_0
        if (data.button_0 == 2) {
            data.button_0 = 3;
        } else {
            data.button_0 = 2;
        }

        // Ghi dữ liệu
        err = write_data();
        if (err) {
            sys_reboot(0); // Khởi động lại hệ thống nếu ghi dữ liệu thất bại
        }
    }

    // In ra giá trị của count_tesst
    printk("count1 %d\n", count_tesst);
    k_msleep(1000); // Chờ 1 giây

    // Kiểm tra trạng thái của button_0 và count_tesst
    if (data.button_0 % 2 == 0 && count_tesst == 1) {
        printk("handle_timing_logic_ble_to_mesh ==> mesh_init\n");
        mesh_init(); // Khởi tạo Mesh
    } else if (data.button_0 % 2 != 0 && count_tesst == 1) {
        printk("handle_timing_logic_ble_to_mesh ==> init_ble\n");
        init_ble(); // Khởi tạo BLE
    }
}
// uint8_t count_tesst;

void handle_timing_logic(uint8_t count_tesst_t)
{
    // Tăng giá trị count_tesst


    // Kiểm tra nếu count_tesst lớn hơn hoặc bằng 60
    if (count_tesst_t >= 60) {
        int err = 0;

        // Chuyển đổi trạng thái của button_0
        if (data.button_0 == 2) {
            data.button_0 = 3;
        } else {
            data.button_0 = 2;
        }

        // Ghi dữ liệu
        err = write_data();
        if (err) {
            sys_reboot(0); // Khởi động lại hệ thống nếu ghi dữ liệu thất bại
        }
    }

    // In ra giá trị của count_tesst
    printk("count1 %d\n", count_tesst_t);
    k_msleep(1000); // Chờ 1 giây
}
void check_button_state(uint8_t count_tesst_b)
{
    // Kiểm tra trạng thái của button_0
    if (data.button_0 % 2 == 0 && count_tesst_b == 1) {
       
        printk("check_button_state ==> init_ble\n");
        init_ble(); // Khởi tạo BLE
    } else if (data.button_0 % 2 != 0 && count_tesst_b == 1) {
        printk("check_button_state ==> mesh_init\n");
        mesh_init(); // Khởi tạo Mesh
    }
}

extern void mesh_init_new();
void app_start_new(){
    if (data.button_0 % 2 == 0) {
        init_ble_new(); // Khởi tạo BLE
        printk("count ble 1\n");
    } 
    else if (data.button_0 % 2 != 0) {
        mesh_init_new(); // Khởi tạo Mesh
        printk("count mes 2\n");
    }
}

extern bool reset_required;
void check_button_change(uint8_t count_tesst_b)
{
    // Kiểm tra trạng thái của button_0  
    if ( count_tesst_b == 0) {
        printk("check_button_change ==> init_ble_newb0\n");
        init_ble_new();
    } else if (count_tesst_b==1) {
        printk("check_button_change ==> mesh_init_new\n");
        if(data.mesh_init==6&&data.mesh_app==1) {
            
            bool del_mesh = delete_config_messh();
            printk("xoa mesh thanh cong %d\n", del_mesh);
            if(del_mesh){
                data.mesh_init=0;
                data.mesh_RS=1;
                data.mesh_app=0;
                write_data();
                reset_required=1;
            }
        }
        data.mesh_app=0;
        write_data();
        mesh_init_new(); // Khởi tạo Mesh
    }
    else if(count_tesst_b==2){
        printk("check_button_change ==> init_ble_newb2\n");
        init_ble_new();
    }
}



void save_old_fw_version() {
    // Lưu vào NVS 
    data.FW_nvs = FW_VER;
    write_data();
}

bool check_ota_success() {
    
    if (data.FW_nvs != FW_VER) {
        // Phiên bản hiện tại khác phiên bản cũ, OTA thành công
        printk("OTA thành công! Phiên bản hiện tại:FW_nvs 1- %d  2-  %d\n",data.FW_nvs, FW_VER);
        
        return true;
    } else {
        // Phiên bản hiện tại giống phiên bản cũ, OTA thất bại
        printk("OTA thất bại hoac khong OTA!\n");
        return false;
    }
}

void perform_ota_update() {
    uint16_t current_version = FW_VER;
    // Sau khi khởi động lại, kiểm tra xem OTA có thành công không
    if (check_ota_success()) {
        printk("OTA thành công! Phiên bản hiện tại: %d\n", FW_VER);
    } else {
        printk("OTA thất bại hoac khong OTA!\n");
    }
}



uint8_t BLE_Mesh_setGroup(uint8_t list_id, uint16_t group)
{
    // kiểm tra group trùng lặp
    for (uint8_t c_group = 0; c_group < 10; c_group++)
    {
        if (group == data_group[c_group].group) 
        {
            printk(" -> group: %d duplicate, locate %d", group, c_group+1);
            return 3;
            
        }
    }
    // kiểm tra bộ nhớ group
    for (uint8_t i = 0; i < 10; i++)
    {
        if (data_group[i].group == 0) 
        {
            data_group[i].group = group;
            uint8_t list_id_t = list_id & 0x0F;
            for (uint8_t j = 0; j < 4; j++)
            {
                if (OXII_GET_BIT(list_id_t, j) == 1) data_group[i].lid[j] = 1;
                else data_group[i].lid[j] = 0;
                  printk(" -> group:");
            }
              write_data_data_group();
            // BLE_Mesh_saveInfoGroup();
            // BLE_Mesh_logInfoGroup();
            return 1;
        }
    }
    printk(" -> full memory group");
    return 2;
}

uint8_t BLE_Mesh_editGroup(uint8_t list_id, uint16_t group)
{
    // kiểm tra group có trong bộ nhớ không
    for (uint8_t i = 0; i < 10; i++)
    {
        if (group == data_group[i].group) 
        {
            // Oxii_Print_Binary(list_id);
            uint8_t list_id_t = list_id & 0x0F;
            for (uint8_t j = 0; j < 4; j++)
            {
                if (OXII_GET_BIT(list_id_t, j) == 1) data_group[i].lid[j] = 1;
                else data_group[i].lid[j] = 0;
            }
              write_data_data_group();
            // BLE_Mesh_saveInfoGroup();
            // BLE_Mesh_logInfoGroup();
            return 1;
        }
    }

    printk(" -> not find group %d in memory", group);
    return 4;// config ko trung 
}
uint8_t BLE_Mesh_deleteGroup(uint16_t group)
{
    for (uint8_t c_group = 0; c_group < 10; c_group++)
    {
        if (group == data_group[c_group].group) 
        {
            printk(" -> find group: %d locate %d", group, c_group+1);
            if (c_group == (10-1)) {
                // tìm thấy ở vị trí cuối cùng
                data_group[c_group].group = 0;
                data_group[c_group].lid[0] = 0;
                data_group[c_group].lid[1] = 0;
                data_group[c_group].lid[2] = 0;
                data_group[c_group].lid[3] = 0;
                      write_data_data_group();
                // BLE_Mesh_saveInfoGroup();
                // BLE_Mesh_logInfoGroup();
                return 1;
            }
            else {
                // sắp xếp lại vị trí bộ nhớ
                for (uint8_t re_write = c_group; re_write < (10-1); re_write++)
                {
                    data_group[re_write].group = data_group[re_write+1].group;
                    data_group[re_write].lid[0] = data_group[re_write+1].lid[0];
                    data_group[re_write].lid[1] = data_group[re_write+1].lid[1];
                    data_group[re_write].lid[2] = data_group[re_write+1].lid[2];
                    data_group[re_write].lid[3] = data_group[re_write+1].lid[3];
                }
                  write_data_data_group();
                // BLE_Mesh_saveInfoGroup();
                // BLE_Mesh_logInfoGroup();
                return 1;
            }
        }
    }

    // log_error(" -> not find group %d in memory", group);
    return 4;
}

void Touch_setStateGroup(uint16_t group, uint8_t value)
{
    for (uint8_t c_group = 0; c_group < 10; c_group++)
    {
        if (group == data_group[c_group].group) 
        {
            for (uint8_t id = 0; id < 4; id++)
            {
                if (data_group[c_group].lid[id] == 1) {

                    printk(" bat theo group \n");
                    if(id==0){
                        update_state_button_1(value);
                        data.led_1 =value;
                    }else if(id==1){
                        update_state_button_2(value);
                        data.led_2 =value;
                    }else if(id==2){
                        update_state_button_3(value);
                        data.led_3 =value;
                    }
                }
                
            }
            break;
        }
    }
}

void BLE_Mesh_logInfoGroup()
{
    for (uint8_t i = 0; i < 10; i++)
    {
        printk(" Group_%d: %d, Info: ID_1 %s, ID_2 %s, ID_3 %s, ID_4 %s\n", i+1, data_group[i].group, data_group[i].lid[0] == 0 ? "-" : "Yes", 
                                                                                        data_group[i].lid[1] == 0 ? "-" : "Yes", 
                                                                                        data_group[i].lid[2] == 0 ? "-" : "Yes", 
                                                                                        data_group[i].lid[3] == 0 ? "-" : "Yes");
    }
}


void BLE_Mesh_reportInfoGroupViaBleMesh(uint8_t *info)
{
    for (uint8_t i = 0; i < 10; i++)
    {
        if (data_group[i].group != 0) 
        {
            info[i*3] = (data_group[i].group) & 0xff;
            info[i*3+1] = (data_group[i].group>>8) & 0xff;
            info[i*3+2] = 0;
            for (uint8_t j = 0; j < 4; j++)
            {
                if (data_group[i].lid[j] == 1) OXII_SET_BIT(info[i*3+2], j);
                else OXII_CLEAR_BIT(info[i*3+2], j);
            }
        }
    }
}


void configure_group(uint8_t lid_val, uint16_t Addr_group, uint8_t Group_L, uint8_t Group_H, uint8_t adrr_gw) {
    printk("Địa chỉ và giá trị 0x%04X", Addr_group);

    uint8_t result_config = BLE_Mesh_setGroup(lid_val, Addr_group);
    uint8_t data_temp_1[5] = {67, 1, 0, Group_L, Group_H};

    switch (result_config) {
        case 1: // Cấu hình thành công
            data_temp_1[2] = 1;
            send_to_node_cli_array_0x4D(adrr_gw, data_temp_1, 5);
            break;
        case 3: // CONFIG_DUPLICATE
            data_temp_1[2] = 3;
            printk("Gửi đến GW cấu hình 3\n");
            send_to_node_cli_array_0x4D(adrr_gw, data_temp_1, 5);
            break;
        case 5: // CONFIG_FULL
            data_temp_1[2] = 5;
            printk("Gửi đến GW cấu hình 5\n");
            send_to_node_cli_array_0x4D(adrr_gw, data_temp_1, 5);
            break;
        default: // Không hiểu kiểu gì
            data_temp_1[2] = 6;
            printk("Gửi đến GW cấu hình 6\n");
            send_to_node_cli_array_0x4D(adrr_gw, data_temp_1, 5);
            break;
    }
}

void edit_group(uint8_t lid_val, uint16_t Addr_group, uint8_t Group_L, uint8_t Group_H, uint8_t adrr_gw, uint8_t* data_config) {
    uint8_t result_config = BLE_Mesh_editGroup(lid_val, Addr_group);
    uint8_t data_temp_1[5] = {67, 1, 0, Group_L, Group_H};
    uint8_t data_temp_2[10];

    switch (result_config) {
        case 1: // Chỉnh sửa thành công
            data_temp_1[2] = 1;
            send_to_node_cli_array_0x4D(adrr_gw, data_temp_1, 5);
            break;
        case 4: // UN CONFIG_UNDUPLICATE
            BLE_Mesh_reportInfoGroupViaBleMesh(data_config);
            data_temp_2[0] = TID_UP_CONFIG_GROUP;
            data_temp_2[1] = 2;
            data_temp_2[2] = 3;
            data_temp_2[3] = Group_L;
            data_temp_2[4] = Group_H;
            memcpy(data_temp_2 + 5, data_config, sizeof(data_config));
            send_to_node_cli_array_0x4D(adrr_gw, data_temp_2, sizeof(data_temp_2));
            break;
        default: // Không rõ
            data_temp_1[2] = 6;
            send_to_node_cli_array_0x4D(adrr_gw, data_temp_1, 5);
            break;
    }
}
