
#include <zephyr/bluetooth/bluetooth.h>
#include <bluetooth/mesh/models.h>
#include <bluetooth/enocean.h>
#include <bluetooth/mesh/vnd/silvair_enocean_srv.h>
#include "model_handler.h"
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include "52840_nvs.h"
#include <cJSON.h>
#include "52840_SMT_Protocol.h"
#include "52840_timer.h"
#include "52840_nvs.h"
#include <stdio.h>
#include <stdlib.h>  

#include <string.h>
#include "ultis_oxii.h"

#include "smp_bt.h"
#include "dfu_dist.h"
#include "dfu_target.h"
#include "52840_mesh.h"

#define ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK           BT_MESH_MODEL_OP_1(0x4D)

// extern struct gpio_dt_spec GPIO_17;
// extern struct gpio_dt_spec GPIO_20;

extern bool w_switch_received_reset;
bool led_MSP_1;
bool led_MSP_2;

uint16_t addr_gateway;
uint16_t addr_gateway_send;
extern uint16_t adrr_gw;
extern bool time_BH;
extern bool led_state;
extern bool last_led_state;
bool del_timer;

int send_data_to_level_server_update(const struct bt_mesh_lvl_set *set, uint8_t tid,uint16_t addr_node );
int send_data_to_on_off_server(uint8_t tid, int16_t lvl, uint16_t node);
void send_to_node_cli_array_0x4D(uint16_t node,uint8_t *array_4D, uint16_t len_4D);

int send_data_to_level_server(uint8_t tid, int16_t lvl, uint16_t node);


//level cli
static void level_status(struct bt_mesh_lvl_cli *cli,
			 struct bt_mesh_msg_ctx *ctx,
			 const struct bt_mesh_lvl_status *status);

struct bt_mesh_silvair_enocean_srv silvair_enocean = {
	.buttons[0] = {
		.lvl = BT_MESH_LVL_CLI_INIT(&level_status)},
};

static void level_status(struct bt_mesh_lvl_cli *cli,
			 struct bt_mesh_msg_ctx *ctx,
			 const struct bt_mesh_lvl_status *status)
{
	// struct bt_mesh_silvair_enocean_button *button =
	// 	CONTAINER_OF(cli, struct bt_mesh_silvair_enocean_button, lvl);
}

static void BLE_Mesh_cli_send_user_property_set_unack_to_node(uint8_t *data, uint16_t len, uint16_t node)
{
    struct bt_mesh_msg_ctx ctx2 = {

    ctx2.net_idx = 0x00,
    ctx2.app_idx = 0,
    ctx2.addr = node,
    ctx2.send_ttl = 7,
    ctx2.send_rel = false,
    };

    

}
void BLE_Mesh_nodeSendArrayToNode(uint8_t *array, uint16_t len, uint16_t adr)
{
        BLE_Mesh_cli_send_user_property_set_unack_to_node(array, len, adr);
    
}

int send_data_to_level_server(uint8_t tid, int16_t lvl, uint16_t node)
{
    
    struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = node,
        .send_rel = false,
        .send_ttl = 7,
    };

    const struct bt_mesh_lvl_set set = {
        .lvl = lvl,
        .new_transaction = false,
    };
    silvair_enocean.buttons[0].lvl.tid = tid;

    int err = bt_mesh_lvl_cli_set_unack(&silvair_enocean.buttons[0].lvl, &ctx2, &set);
    if (err) {
        printk("Failed to send data to level server: %d\n", err);
    }
	else {
		printk("send data to gateway: tid-[%d] lvl-[%d], node - [%d]\n", tid, lvl, node);
        
	}
	return 0;
}

int send_data_to_level_server_alive(uint8_t tid, int16_t lvl, uint16_t node)
{
    
    struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = node,
        .send_rel = false,
        .send_ttl = 7,
    };

    // const struct bt_mesh_lvl_set set = {
    //     .lvl = 11,
    //     .new_transaction = false,
    // };
    silvair_enocean.buttons[0].lvl.tid = tid;

    // truongvv
    int err = bt_mesh_lvl_cli_set_unack_alive(&silvair_enocean.buttons[0].lvl, &ctx2);
    if (err) {
        printk("Failed to send data to level server alive: %d\n", err);
    }

	else {
		printk("send data to gateway alive: tid-[%d] lvl-[%d], node - [%d]\n", tid, lvl, node);
        
	}
	return 0;
}

int send_data_to_level_mobile(uint8_t tid, int16_t lvl, uint16_t node)
{
    struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = 0x0001,
        .send_rel = false,
        .send_ttl = 7,
    };
    const struct bt_mesh_lvl_set set = {
        .lvl = lvl,
        .new_transaction = true,
    };
    silvair_enocean.buttons[0].lvl.tid = tid;
    // truongvv
    int err =  bt_mesh_lvl_cli_set_unack_mobile(&silvair_enocean.buttons[0].lvl, &ctx2, &set, NULL);
    if (err) {
        printk("Failed to send data to level mobile: %d\n", err);
    }
	else {
		printk("send data to mobile: tid-[%d] lvl-[%d] addr-[%d]\n", tid, lvl, ctx2.addr );
 
	}
	return 0;
}

// level svr
struct my_ctx_lvl_srv {
	struct bt_mesh_lvl_srv srv_lvl_srv;
	struct k_work_delayable per_work_lvl_srv;
	uint16_t target_lvl_srv;
	uint16_t current_lvl_srv;
	uint32_t time_per_lvl_srv;
	uint32_t rem_time_lvl_srv;
	bool value_lvl;
};
extern bool command;
extern uint8_t led_MSP;
extern bool send_app;
// static int previous_lvl = 0;

int lvl_led_set(struct bt_mesh_lvl_srv *srv, struct bt_mesh_msg_ctx *ctx,
                        const struct bt_mesh_lvl_set *set,
                        const struct bt_mesh_lvl_delta_set *set_delta,
                        struct bt_mesh_lvl_status *rsp) {
    printk("opcode: %04x, level: %d, tid: %d, dia chi: 0x%04x, pub data: %p\n", srv->model->op->opcode, set->lvl, srv->tid.tid, ctx->addr,srv->pub_data);
    // addr_gateway = ctx->addr - 1;
    // // if(set->lvl ==previous_lvl && srv->tid.tid != TID_CP_CHECK_ALIVE ){    
    // // return;
    // // }
    // switch (srv->tid.tid) {
    //     case TID_CP_BT_ID1:
    //             case 108:
    //         if (set->lvl == 1||set->lvl == 0 )
    //         {
    //             send_data_to_level_server(109, set->lvl, 0x10);  
    //              k_msleep(100);
    //               gpio_pin_set_dt(&GPIO_17, !set->lvl);   // blue
    //         }
    //         break;
    //             case 110:
    //         if (set->lvl == 1||set->lvl==0)
    //         {
    //             time_BH=true;
    //             del_timer =true;
             
    //              send_data_to_level_server(111, 0, 0x10);  
    //              send_data_to_level_server(111, 1, 0x10);  
    //                 k_msleep(100);
    //         }
    //         break;

    // }

    return 1;
}
// static void lvl_led_get(struct bt_mesh_lvl_srv *srv, struct bt_mesh_msg_ctx *ctx,
// 	struct bt_mesh_lvl_status *rsp){
// 		struct my_ctx_lvl_srv *l_ctx =
// 	CONTAINER_OF(srv, struct my_ctx_lvl_srv, srv_lvl_srv);
// 	// printk("gia trị nhan duoc tư client: gia tri  TID: %d\n",  l_ctx->srv_lvl_srv.tid);
//     rsp->current = l_ctx->current_lvl_srv;
//     rsp->target = l_ctx->target_lvl_srv;
//     rsp->remaining_time = l_ctx->rem_time_lvl_srv;
// }
static const struct bt_mesh_lvl_srv_handlers lvl_handlers = {
    .set = lvl_led_set,
};
static struct my_ctx_lvl_srv my_ctx_lvl_srv = {
	.srv_lvl_srv = BT_MESH_LVL_SRV_INIT(&lvl_handlers),
};

// void infor_FW_HW_send_to_mobile(uint8_t tid, uint16_t level ){
//     switch (tid){
//             case 101: // HW
//             send_data_to_level_mobile_new(tid,HW_VER, 0x0001 );

//         break;
//             case 103:// FW
//             send_data_to_level_mobile_new(tid,FW_VER, 0x0001 );
        
//         break;
//             case 105: // BH active
//             send_data_to_level_mobile_new(tid,data.BH_nvs, 0x0001 );
        
//         break;
//             case 107:// look
//             data.Child_look = level;
           
//              send_data_to_level_mobile_new(tid,data.Child_look, 0x0001 );
        
//         break;
//             case 109:// state init
//              send_data_to_level_mobile_new(tid,data_state.state_mode, 0x0001 );
//              write_data_state();
        
//         break;
//             case 111:// state led
//              send_data_to_level_mobile_new(tid,data.send_data_led, 0x0001 );
        
//         break;
//             case 113://xoa
//              send_data_to_level_mobile_new(tid,data.send_data_led, 0x0001 );
        
//         break;
        
//     }

// }
uint16_t led1 =0;
uint16_t led2 =0;
uint16_t led3 =0;
extern bool last_led_state_1;
uint16_t addr_gateway_mobile ;
extern bool connected_ble;
void BLE_Mesh_processMsgLevel(uint8_t tid, int16_t level, uint16_t src_adr)
{
    printk(" on off tid test: %d, level: %d, src_adr: %04x\n", tid, level, src_adr);
    addr_gateway_mobile = src_adr;
    // uint8_t er;
    send_data_to_level_mobile_new(tid,level, 0x0001);
    //     if(tid<100){
    //     er = send_data_to_level_mobile_new(tid,level, 0x0001);
    //     }
    // if (tid >100){
    //     infor_FW_HW_send_to_mobile(tid, level);
    // }
    // if(er==0){
    //     printk(" update mobiule tid [%d] level [%d] \n",tid, level ); 
    // }else{
        if((tid <=4)&&(src_adr>1)){
            printk(" update mobiule tid gw\n");
        send_data_to_server_on_off_server(tid+4,level, adrr_gw );}
    // }
    switch (tid) {
                case 1:
            if (level == 1||level == 0 )
            {
                send_app=1;
                update_state_button_1(level);
                data.led_1 =level;
                led1++;
            }
            break;
                case 2:
            if (level == 1||level == 0 )
            {
                send_app=1;
                update_state_button_2(level);
                data.led_2 = level; 
                led2++;
            }
             break;
                case 3:
            if (level == 1||level == 0 )
            {
                send_app=1;
                update_state_button_3(level);
                data.led_3 = level; 
                led3++;
            }

            break;

                case 9:
            if (level == 1||level == 0 )
            {
                // printk(" on off tid 9:");
                // update_state_button_3(level);
                // k_msleep(100);
                // update_state_button_2(level);
                // k_msleep(100);
                // update_state_button_1(level);
                
                data.led_1 = level;
                data.led_2 = level;
                data.led_3 = level;
                update_state_button(data.led_1,data.led_2,data.led_3);
                // send_data_to_server_on_off_server(tid,level, src_adr );
                write_data();
            }
            break;
      
                case TID_CP_LOCK_TOUCH: 
            if (level == 1||level == 0 )
            {
              send_data_to_level_server(TID_UP_LOCK_TOUCH, level,src_adr );
              data.Child_look =level ;
              write_data();
            }
            break;
                case TID_CP_STATE_MODE:
            if (level == 1||level == 0||level == 2 )// off =0 on =1 save =2
            {
                data_state.state_mode=check_state_mode(level);
                
                send_data_to_level_server(TID_UP_STATE_MODE, level,src_adr );
                write_data_state();
            }
            break;
                case TID_CP_REMOVE_USER:
            if (level == 1||level==0)
            {
                 send_data_to_level_server(TID_UP_REMOVE_USER, level,src_adr );
                 w_switch_received_reset=1;
            }
            break;
                case TID_CP_ACTIVE_DEVICE:
            if (level == 1||level==0)
            {
                // send_data_to_server_on_off_server(TID_UP_ACTIVE_DEVICE, data.BH_nvs,src_adr );
                time_BH=true;
                del_timer =true;
            }
            break;
                case TID_CP_CONTROL_LABEL:
                             for (uint8_t j = 0; j < 3; j++){
                                if(data_label[j].state_label_on ==0 ||data_label[j].state_label_off==0){
                                    data_label[j].state_label_on=3;
                                    data_label[j].state_label_off=4;
                                }
                             }
                         uint8_t value_label = level;
                            // printk("on of theo label %d\n",value_label );

                            for (uint8_t i = 0; i < 3; i++){
                                // printk("check on theo label %d\n",data_label[i].state_label_on );
                                // printk("check  of theo label %d\n",data_label[i].state_label_off );
                            if((value_label  == data_label[i].state_label_on)) {
                                // printk("gia trị i-%d on %d, label On %d\n",i,value_label, data_label[i].state_label_on );
                            
                            if(i==0){
                            update_state_button_1(1);
                            data.led_1=1;
                            
                            }else if(i==1){
                            update_state_button_2(1);
                            data.led_2=1;
                            
                            }else if(i==2){
                            update_state_button_3(1);
                             data.led_3=1;
                             
                            }
                            }else if((value_label  == data_label[i].state_label_off )){
                                //  printk("gia trị i-%d of %d, label Off %d\n",i,value_label, data_label[i].state_label_off );
                            
                            if(i==0){
                            update_state_button_1(0);
                            data.led_1=0;
                           
                            }else if(i==1){
                            update_state_button_2(0);
                             data.led_2=0;
                            
                            }else if(i==2){
                            update_state_button_3(0);
                            data.led_3=0;
                            }
                            }
                            }
            break;
    }
}

void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_msg_ctx *data_ctx, struct net_buf_simple *data_buf)
{
	uint8_t tid = *(data_buf->data+2);
    uint16_t level = ((uint16_t)*(data_buf->data+1) << 8) | (uint16_t)(*(data_buf->data));
    uint16_t address = data_ctx->addr;
     printk(" send on off TID2 %d, level %d addr 0x%04X\n", tid, level, address);
    BLE_Mesh_processMsgLevel(tid, level, address);

}

extern bool send_app;
bool del_mobile= false;
void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_msg_ctx *data_ctx, struct net_buf_simple *data_buf)
{
   
    // printk("User Smarthiz, src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d", data_ctx->addr, data_ctx->recv_dst, data_ctx->ctx.recv_ttl, data_rx->ctx.recv_rssi);
    printk("data: 0x%02x  0x%02x, len: %d , [2]-%d [3]-%d\n", data_buf->data[0],data_buf->data[1] , data_buf->len, data_buf->data[2], data_buf->data[3]);
	// if (strncmp(data_buf->data, "tt:", 3) == 0) {
    //     // Chuyển đổi phần timestamp thành số nguyên
	// 	printk("du lieu tho real time %s\n", data_buf->data);
    //     time_t timestamp = atoi(data_buf->data + 3);
	// 	 memmove(data_buf->data, data_buf->data + 3, strlen(data_buf->data));
	// 	 printk("du lieu real time %lld\n", data_buf->data);
	// 	// convert_timestamp_to_time(data_buf->data);
    // }  
	// if (strncmp(data_buf->data, "tr:", 3) == 0) {
    //     // Chuyển đổi phần timestamp thành số nguyên
	// 	// convert_timestamp_and_day(data_buf->data);
	// 	printk("du lieu hen gio %s\n", data_buf->data);
    // }  
	// 	if (strncmp(data_buf->data, "del", 3) == 0) {
    //     // Chuyển đổi phần timestamp thành số nguyên
	// 	del_mobile = true;
	// 	printk("du lieu xoa mesh: %s\n", data_buf->data);	
    // } 
	uint8_t tid_1 = *(data_buf->data+0);
     printk("tid data 0 : %d \n", tid_1);
    if(tid_1==1000){
         time_BH=true;
         data.time_BH_nvs=true;
         write_data();
    }else if(tid_1==66){// group Tan
        uint8_t act_val = *(data_buf->data+1);
        uint8_t lid_val = *(data_buf->data+2);
        uint8_t Group_L = *(data_buf->data+3);
        uint8_t Group_H = *(data_buf->data+4);
        uint16_t Addr_group = ((uint16_t)Group_H << 8) | Group_L;
        printk("tao group 0x%04X",Addr_group );
        uint8_t data_config[30] = {0};
        uint8_t data_temp_2[35] = {0};
        // configure_group(uint8_t lid_val, uint16_t Addr_group, uint8_t Group_L, uint8_t Group_H, uint8_t adrr_gw)
        if(act_val==1){
            //config group
             printk("dia chi va gif tri 0x%04X",Addr_group );
            // data_group[1].group=0;
             uint8_t result_config = BLE_Mesh_setGroup(lid_val, Addr_group);
             uint8_t data_temp_1[5] = {67, 1, 0, Group_L, Group_H};
            //    BLE_Mesh_logInfoGroup();
            switch (result_config)
            {
            case 1: //config thanh cong
                data_temp_1[2] = 1;
                printk("send to GW config 1 %02X, %02X, %02X, %02X, %02X\n", data_temp_1[0],data_temp_1[1],data_temp_1[2],data_temp_1[3],data_temp_1[4]);
               k_msleep(50);
               send_to_node_cli_array_0x4D(adrr_gw,data_temp_1, 5);
                k_msleep(50);
               send_to_node_cli_array_0x4D(adrr_gw,data_temp_1, 5);
                break;
            case 3: // config CONFIG_DUPLICATE
                data_temp_1[2] = 3;
                 printk("send to GW config 3\n");
                  k_msleep(10);
                send_to_node_cli_array_0x4D(adrr_gw,data_temp_1, 5);
                 k_msleep(10);
                send_to_node_cli_array_0x4D(adrr_gw,data_temp_1, 5);
                break;
            case 5: //CONFIG_FULL gui laij tyoan bo kho them swur xoa sai vij tri
                data_temp_1[2] = 5;
                printk("send to GW config 5\n");
                 k_msleep(10);
                send_to_node_cli_array_0x4D(adrr_gw,data_temp_1, 5);
                 k_msleep(10);
                send_to_node_cli_array_0x4D(adrr_gw,data_temp_1, 5);
                break;
             default://CONFIG_khong hieu kieu gi
                 data_temp_1[2] = 6;
                  printk("send to GW config 6\n");
                    k_msleep(10);

                 send_to_node_cli_array_0x4D(adrr_gw,data_temp_1,5);
                   k_msleep(10);
                 send_to_node_cli_array_0x4D(adrr_gw,data_temp_1, 5);
                break;
             }
        }else if(2){// edit group
        uint8_t result_config = BLE_Mesh_editGroup(lid_val, Addr_group);
        uint8_t data_temp_1[5] = {67, 1, 0, Group_L, Group_H};
                                switch (result_config)
                        {
                            case 1:
                                data_temp_1[2] = 1;
                                  k_msleep(10);
                                send_to_node_cli_array_0x4D(adrr_gw, data_temp_1,  5);
                                 k_msleep(10);
                                send_to_node_cli_array_0x4D(adrr_gw, data_temp_1,  5);

                                break;
                            case 4: // UN CONFIG_UNDUPLICATE
                                BLE_Mesh_reportInfoGroupViaBleMesh(data_config);
                                data_temp_2[0] = TID_UP_CONFIG_GROUP;
                                data_temp_2[1] = 2;
                                data_temp_2[2] = 3;
                                data_temp_2[3] = Group_L;
                                data_temp_2[4] = Group_H;
                                memcpy(data_temp_2+5, data_config, sizeof(data_config));
                                 k_msleep(10);
                                send_to_node_cli_array_0x4D(adrr_gw, data_temp_2, sizeof(data_temp_2));
                                 k_msleep(10);
                                send_to_node_cli_array_0x4D(adrr_gw, data_temp_2, sizeof(data_temp_2));
                                
                                break;
                            default:
                                data_temp_1[2] = 6;
                                k_msleep(10);
                                send_to_node_cli_array_0x4D(adrr_gw, data_temp_1,5);
                                k_msleep(10);
                                send_to_node_cli_array_0x4D(adrr_gw, data_temp_1,5);
                                break;
                        }
        

        }

    }
    else if(tid_1==68){
        uint8_t value_rev =*(data_buf->data+1);
        uint8_t Group_L = *(data_buf->data+2);
        uint8_t Group_H = *(data_buf->data+3);
        uint16_t Addr_group = ((uint16_t)Group_H << 8) | Group_L;
        printk("dieu khien group 0x%04X",Addr_group );
        Touch_setStateGroup(Addr_group, value_rev);

    }
    else if(tid_1==62){
        
        uint8_t button = *(data_buf->data+1);
        printk("ghi du lieu nut bam %d\n", button);

        if((button < 0) || (button > 3)){
           // 63=0;
        }
        else {
            	
            data_label[button-1].state_label_on = data_buf->data[3];
            data_label[button-1].state_label_off = data_buf->data[2];
            printk("ghi du lieu Label id on %d, off %d\n", data_label[button-1].state_label_on, data_label[button-1].state_label_off);
            // write_data_data_label_id(button-1);
            write_data_data_label();
        }
    }else if(tid_1==64){
         uint8_t value_label = *(data_buf->data+1);
         printk("on of theo label %d\n",value_label );
         for (uint8_t i = 0; i < 3; i++){
            if((value_label  == data_label[i].state_label_on)|| (data_label[i].state_label_on==0)){
                printk("on theo label %d\n",data_label[i].state_label_on );
                if(i==0){
                    update_state_button_1(1);
                    data.led_1 =1;
                }else if(i==1){
                    update_state_button_2(1);
                     data.led_2 =1;
                }else if(i==2){
                    update_state_button_3(1);
                    data.led_3 =1;
                }
            }else if((value_label  == data_label[i].state_label_off)|| (data_label[i].state_label_off==0)){
                 printk("off theo label %d\n",data_label[i].state_label_off );
                if(i==0){
                    update_state_button_1(0);
                    data.led_1 =0;
                }else if(i==1){
                    update_state_button_2(0);
                    data.led_2 =0;
                }else if(i==2){
                    update_state_button_3(0);
                    data.led_3 =0;
                }
            }
         }  
    }
    PROTO_processCmd_mesh( data_buf->data);
   
	
}

void BLE_Mesh_generic_on_off_smarthiz_cb(struct bt_mesh_msg_ctx *data_ctx, struct net_buf_simple *data_buf)
{
	// uint8_t tid = *(data_buf->data+2);
    // uint16_t level = ((uint16_t)*(data_buf->data+1) << 8) | (uint16_t)(*(data_buf->data));
    // uint16_t address = data_ctx->addr;
    uint16_t level = *(data_buf->data);
    uint8_t tid = *(data_buf->data+1);
    // for (int a=0; a<=5 ; a++){
    //     printk("on off count %d, level %d \n", a,*(data_buf->data+a));
    // }
    uint16_t address = data_ctx->addr;
    printk(" send on off TID %d, level %d addr 0x%04X\n", tid, level, address);
    BLE_Mesh_processMsgLevel(tid, level, address);
}
static struct bt_mesh_elem elements[] = {
    BT_MESH_ELEM(1,
        BT_MESH_MODEL_LIST(
            BT_MESH_MODEL_CFG_SRV,
            BT_MESH_MODEL_LVL_SRV(&my_ctx_lvl_srv.srv_lvl_srv), 
            BT_MESH_MODEL_DFD_SRV(&dfd_srv)
        ),
        BT_MESH_MODEL_NONE),  
    BT_MESH_ELEM(2,
        BT_MESH_MODEL_LIST(
            BT_MESH_MODEL_SILVAIR_ENOCEAN_BUTTON(&silvair_enocean, 0), // <-- Add comma here
            BT_MESH_MODEL_DFU_SRV(&dfu_srv)
        ),
        BT_MESH_MODEL_NONE),
};

static const struct bt_mesh_comp comp = {
	.cid = CONFIG_BT_COMPANY_ID,
	.elem = elements,
	.elem_count = ARRAY_SIZE(elements),
};
const struct bt_mesh_comp *model_handler_init(void)
{
   
    for (int i = 0; i < comp.elem_count; i++) {
    const struct bt_mesh_elem *elem = &comp.elem[i];
    for (int j = 0; j < elem->model_count; j++) {
        const struct bt_mesh_model *model = &elem->models[j];
        printk("Model ID: %04x\n", model->id);
        for (int k = 0; k < model->keys_cnt; k++) {
            uint16_t app_key_idx = model->keys[k];
            printk("AppKey Index: %d\n", app_key_idx);
        }
    }
    }
	return &comp;
}

// truongvv
bool BLE_Mesh_auto_config_bind_key(uint16_t app_index)
{
    uint8_t status = 0;
    struct bt_mesh_model *model_1 = NULL, *model_2 = NULL;

    model_1 = (struct bt_mesh_model*) &elements[0].models[1];
    model_2 = (struct bt_mesh_model*) &elements[1].models[0];

    // truongvv
    status = mod_bind(model_1, app_index);
    if (status == 0) {
        printk("bind key level server model 1 success\n");
    }
    else {
        printk("bind key level server 1 fail, reason %d\n", status);
        return false;
    }

    // truongvv
    status = mod_bind(model_2, app_index);
    if (status == 0) {
        printk("bind key level client success\n");
        data.mesh_init=6;
        
    }
    else {
        printk("bind key level client fail, reason %d\n", status);
        return false;
    }
    // info_provision.app_idx = app_index;
    // info_provision.element[SERVER] = primary_uniAdr;
    // info_provision.element[CLIENT] = primary_uniAdr + 1;
    
    printk("update led\n");
    update_state_button_led(data.led_1,data.led_2,data.led_3);

    return true;
}

// truongvv
bool BLE_Mesh_auto_config_app_key(uint16_t net_index, uint16_t app_index)
{
    const uint8_t app_key_default[16] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};

    // truongvv
    uint8_t status = bt_mesh_app_key_set(net_index, app_index, app_key_default, false);
    if (status == 0) {
        printk("app key add success");

        // char buf_app[8] = "";
        // for (uint8_t i = 0; i < 16; i++)
        // {
        //     sprintf(buf_app, "%02x", app_key_default[i]);
        //     strncat(info_provision.appKey_string, buf_app, 2);
        // }
        // log_warning("App_Key: %s", info_provision.appKey_string);
        return true;
    }
    else {
        printk("app key add fail, reason %d", status);
        return false;
    }

    return false;
}

void BLE_Mesh_user_smarthiz_send(  uint8_t *data, uint8_t length, uint16_t node)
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

	BT_MESH_MODEL_BUF_DEFINE(msg, 0x4D,
				 length);
	bt_mesh_model_msg_init(&msg, 0x4D);
	net_buf_simple_add_u8(&msg, 11);
    net_buf_simple_add_u8(&msg,data[0]);

    err = send_data_to_level_server_alive(11,1, ctx2.addr);
    if (err) {
        printk("user_smarthiz level serve1r: %d\n", err);
    }
	else {
		printk("user_smarthiz to gateway: addr-[%d]\n",  ctx2.addr);
	}
}

int send_data_to_on_off_server(uint8_t tid, int16_t lvl, uint16_t node)
{
    struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = node,
        .send_rel = false,
        .send_ttl = 7,
    };
    const struct bt_mesh_lvl_set set = {
        .lvl = lvl,
        .new_transaction = false,
    };
    my_ctx_lvl_srv.srv_lvl_srv.tid.tid= tid;
    // truongvv
    int err = bt_mesh_on_off_cli_set_unack(&my_ctx_lvl_srv.srv_lvl_srv, &ctx2, &set);
    if (err) {
        printk("Failed on off server : %d\n", err);
    }
	else {
		printk("send data on off gateway new: tid-[%d] lvl-[%d], node - [%d]\n", tid, lvl, node);
        
	}
	return 0;
}

// truongvv
int bt_mesh_lvl_server_set_unack_8203(struct bt_mesh_lvl_srv *srv,
			      struct bt_mesh_msg_ctx *ctx,
			      const struct bt_mesh_lvl_set *set,uint8_t tid )
{
    uint8_t tid_svr = tid;
	BT_MESH_MODEL_BUF_DEFINE(msg, 0x8203,
				 BT_MESH_LVL_MSG_MAXLEN_SET);
	bt_mesh_model_msg_init(&msg, 0x8203);
	net_buf_simple_add_u8(&msg, (uint8_t)set->lvl);
    net_buf_simple_add_u8(&msg, tid_svr);
    // truongvv
	return bt_mesh_msg_send(srv->model, ctx, &msg);
}

int send_data_to_server_on_off_server_8203(uint8_t tid, int16_t lvl, uint16_t node)
{
    
    struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = node,
        .send_rel = false,
        .send_ttl = 7,
    };

    const struct bt_mesh_lvl_set set = {
        .lvl = lvl,
        .new_transaction = false,
    };
    my_ctx_lvl_srv.srv_lvl_srv.tid.tid=tid;

        if(data.mesh==0 &&data.mesh_init ==0){
        return 0;
    }
    int err = bt_mesh_lvl_server_set_unack_8203(&my_ctx_lvl_srv.srv_lvl_srv, &ctx2, &set, tid);
    if (err) {
        printk("Failed on svr off server : %d\n", err);
    }
	else {
		printk("send data on off gateway 1: tid-[%d] lvl-[%d], node - [%d]\n", tid, lvl, node);
	}
	return 0;
}

int bt_mesh_lvl_server_set_unack(struct bt_mesh_lvl_srv *srv,
			      struct bt_mesh_msg_ctx *ctx,
			      const struct bt_mesh_lvl_set *set,uint8_t tid )
{
    uint8_t tid_svr = tid;
	BT_MESH_MODEL_BUF_DEFINE(msg, 0x8202,
				 BT_MESH_LVL_MSG_MAXLEN_SET);
	bt_mesh_model_msg_init(&msg, 0x8202);
	net_buf_simple_add_u8(&msg, (uint8_t)set->lvl);
    net_buf_simple_add_u8(&msg, tid_svr);
    // truongvv
	return bt_mesh_msg_send(srv->model, ctx, &msg);
}

int send_data_to_server_on_off_server(uint8_t tid, int16_t lvl, uint16_t node)
{
    
    struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = node,
        .send_rel = false,
        .send_ttl = 7,
    };
    const struct bt_mesh_lvl_set set = {
        .lvl = lvl,
        .new_transaction = false,
    };
    my_ctx_lvl_srv.srv_lvl_srv.tid.tid=tid;

        if(data.mesh==0 &&data.mesh_init ==0){
        return 0;
    }
    int err = bt_mesh_lvl_server_set_unack(&my_ctx_lvl_srv.srv_lvl_srv, &ctx2, &set, tid);
    if (err) {
        printk("Failed on svr off server : %d\n", err);
    }
	else {
		printk("send data on off gateway 2: tid-[%d] lvl-[%d], node - [%d]\n", tid, lvl, node);
	}
	return 0;
}
int bt_mesh_lvl_svr_mobile_set_unack(struct bt_mesh_lvl_srv *srv,
			      struct bt_mesh_msg_ctx *ctx,
			      const struct bt_mesh_lvl_set *set,uint8_t tid )
{
    uint8_t tid_svr = tid;
	BT_MESH_MODEL_BUF_DEFINE(msg, 0x8208,
				 7);
	bt_mesh_model_msg_init(&msg, 0x8208);
	net_buf_simple_add_le16(&msg, set->lvl);
    net_buf_simple_add_u8(&msg, tid_svr);
    net_buf_simple_add_u8(&msg, 0);
    net_buf_simple_add_u8(&msg, 0);
    printk("send mobile kieu server\n");
    // truongvv
	return bt_mesh_msg_send(srv->model, ctx, &msg);
}
int send_data_to_level_mobile_new(uint8_t tid, int16_t lvl, uint16_t node)
{
    struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = 0x0001,
        .send_rel = false,
        .send_ttl = 7,
    };
    const struct bt_mesh_lvl_set set = {
        .lvl = lvl,
        .new_transaction = true,
    };
     my_ctx_lvl_srv.srv_lvl_srv.tid.tid=tid;

    int err =  bt_mesh_lvl_svr_mobile_set_unack(&my_ctx_lvl_srv.srv_lvl_srv, &ctx2, &set, tid);
    if (err) {
        printk("Failed to send data to level mobile 1: %d\n", err);
    }
	else {
		printk("send data to mobile new: tid-[%d] lvl-[%d] addr-[%d]\n", tid, lvl, ctx2.addr );
 
	}
	return err;
}

int bt_mesh_lvl_cli_set_unack_process_tan_BH_active(struct bt_mesh_lvl_cli *cli,
			      struct bt_mesh_msg_ctx *ctx, uint8_t end_acive, uint32_t hour_active )
	{
		BT_MESH_MODEL_BUF_DEFINE(msg, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK,
					9);
		bt_mesh_model_msg_init(&msg, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK);
		net_buf_simple_add_u8(&msg, 35);
        net_buf_simple_add_u8(&msg, end_acive);
        net_buf_simple_add_le32(&msg, hour_active); 
        net_buf_simple_add_u8(&msg, 0); // phut
        // truongvv
		return bt_mesh_msg_send(cli->model, ctx, &msg);
	}
void send_to_server_0x4D_send_BH_active( uint8_t tid, uint16_t node, uint8_t end_acive, uint32_t hour_active){
        struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = node,
        .send_rel = false,
        .send_ttl = 7,
    };
    silvair_enocean.buttons[0].lvl.tid = tid;
    int err = bt_mesh_lvl_cli_set_unack_process_tan_BH_active(&silvair_enocean.buttons[0].lvl,&ctx2,end_acive,hour_active );
        if (err) {
        printk("Failed on svr off server BT : %d\n", err);
    }
	else {
		printk("send data on off gateway BH : tid-[%d] lvl-[%d], node - [%d]\n", tid, end_acive, node);
	}
}
uint8_t process_static_button( uint8_t number_btn){
    static uint8_t static_button = 0;
   
    static_button = (static_button & 0xF0) | (number_btn & 0x0F); // bit so 0-3
    static_button = (static_button & 0xEF) | ((data.led_1 & 0x01) << 4);// bit só 4
    static_button = (static_button & 0xDF) | ((data.led_2 & 0x01) << 5);// bit só 5
    static_button = (static_button & 0xBF) | ((data.led_3 & 0x01) << 6);// bit só 6
    printk("static_button 0x%02X\n", static_button);
    return static_button;
}

int bt_mesh_lvl_cli_set_unack_process_tan(struct bt_mesh_lvl_cli *cli,
			      struct bt_mesh_msg_ctx *ctx, uint8_t status_button, uint16_t common_ver, uint16_t Fw_ver, uint8_t Hw_ver,uint8_t loock_child, uint8_t state_mode )
	{
		BT_MESH_MODEL_BUF_DEFINE(msg, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK,
					12);
		bt_mesh_model_msg_init(&msg, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK);
		net_buf_simple_add_u8(&msg, 57);
        net_buf_simple_add_u8(&msg, Hw_ver);
        net_buf_simple_add_le16(&msg, common_ver);
        net_buf_simple_add_le16(&msg, Fw_ver);
        net_buf_simple_add_u8(&msg, MODEL_V3);
		net_buf_simple_add_u8(&msg, status_button);
		net_buf_simple_add_u8(&msg, loock_child);
		net_buf_simple_add_u8(&msg, state_mode);
        // truongvv
		return bt_mesh_msg_send(cli->model, ctx, &msg);
	}
void send_to_server_infor_0x4D(  uint16_t node){
    struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = node,
        .send_rel = false,
        .send_ttl = 7,
    };
    static uint16_t common_ver = COMMON_VER;
    static uint16_t Fw_ver = FW_VER;
    static uint8_t Hw_ver= HW_VER;
    uint8_t loock_child = data.Child_look;
    uint8_t state_mode= data_state.state_mode;
    update_led_send_to_app();
   
    int err = bt_mesh_lvl_cli_set_unack_process_tan(&silvair_enocean.buttons[0].lvl, &ctx2,data.send_data_led,common_ver,Fw_ver,Hw_ver,loock_child,state_mode );
    if (err) {
        printk("Failed data server BT : %d\n", err);
    }
	else {
		printk("send data data innit : node - [%d]\n", node);
	}
}

void send_to_update_mesh_button(bool mobile){
    uint8_t high_bits = 0b01110000; //0x70
    uint8_t low_bits = (data.led_3 << 2) | (data.led_2 << 1) | data.led_1;
    data.send_data_led = high_bits | low_bits;

    uint8_t er = send_data_to_level_mobile_new(23, data.send_data_led, 0x0001);
    if(er==0){
        printk(" update mobiule 0x[%02X] 1[%d] 2[%d] 3[%d]\n",data.send_data_led,data.led_1, data.led_2,data.led_3 );

    }else {
        send_data_to_server_on_off_server(23,data.send_data_led, adrr_gw );
        printk(" update  GW 0x[%02X] 1[%d] 2[%d] 3[%d]\n",data.send_data_led,data.led_1, data.led_2,data.led_3 );
    }
    
 
}
void update_led_send_to_app(){
    uint8_t high_bits = 0b01110000; //0x70
    uint8_t low_bits = (data.led_3 << 2) | (data.led_2 << 1) | data.led_1;
    data.send_data_led = high_bits | low_bits;
}
void BLE_Mesh_user_process_data(uint8_t tid, uint8_t level, uint16_t node){
    switch(tid){
        case 34:
            if (level == 1||level == 0 )
            {
                send_app=1;
                
                data.led_1 =level;
                led1++;
            }
            break;
        case 35:
            if (level == 1||level == 0 )
            {
                send_app=1;
                
                data.led_1 =level;
                led1++;
            }
            break;
    }
}
void send_to_serrver_data_inint(uint8_t count_alive_static, uint16_t node, uint8_t count_timer){
    if(count_alive_static==0){
        return;
    }
    if(count_alive_static<=10&&(count_timer==5||count_timer==6)){
        send_to_server_infor_0x4D(node);
    }

}
int bt_mesh_lvl_cli_sendArray_item_tan(struct bt_mesh_lvl_cli *cli,
			      struct bt_mesh_msg_ctx *ctx,uint8_t *array, uint16_t len, uint16_t adr)
	{
		BT_MESH_MODEL_BUF_DEFINE(msg, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK,
					len);
		bt_mesh_model_msg_init(&msg, ESP_BLE_MESH_MODEL_OP_GEN_USER_PROPERTY_SET_UNACK);
            for (uint16_t i = 0; i < len; i++) {
        net_buf_simple_add_u8(&msg, array[i]);
        }
        // truongvv
		return bt_mesh_msg_send(cli->model, ctx, &msg);
	}
void send_to_node_cli_array_0x4D(uint16_t node,uint8_t *array_4D, uint16_t len_4D){
        struct bt_mesh_msg_ctx ctx2 = {
        .net_idx = 0x00,
        .app_idx = 0x00,
        .addr = node,
        .send_rel = false,
        .send_ttl = 7,
    };
    int err = bt_mesh_lvl_cli_sendArray_item_tan(&silvair_enocean.buttons[0].lvl, &ctx2, array_4D, len_4D , ctx2.addr);
if (err) {
        printk("Failed data array server BT : %d\n", err);
    }
	else {
		printk("data aray node [0x%02X] [0x%02X] [0x%02X] [0x%02X] [0x%02X]- [%d]\n",array_4D[0],array_4D[1],array_4D[2],array_4D[3],array_4D[4],  node);
	}
}