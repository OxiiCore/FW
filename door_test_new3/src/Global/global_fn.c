#include "door.h"

uint64_t convert_4byte8_to_byte64(uint8_t byte_1, uint8_t byte_2,uint8_t byte_3,uint8_t byte_4){
   uint64_t result = 0;
   if((byte_1>=0x30)&&(byte_2>=0x30)&&(byte_3>=0x30)&&(byte_4>=0x30)){
        result |= (uint64_t)byte_1 << 0;  // Byte thấp nhất
        result |= (uint64_t)byte_2 << 8;  // Byte thứ 2
        result |= (uint64_t)byte_3 << 16; // Byte thứ 3
        result |= (uint64_t)byte_4 << 24; // Byte thứ 4
        return result;
      }
}
void print_char(uint8_t len){
    uint64_t bytesave=0;
    for (int i = 0; i < len + 1; i++) {
        // Kiểm tra nếu ký tự là NULL thì dừng lại
        if (user_pass[i] == '\0'||user_pass[i]==0x2A||user_pass[i]==0x23) {
            printf("  NULL\n");
            break;
        }   
    }
    if((user_pass[0]>=0x30)&&(user_pass[1]>=0x30)&&(user_pass[2]>=0x30)&&(user_pass[3]>=0x30)){
        bytesave =  convert_4byte8_to_byte64(user_pass[0],user_pass[1],user_pass[2],user_pass[3]);
    }
    if(bytesave!=0){
        add_user_uint64(bytesave, data_pass_word[0].total_user);
        add_pass_new=0;
        
    }
    printf("\n");
}



uint64_t pass_input=0;
bool add_pass_new=false;

void check_password_input(uint8_t passs) {   
    if(strcmp(user_pass, CORRECT_PASS_0) == 0){
        add_pass_new=true;
    }
    read_data_pass_word();
    logInfor_data_pass_word();
    pass_input |= (uint64_t)user_pass[0] << 0;  // Byte thấp nhất
    printf("Password  1- 0x%08llX ", pass_input);
    pass_input |= (uint64_t)user_pass[1] << 8;  // Byte thứ 2
    printf("Password  2- 0x%08llX ", pass_input);
    pass_input |= (uint64_t)user_pass[2] << 16; // Byte thứ 3
    printf("Password  3- 0x%08llX ", pass_input);
    pass_input |= (uint64_t)user_pass[3] << 24; // Byte thứ 4
    printf("Password  index new 0x%02X 0x%02X 0x%02X 0x%02X - 0x%08llX \n", user_pass[0], user_pass[1],  user_pass[2],  user_pass[3],pass_input );
     for (int i = 0; i < 20; i++) {
       
        if (data_pass_word[i].pass_user == pass_input) {
            printf("Password  index %d: \n", i);
            Motor_ON();
            return; 
        }
    }
    pass_input=0;
    memset(user_pass, 0, sizeof(user_pass)); // Reset buffer
    pass_index = 0; // Reset chỉ số
}
