
#include <zephyr/bluetooth/bluetooth.h>
#include <bluetooth/mesh/models.h>
#include <bluetooth/enocean.h>
#include <bluetooth/mesh/vnd/silvair_enocean_srv.h>
#include "model_handler.h"
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include "52840_nvs.h"

#include "smp_bt.h"
#include "dfu_dist.h"
#include "dfu_target.h"

extern struct gpio_dt_spec GPIO_17;
extern struct gpio_dt_spec GPIO_20;

extern bool w_switch_received_reset;
bool led_MSP_1;
bool led_MSP_2;

uint16_t addr_gateway;
uint16_t addr_gateway_send;
extern bool time_BH;
extern bool led_state;
extern bool last_led_state;
bool del_timer;

int send_data_to_level_server_update(const struct bt_mesh_lvl_set *set, uint8_t tid,uint16_t addr_node );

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
	struct bt_mesh_silvair_enocean_button *button =
		CONTAINER_OF(cli, struct bt_mesh_silvair_enocean_button, lvl);
	int index = button - &silvair_enocean.buttons[0];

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
static int previous_lvl = 0;

int lvl_led_set(struct bt_mesh_lvl_srv *srv, struct bt_mesh_msg_ctx *ctx,
                        const struct bt_mesh_lvl_set *set,
                        const struct bt_mesh_lvl_delta_set *set_delta,
                        struct bt_mesh_lvl_status *rsp) {
    // printk("opcode: %04x, level: %d, tid: %d, dia chi: 0x%04x, pub data: %d\n", srv->model->op->opcode, set->lvl, srv->tid.tid, ctx->addr,srv->pub_data);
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
}
static void lvl_led_get(struct bt_mesh_lvl_srv *srv, struct bt_mesh_msg_ctx *ctx,
		struct bt_mesh_lvl_status *rsp){
				struct my_ctx_lvl_srv *l_ctx =
	CONTAINER_OF(srv, struct my_ctx_lvl_srv, srv_lvl_srv);
	// printk("gia trị nhan duoc tư client: gia tri  TID: %d\n",  l_ctx->srv_lvl_srv.tid);
rsp->current = l_ctx->current_lvl_srv;
rsp->target = l_ctx->target_lvl_srv;
rsp->remaining_time = l_ctx->rem_time_lvl_srv;
		}
static const struct bt_mesh_lvl_srv_handlers lvl_handlers = {
    .set = lvl_led_set,

};
static struct my_ctx_lvl_srv my_ctx_lvl_srv = {
	.srv_lvl_srv = BT_MESH_LVL_SRV_INIT(&lvl_handlers),
};


void BLE_Mesh_processMsgLevel(uint8_t tid, int16_t level, uint16_t src_adr)
{
    printk("tid: %d, level: %d, src_adr: %04x\n", tid, level, src_adr);
    addr_gateway = src_adr - 1;

    // // if(set->lvl ==previous_lvl && srv->tid.tid != 106 ){    
    // // return;
    // // }
    switch (tid) {
        case TID_CP_BT_ID1:
        last_led_state =1;
            if ((level == 1)||(led_MSP_1 == 0)) {
                k_sleep(K_SECONDS(0.01));
                gpio_pin_set_dt(&GPIO_17, !level);   // blue
                led_MSP_1= 1;// den 1 sang
                led_state= 0; 
                send_app=1;
                led_MSP =TID_CP_BT_ID1; 
                return led_MSP_1;	
				break;
            } else if ((level == 0)||(led_MSP_1 == 1)) {
                k_sleep(K_SECONDS(0.01));
                gpio_pin_set_dt(&GPIO_17, !level);   // blue
                led_state= 1;
                send_app=1;
                led_MSP_1= 0;// den 1 off
                led_MSP =TID_CP_BT_ID1; 
                return led_MSP_1;
                break;
            }
        case TID_CP_CHECK_ALIVE:
            if (level == 1)
            {
                printk(" Check node alive\n");
                send_data_to_level_server(TID_UP_CHECK_ALIVE, 0, addr_gateway);  
                if(data.comand==false){                 
                send_data_to_level_server(TID_UP_BT_ID1, data.led_0, addr_gateway);  
                data.comand=true;
                command=true;
                }
            }
            break;

                case 100:
            if (level == 1||level == 0 )
            {
                send_data_to_level_mobile(7, data.BH_nvs, 0x0001);
            }
            break;
                case TID_CP_ACTIVE_DEVICE:
            if (level == 1||level==0)
            {
                time_BH=true;
                del_timer =true;
                send_data_to_level_mobile(TID_UP_ACTIVE_DEVICE, 0, addr_gateway);
            }
            break;
    }

}

void BLE_Mesh_generic_level_smarthiz_cb(struct bt_mesh_msg_ctx *data_ctx, struct net_buf_simple *data_buf)
{
	uint8_t tid = *(data_buf->data+2);
    uint16_t level = ((uint16_t)*(data_buf->data+1) << 8) | (uint16_t)(*(data_buf->data));
    uint16_t address = data_ctx->addr;

    BLE_Mesh_processMsgLevel(tid, level, address);
}


bool del_mobile= false;
void BLE_Mesh_user_smarthiz_cb(struct bt_mesh_msg_ctx *data_ctx, struct net_buf_simple *data_buf)
{
    // printk("User Smarthiz, src 0x%04x, dst 0x%04x, recv_ttl %d, rssi %d", data_ctx->addr, data_ctx->recv_dst, data_ctx->ctx.recv_ttl, data_rx->ctx.recv_rssi);
    printk("data: %s, len: %d", data_buf->data, data_buf->len);
	if (strncmp(data_buf->data, "tt:", 3) == 0) {
        // Chuyển đổi phần timestamp thành số nguyên
		printk("du lieu tho real time %s\n", data_buf->data);
        time_t timestamp = atoi(data_buf->data + 3);
		 memmove(data_buf->data, data_buf->data + 3, strlen(data_buf->data));
		 printk("du lieu real time %lld\n", data_buf->data);
		// convert_timestamp_to_time(data_buf->data);
    }  
	if (strncmp(data_buf->data, "tr:", 3) == 0) {
        // Chuyển đổi phần timestamp thành số nguyên
		// convert_timestamp_and_day(data_buf->data);
		printk("du lieu hen gio %s\n", data_buf->data);
    }  
		if (strncmp(data_buf->data, "del", 3) == 0) {
        // Chuyển đổi phần timestamp thành số nguyên
		del_mobile = true;
		printk("du lieu xoa mesh: %s\n", data_buf->data);
		
    } 
	printk("data nhan duoc %s\n", data_buf->data);
	uint8_t tid = *(data_buf->data+2);
	printk("giá trị TID user 0x%x", tid);

	// send_data_to_level_server(107, 0, 0x10); 
}

static struct bt_mesh_elem elements[] = {
	BT_MESH_ELEM(1,
		BT_MESH_MODEL_LIST(BT_MESH_MODEL_CFG_SRV,
        BT_MESH_MODEL_LVL_SRV(&my_ctx_lvl_srv.srv_lvl_srv),
            BT_MESH_MODEL_DFD_SRV(&dfd_srv),
					),
					BT_MESH_MODEL_NONE),
	BT_MESH_ELEM(2,
		BT_MESH_MODEL_LIST(
            			BT_MESH_MODEL_SILVAIR_ENOCEAN_BUTTON(
					&silvair_enocean, 0)
			BT_MESH_MODEL_DFU_SRV(&dfu_srv)
			// BT_MESH_MODEL_SILVAIR_ENOCEAN_BUTTON(
			// 		&silvair_enocean, 0)
					),
		BT_MESH_MODEL_NONE),};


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


bool BLE_Mesh_auto_config_bind_key(uint16_t app_index)
{
    uint8_t status = 0;
    struct bt_mesh_model *model_1 = NULL, *model_2 = NULL;

    model_1 = (struct bt_mesh_model*) &elements[0].models[1];
    model_2 = (struct bt_mesh_model*) &elements[1].models[0];
    // mod_bind((struct bt_mesh_model*) &elements[0].models[2], app_index);
    // mod_bind((struct bt_mesh_model*) &elements[0].models[3], app_index);
    // mod_bind((struct bt_mesh_model*) &elements[0].models[4], app_index);
    // mod_bind((struct bt_mesh_model*) &elements[0].models[5], app_index);
    // mod_bind((struct bt_mesh_model*) &elements[1].models[1], app_index);



    status = mod_bind(model_1, app_index);
    if (status == 0) {
        printk("bind key level server success\n");
    }
    else {
        printk("bind key level server fail, reason %d\n", status);
        return false;
    }

    status = mod_bind(model_2, app_index);
    if (status == 0) {
        printk("bind key level client success\n");
    }
    else {
        printk("bind key level client fail, reason %d\n", status);
        return false;
    }
    // info_provision.app_idx = app_index;
    // info_provision.element[SERVER] = primary_uniAdr;
    // info_provision.element[CLIENT] = primary_uniAdr + 1;

    return true;
}
