

#include "gpio_door.h"
#include "key_pad.h"
#include <zephyr/device.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include "door.h"

struct data_button data_btn;
void KEYPAD_Register_Config(void)
{
    // Init Register
    KEYPAD_Write_Byte(TSM12_CTRL2, 0x0F);
    KEYPAD_Write_Byte(TSM12_CTRL2, 0x07);
    // Sensitivity Control Register Config 
    // KEYPAD_Write_Byte(0x01, TSM12_SENSITIVITY_HIGH);
    KEYPAD_Write_Byte(TSM12_SENSITIVITY_1, TSM12_SENSITIVITY_DEFAULT);
    KEYPAD_Write_Byte(TSM12_SENSITIVITY_2, TSM12_SENSITIVITY_DEFAULT);
    KEYPAD_Write_Byte(TSM12_SENSITIVITY_3, TSM12_SENSITIVITY_DEFAULT);
    KEYPAD_Write_Byte(TSM12_SENSITIVITY_4, TSM12_SENSITIVITY_DEFAULT);
    KEYPAD_Write_Byte(TSM12_SENSITIVITY_5, TSM12_SENSITIVITY_DEFAULT);
    KEYPAD_Write_Byte(TSM12_SENSITIVITY_6, TSM12_SENSITIVITY_DEFAULT);    // CTRL 1: Interrupt is on middle or high output, 
    // fast mode selection, First Touch Control - 5 seconds
    KEYPAD_Write_Byte(TSM12_CTRL1, 0x88);
    // Channel Sensing Control Register Config
    KEYPAD_Write_Byte(TSM12_CH_HOLD_1, 0x00);
    KEYPAD_Write_Byte(TSM12_CH_HOLD_2, 0x00);
    KEYPAD_Write_Byte(TSM12_CAL_HOLD_1, 0x00);
    KEYPAD_Write_Byte(TSM12_CAL_HOLD_2, 0x00);
    KEYPAD_Write_Byte(TSM12_REF_RST_1, 0xFF);
    KEYPAD_Write_Byte(TSM12_REF_RST_2, 0x0F);
    KEYPAD_Write_Byte(TSM12_REF_RST_1, 0x00);
    KEYPAD_Write_Byte(TSM12_REF_RST_2, 0x00);
}


#define PAD_ACTIVE_UNKNOWN     0
static uint8_t KEYPAD_Key_Read(void)
{
    volatile uint8_t temp[4] = {0, 0, 0,0};
    volatile uint8_t key_value = PAD_ACTIVE_UNKNOWN;
    temp[0] = KEYPAD_Read_Byte(TSM12_OUTPUT_1);   // 1 - 4
    if(temp[0]!=0 &&temp[0]!= 0xFF ){
        // printf("key-[8,0,*,7]  0X%02X \n", temp[0]);
    }
    temp[1] = KEYPAD_Read_Byte(TSM12_OUTPUT_2);   // 5 - 8
    if(temp[1]!=0&&temp[1]!= 0xFF ){
        // printf("key-[1,2,4,5]  0X%02X\n", temp[1] );
    }
    temp[2] = KEYPAD_Read_Byte(TSM12_OUTPUT_3);   // 9 - 12
         if(temp[2]!=0&&temp[2]!= 0xFF ){
        // printf("key-[3,6,9,12] 0X%02X\n", temp[2] );
    }
    temp[3] = KEYPAD_Read_Byte(0x11);   // 9 - 12
         if(temp[3]!=0&&temp[3]!= 0xFF ){
        // printf("key[3] 0x11 0X%02X\n", temp[3] );
    }
    for(uint8_t i = 0; i < sizeof(temp); i++)
    {
        if(temp[i] > 0)
        {
            switch(temp[i])
            {
                #ifdef WOODEN_DOOR_LOCK

                case 0x03:  
                case 0x02:
                case 0x01:
                {
                    if(i == 0 )     key_value = '3'; 
                    else if(i == 1) key_value = '*';
                    else if(i == 2) key_value = '2';
                
                    return key_value;
                }
                case 0x0C:  
                case 0x08:
                case 0x04:
                {
                    if(i == 0 )     key_value = '6'; 
                    else if(i == 1) key_value = '7';
                    else if(i == 2) key_value = '5';

                    return key_value;
                }
                case 0x30:  
                case 0x20:
                case 0x10:
                {
                    if(i == 0 )     key_value = '9'; 
                    else if(i == 1) key_value = '4';
                    else if(i == 2) key_value = '8'; 

                    return key_value;
                }
                case 0xC0: 
                case 0x80:
                case 0x40:
                {
                    if(i == 0 )     key_value = '#'; 
                    else if(i == 1) key_value = '1';
                    else if(i == 2) key_value = '0';

                    return key_value;
                }
                #else
                // case 0x10:
                //                 {
                //     if(i == 0 )     key_value = '7'; //2
                //     else if(i == 1) key_value = '1';//6
                //     else if(i == 2) key_value = '9';//12
                //     return key_value;
                // }
                case 0x20:
                                {
                    if(i == 0 )     key_value = '7'; //2
                    else if(i == 1) key_value = '1';//6
                    else if(i == 2) key_value = '9';//12
                    return key_value;
                }

                case 0x30:  

                {
                    if(i == 0 )     key_value = '7'; //2
                    else if(i == 1) key_value = '1';//6
                    else if(i == 2) key_value = '9';//12
                    return key_value;
                }
                case 0x80:
                                {
                    if(i == 0 )     key_value = '8'; //3
                    else if(i == 1) key_value = '2'; //7
                    else if(i == 2) key_value = '#'; //13

                    return key_value;
                }

                case 0x40: 
                                {
                    if(i == 0 )     key_value = '8'; //3
                    else if(i == 1) key_value = '2'; //7
                    else if(i == 2) key_value = '#'; //13

                    return key_value;
                }
                case 0xC0:  
                {
                    if(i == 0 )     key_value = '8'; //3
                    else if(i == 1) key_value = '2'; //7
                    else if(i == 2) key_value = '#'; //13

                    return key_value;
                }
                case 0x02: 
                                {
                    if(i == 0 )     key_value = '*'; //0
                    else if(i == 1) key_value = '4';//4
                    else if(i == 2) key_value = '3';//10
                    return key_value;
                }
                case 0x03:  
                                {
                    if(i == 0 )     key_value = '*'; //0
                    else if(i == 1) key_value = '4';//4
                    else if(i == 2) key_value = '3';//10
                    return key_value;
                }
                case 0x01:
    
                {
                    if(i == 0 )     key_value = '*'; //0
                    else if(i == 1) key_value = '4';//4
                    else if(i == 2) key_value = '3';//10
                    return key_value;
                }
                case 0x08:
                                {
                    if(i == 0 )     key_value = '0'; //1
                    else if(i == 1) key_value = '5';//5
                    else if(i == 2) key_value = '6';//11

                    return key_value;
                }
                case 0x04:
                                {
                    if(i == 0 )     key_value = '0'; //1
                    else if(i == 1) key_value = '5';//5
                    else if(i == 2) key_value = '6';//11

                    return key_value;
                }
                case 0x0C: 

                {
                    if(i == 0 )     key_value = '0'; //1
                    else if(i == 1) key_value = '5';//5
                    else if(i == 2) key_value = '6';//11

                    return key_value;
                }
                #endif
                default: 
                {
                    key_value = PAD_ACTIVE_UNKNOWN;
                    return key_value;
                }
            }  
        }   
    }
    
    return key_value;
}

uint8_t KEYPAD_Key_Pad_Scan_Again(void)
{
    uint8_t pad_active = PAD_ACTIVE_UNKNOWN;
    uint8_t pad_before_active = PAD_ACTIVE_UNKNOWN;
    uint32_t StartTime = 0;
    uint32_t Timeout = 50;
    uint8_t padActive = 0;
    uint8_t padInActive = 0;
        pad_before_active = pad_active;
        pad_active = KEYPAD_Key_Read();
        if(pad_active>0){
            // printf(" gia tri pad_active %d\n ", pad_active); 
            return pad_active;
        }
}




// uint8_t KEYPAD_Task_Manager(void)
// {
//     uint8_t pad_active = PAD_ACTIVE_UNKNOWN;
//     uint8_t count;

//         pad_active = KEYPAD_Key_Pad_Scan_Again();
//         if(pad_active!=0){
//                 printf("KEYPAD_Task_Manager 0x%02X , %d\n", pad_active, count);
//                 count=0; 
//         }
        
//     return pad_active;
// } 

char user_pass[MAX_PASS_LENGTH + 1] = {0}; // Buffer lưu chuỗi nhập
uint8_t pass_index = 0; // Chỉ số hiện tại của buffer

const char *strings_button[] = {
    "0", "1", "2", "3", "4", 
    "5", "6", "7", "8", "9", "*", "#"
};

char *button_led;
uint8_t number_led;

void MAP_Key_to_Led(uint8_t button){
   uint8_t Key = button;
   
        switch (Key)
            {
            case   BUTTTON_0:
            button_led="0";
            user_pass[pass_index++] = '0';
            number_led=1;
            data_btn.btn_0 =1;
            break;
            case    BUTTTON_1:
            button_led="1";
            user_pass[pass_index++] = '1';
            number_led=6;
           

            break;
            case BUTTTON_2:
             button_led="2";
             user_pass[pass_index++] = '2';
             number_led=7;
            data_btn.btn_2 =1;

            break;
            case BUTTTON_3:
            button_led="3";
            user_pass[pass_index++] = '3';
            number_led=10;
            data_btn.btn_3 =1;
      
            break;
            case BUTTTON_4:
            button_led="4";
            user_pass[pass_index++] = '4';
            number_led=4;
            data_btn.btn_4 =1;

            break;
            case BUTTTON_5:
            button_led="5";
            user_pass[pass_index++] = '5';
            number_led=5;
            data_btn.btn_5 =1;
 
            break;
            case BUTTTON_6:
            button_led="6";
            user_pass[pass_index++] = '6';
            number_led=11;
            data_btn.btn_6 =1;

            break;
            case BUTTTON_7:
            button_led="7";
            user_pass[pass_index++] = '7';
            number_led=2;
            data_btn.btn_7 =1;
            break;
            case BUTTTON_8:
            button_led="8";
            user_pass[pass_index++] = '8';
            number_led=3;
            data_btn.btn_8 =1;
            break;
            case BUTTTON_9:
            button_led="9";
            user_pass[pass_index++] = '9';
            number_led=12;
            data_btn.btn_9 =1;

            break;
            case BUTTTON_STAR:
            button_led="*";
            user_pass[pass_index++] = '*';
            number_led=0;
            data_btn.btn_star =1;

            break;
            case BUTTTON_Hash:
            button_led="#";
            user_pass[pass_index++] = '#';
            user_pass[pass_index] = '\0'; // Kết thúc chuỗi
            number_led=13;
            data_btn.btn_hash =1;
            break;

            default:
            break;
            }

        if (pass_index >= MAX_PASS_LENGTH+1) {
        // printf("qua dai!\n");
        memset(user_pass, 0, sizeof(user_pass)); // Reset buffer
        pass_index = 0; // Reset chỉ số
    }
}

void btn_off(uint8_t number_led, bool off){
 
        LED_Handle_Display(ET6034A_ADDRESS_1,number_led,0);

}
void check(bool check_btn, uint8_t delay){
    switch(check_btn){
                case 0:
        break; 
        //         case 0:
        // break; 
        //         case 0:
        // break; 
        //         case 0:
        // break; 
        //         case 0:
        // break; 
        //         case 0:
        // break; 
        //         case 0:
        // break; 
        //         case 0:
        // break; 
        //         case 0:
        // break; 
    }
}
#define KEYPAD_touch_STACK_SIZE 1024
#define KEYPAD_touch_PRIORITY 5
K_THREAD_STACK_DEFINE(KEYPAD_touch_stack_area, KEYPAD_touch_STACK_SIZE);
static struct k_thread KEYPAD_touch_thread_data;
uint8_t pad_active_new;
extern bool add_pass_new;
uint8_t count_pass=0;
bool count_key =0;

// uint8_t KEYPAD_Task_Manager(void)
// {
//     bool ret;
//     static uint8_t previous_pad_active = PAD_ACTIVE_UNKNOWN; 
//     uint8_t pad_active = PAD_ACTIVE_UNKNOWN;
//  uint8_t count_key =0;
//     pad_active = KEYPAD_Key_Pad_Scan_Again();
//     if(pad_active && button2_pressed){
     
//         MAP_Key_to_Led(pad_active);
//         printf(" add - %s number_led %d \n",button_led,number_led );
//         button2_pressed=0;
//         pad_active=0;
//     }
//     return pad_active;
// }
uint8_t key_temp;
extern bool check_ms_500;
uint8_t KEYPAD_Task_Manager(void)
{
    bool ret;
    static uint8_t previous_pad_active = PAD_ACTIVE_UNKNOWN; 
    uint8_t pad_active = PAD_ACTIVE_UNKNOWN;
    pad_active = KEYPAD_Key_Pad_Scan_Again();
    if (pad_active != previous_pad_active){

        MAP_Key_to_Led(pad_active);
        if(pad_active>0){
            printf(" data pass %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X:\n", user_pass[0],user_pass[1],user_pass[2],user_pass[3],user_pass[4],user_pass[5],user_pass[6],user_pass[7],user_pass[8] );
         
            LED_Handle_Display_delay(ET6034A_ADDRESS_1, number_led, 0x60,300);
            LED_Handle_Display_ON_ALL(ET6034A_ADDRESS_1,1);
            check_password_admin_user(pad_active,1);
        }
        if(pad_active==BUTTTON_Hash||pad_active==BUTTTON_STAR){
            switch (pad_active){
                case BUTTTON_Hash:
                    g_FN_1=1;
                    
                    memset(user_pass, 0, sizeof(user_pass)); // Reset buffer
                    pass_index = 0; // Reset chỉ số
                break;
                case BUTTTON_STAR:
                    memset(user_pass, 0, sizeof(user_pass)); // Reset buffer
                    pass_index = 0; // Reset chỉ số
                break;
            }
        }
        previous_pad_active = pad_active; // Cập nhật trạng thái trước
    }
    return pad_active;
}


void KEYPAD_touch(){
	while (1) {
        // if((count_key==0)&&(button_pressed_flag_2==0)){
        //     printf ("BTN off %d \n", number_led);
        //      LED_Handle_Display_delay(ET6034A_ADDRESS_1, number_led, 0x60,500);
        // }
        KEYPAD_Task_Manager();
        k_msleep(0.1);
	}
}
void create_task_KEYPAD_Task_Manager(void)
{
    k_thread_create(&KEYPAD_touch_thread_data, KEYPAD_touch_stack_area, K_THREAD_STACK_SIZEOF(KEYPAD_touch_stack_area),
                    KEYPAD_touch, NULL, NULL, NULL, KEYPAD_touch_PRIORITY, 0, K_NO_WAIT);
    k_thread_name_set(&KEYPAD_touch_thread_data, "KEYPAD_touch");
}


void KEYPAD_SleepMode(uint8_t mode)
{
    switch (mode)
    {
    case KEYPAD_WAKEUP_FROM_SLEEP_MODE:
        {
            // KEYPAD_Io_En_Pin_Reset();
            delay_us(10);
            
            KEYPAD_Write_Byte(TSM12_CTRL1, 0x88);
        }
        break;
    case KEYPAD_ENTER_SLEEP_MODE:
        {
            KEYPAD_Write_Byte(TSM12_CTRL1, 0x08);
            // KEYPAD_Io_En_Pin_Set();
            delay_us(10);
        }
        break;
    default:
        break;
    }
}

volatile Keypad_Exti_CallBack_Typedef Keypad_Exti_Callback_Irq = 0;
Keypad_CallBack_Typedef p_Keypad_CallBack;
Keypad_App_CallBack_Typedef p_Keypad_App_CallBack;
void KEYPAD_Exti_CallBack_Init(Keypad_Exti_CallBack_Typedef Keypad_Exti_CallBack)
{
    if(Keypad_Exti_CallBack != 0)
    {
        Keypad_Exti_Callback_Irq = Keypad_Exti_CallBack;

    }
}
void KEYPAD_CallBack_Init(Keypad_CallBack_Typedef Keypad_CallBack)
{
    if(Keypad_CallBack != 0)
    {
        p_Keypad_CallBack = Keypad_CallBack;
    }
}
void KEYPAD_App_CallBack_Init(Keypad_App_CallBack_Typedef Keypad_App_CallBack)
{
    if(Keypad_App_CallBack != 0)
    {
        p_Keypad_App_CallBack = Keypad_App_CallBack;
    }
}

void chek_ke_padpad(){

}