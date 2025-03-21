#include "door.h"

uint8_t Admin_user;
uint8_t add_pass;
uint8_t passs_nhap[2] ={0};
uint8_t intdex;
extern  uint16_t pass_user;
void save_password(uint8_t passs_new, uint8_t ID){
    printf("passs_new %02X\n", passs_new);
    if(intdex>=2){
    intdex=0;
    }
    if(add_pass&&passs_new!=0x23&&passs_new!=0x2A){
        passs_nhap[intdex] = passs_new;
    printf("passs_nhap, %d,  0x%02x, 0x%02x", intdex,passs_nhap[0],passs_nhap[1]);
    pass_user = (passs_nhap[0] << 8) | passs_nhap[1];
    if(intdex>=1){                                                                          
        if(intdex==0){
        }else if(intdex==1){
            add_user(ID,passs_nhap[0],0);
            add_user(ID,passs_nhap[1],1);
        }
            intdex=0;
            add_pass=0;
        }
    }
    intdex++; // Tăng 
}

void cleadr_pass_user_ID(uint8_t ID){
    printf("moi ban chonj ID\n");
    logInfor_data_pass_word();
    


}

void save_password_new(uint8_t passs_new, uint8_t ID){
uint8_t ID_ad = ID;
      uint64_t combined64 = ((uint64_t)user_pass[3] << 24) | 
                          ((uint64_t)user_pass[4] << 16) | 
                          ((uint64_t)user_pass[5] << 8)  | 
                          ((uint64_t)user_pass[6]);

    add_user_uint64(combined64,ID_ad);

    printf("passs new flas %02X, %02X, %02X, %02X, 0x%08LX\n",user_pass[3],user_pass[4],user_pass[5],user_pass[6], combined64 );
 
}
uint8_t check_state_mc = 0;
extern uint8_t state_mc;


uint16_t new_input=0;

void check_password(uint8_t passs) {   
    if (strcmp(user_pass, CORRECT_PASS) == 0) {
        printf(" CORRECT_PASS!\n");
        Motor_ON();
        check_state_mc=1;
    } else if(strcmp(user_pass, CORRECT_PASS_Admin) == 0){

  
        
    }else if(strcmp(user_pass, CORRECT_PASS_User) == 0){
        
        add_pass=1;
    }

    read_data_pass_word();
    logInfor_data_pass_word();
    new_input = (user_pass[0] << 8) | user_pass[1];
    
    // printf("Password  index new 0x%04X 0x%02X 0x%02X 0x%02X 0x%02X\n",new_input , user_pass[0], user_pass[1],  user_pass[2],  user_pass[3]);
     for (int i = 0; i < 20; i++) {
       
        if (data_pass_word[i].pass_user == new_input) {
            printf("Password  index %d: 0x%04X\n", i, new_input);
            Motor_ON();
            return; 
        }
    }
    memset(user_pass, 0, sizeof(user_pass)); // Reset buffer
    pass_index = 0; // Reset chỉ số
}

bool clear_ID = false;
bool Setting_mode = false;
void check_password_admin_user(uint8_t passs, uint8_t user_index)
{
        if(user_pass[4]==BUTTTON_Hash){
            printf(" CHECK PASS!\n");
            logInfor_data_pass_word();
                  uint64_t combined64 = ((uint64_t)user_pass[0] << 24) | 
                          ((uint64_t)user_pass[1] << 16) | 
                          ((uint64_t)user_pass[2] << 8)  | 
                          ((uint64_t)user_pass[3]);
            check_password_ON_OFF(combined64, 1);
            // for(int i =0; i <=20; i++){
            //     printk(" table user - %d\n", data_pass_word[i].ID_pass_user);
            // }
        }
            if(strcmp(user_pass, CORRECT_PASS_Admin_level_1) == 0){
                Setting_mode=true;
        
                printf(" Setting_mode Admin\n");
            }
            if(strcmp(user_pass, CORRECT_PASS_Admin) == 0){
            printf(" CORRECT_PASS Admin!\n");
            FINGERPRINT_DisPlay(GreenWithBlue);
            Admin_user = 1;
            }
            else if(strcmp(user_pass, CORRECT_PASS_User) == 0)
            {
                printf("CORRECT_PASS_User \n");
                FINGERPRINT_DisPlay(RedWithBlue);
                Admin_user = 3;
            }
            else if(strcmp(user_pass, CORRECT_PASS_clear_22) == 0)
            {
                printf("xoa User \n");
                Admin_user = 0;
                clear_ID=1;
            }
            else if(strcmp(user_pass, CORRECT_PASS_clear_25) == 0)
            {
                printf("xoa User ALL \n");
                if(Setting_mode ==true){
                    delete_data_pass_word();
                    Setting_mode = false;

                }
                
                Admin_user = 0;
                clear_ID=1;
            }

            if(clear_ID==1 ){
            
                uint8_t ID_cle =  convert_two_digits(user_pass[2], user_pass[3]);
                printk(" Bat dau xoa - %d",ID_cle);
                FINGERPRINT_DisPlay(Red);
            
                if(ID_cle!=0&& Setting_mode ==true){
                        for (uint8_t i = 0; i < 10; i++)
                        {
                        printk(" check - - : %d, State: 0x%08x,\n", i, data_pass_word[i].pass_user);
                            if(data_pass_word[i].ID_pass_user ==ID_cle){
                            printf(" xoa ID %d \n",data_pass_word[0].ID_pass_user );
                            Setting_mode = false;
                            FINGERPRINT_DisPlay(Blue);
                            delete_data__ID(ID_cle); 
                            k_sleep(K_MSEC(2));
                            FINGERPRINT_DisPlay(NoColor);
                            }
                        }
                    

                }
                

            }
            if(passs==BUTTTON_Hash && Admin_user==1&& Setting_mode==true)
            {
                 printf(" save admin!\n");
                save_password_new(1,Admin_user);
                FINGERPRINT_DisPlay(NoColor);
                Admin_user=0;
                Setting_mode=false;
            }
            if(passs==BUTTTON_Hash && Admin_user==3){
                 printf(" save user!\n");
                save_password_new(1,0);
                 FINGERPRINT_DisPlay(NoColor);
                Admin_user=0;
            }
       
} 


#define FN_touch_STACK_SIZE 1024
#define FN_touch_PRIORITY 5
K_THREAD_STACK_DEFINE(FN_touch_stack_area, FN_touch_STACK_SIZE);
static struct k_thread FN_touch_thread_data;
extern uint8_t FN_delete;
extern uint8_t FN_add;
uint8_t regiter_FN_5;

extern uint8_t regi_tan;
static void FINGERPRINT_Register_1()
{
    uint8_t step=1;
    printf("task ]\n");
    switch (step)
    {
    case 1:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x01, 0xED};
            if(regi_tan==1){
                FINGERPRINT_Send(data, sizeof(data));

            }
            
        }
        break;
    case 2:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x02, 0xEC};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case 3:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x03, 0xEB};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case 4:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x04, 0xEA};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case 5:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x05, 0xE9};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    case 6:
        {
            uint8_t data[] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A,\
            0x00, 0x08, 0x85, 0x00, 0x00, 0x00, 0x00, 0x01, 0x11, 0x06, 0xE8};
            FINGERPRINT_Send(data, sizeof(data));
        }
        break;
    default:
        break;
    }
}



void FN_touch(){
	while (1) {
        if(1){
            FINGERPRINT_Register_1();
        }
        k_msleep(500);
	}
}
void create_task_FN_2_Task_Manager(void)
{
    k_thread_create(&FN_touch_thread_data, FN_touch_stack_area, K_THREAD_STACK_SIZEOF(FN_touch_stack_area),
                    FN_touch, NULL, NULL, NULL, FN_touch_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&FN_touch_thread_data, "FN_touch");
}



