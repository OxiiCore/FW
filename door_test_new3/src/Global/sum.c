
#include "door.h"




 
uint8_t SUM_Caculator(uint8_t* data, uint8_t ofset, uint16_t length)
{
    uint8_t i = 0;
    uint8_t sum = 0;
    for(i = ofset; i < length; i++){
        sum += data[i];
    } 
    return (uint8_t)((~sum)+1);
}


uint8_t SUM_Caculator_F1(uint8_t* data, uint8_t ofset, uint16_t length)
{
    uint8_t i = 0;
    uint8_t sum = 0xF1;
    for(i = ofset; i < length; i++){
        sum += data[i];
    } 
    return (uint8_t)((~sum)+1);
}

uint8_t FN_delete=0;
uint8_t FN_add=0;
extern uint8_t regi_tan;
uint8_t process_FN(uint8_t value){
    if(value==0x03){
        FN_delete=1;
        FN_add=1;
        regi_tan=1;
       
        printf("ox 03 bbbb \n");
    }else {
         printf("ox 03 aaaa\n");
        //  regi_tan=0;
       
        FN_delete=0;
        FN_add=0;
    }
}

uint8_t check_FN(uint8_t index, uint8_t value_fn,uint8_t SUM_check){

}

bool check_data(const uint8_t *data_buff, uint16_t length) {
    // Mảng mẫu để kiểm tra 8 byte đầu
    const uint8_t expected_header[8] = {0xF1, 0x1F, 0xE2, 0x2E, 0xB6, 0x6B, 0xA8, 0x8A};

    // Kiểm tra độ dài tối thiểu
    if (length < 13) {
        printf("Dữ liệu không đủ dài.\n");
        return false;
    }

    // Kiểm tra 8 byte đầu tiên
    if (memcmp(data_buff, expected_header, 8) != 0) {
        printf("́ no match\n");
        return false;
    }

    // Nếu 8 byte đầu tiên khớp, in ra và kiểm tra tiếp 5 byte cuối
    printf("byte 14:");
    for (int i = 14; i < 17; i++) {
        printf("0x%02X ", data_buff[i]);
    }
    printf("\n");
    printf("byte 15:");

       if (data_buff[15] == 0x01 && data_buff[16] == 0x11||data_buff[16] ==0x13) {
        printf("0x%02X ", data_buff[15]);
        if(data_buff[16] == 0x11&&(data_buff[ length-2]==0x00)){
            FINGERPRINT_SaveFingerPrint(data.count_ID);
            k_sleep(K_MSEC(200));
            FINGERPRINT_SaveFingerPrint(data.count_ID);
            // regi_tan =0;
        }
        handleCommand(&data_buff[length - 5]);
    }
    printf("\n");

    // In 5 byte cuối cùng
    printf("3 byte : ");
    for (int i = length - 5; i < length-2; i++) {
        printf("0x%02X ", data_buff[i]);
    }
   
    
    printf("\n");

    // Thêm logic kiểm tra nếu cần thiết cho 5 byte cuối (ví dụ: kiểm tra giá trị cụ thể)
    // Hiện tại chỉ trả về true nếu đến đây
    return true;
}

uint8_t check_regi=0;
extern uint8_t regi_tan;
static int consecutiveZeroCount = 0;
uint8_t FP_process_5_byte(uint8_t* data) {
    // Kiểm tra 3 byte đầu tiên
    if (data[1] == 0x00 && data[2] == 0x00 && data[3] == 0x00) {
        consecutiveZeroCount++; // Tăng số lần liên tiếp

        // Nếu đã kiểm tra 3 lần liên tiếp byte đầu tiên là 0x00
        if (consecutiveZeroCount >= 3) {
            printf("regi thanh cong  0x00\n");
            check_regi=1;
            FINGERPRINT_SaveFingerPrint(1);
            k_sleep(K_MSEC(20));
            FINGERPRINT_SaveFingerPrint(1);
            k_sleep(K_MSEC(20));
            FINGERPRINT_SaveFingerPrint(1);
            // regi_tan=0;
            return 1;  // Trả về 1 nếu thỏa mãn
        }
        // Kiểm tra byte thứ 4
        printf("Byte - 4: 0x%02X\n", data[3]);
        check_regi=0;
        return 0; // Trả về 0 nếu chưa đủ 3 lần liên tiếp
    }else {
    consecutiveZeroCount = 0; // Reset lại số lần nếu điều kiện không thỏa mãn
    printf("Ko thanh cong.\n");
    check_regi=0;
    return 0;

    }
    // Nếu không thỏa mãn điều kiện trên
    check_regi=0;

    return -1;  // Trả về -1 nếu không thỏa mãn điều kiện
}





static void FINGERPRINT_Revcommand_Handle(void)
{
    uint8_t revByte = 0;
    static uint16_t lenRecv = 0;
    static uint8_t stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
    static uint8_t revByteCount = 0;
    static uint8_t revBuff[BUFF_MAX + 2];

    uint8_t checkSumHead = 0;
    // revByte = UART_Rev_Byte(COM1);

    switch(stepRecv)
    {
        case FINGERPRINTF_STEP_HANDLE_HEADER1:

            if( revByte == FINGERPRINTF_HEADER1 )
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER2;
                revByteCount = 0;   //start
            } else 
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_HEADER2:

            if( revByte == FINGERPRINTF_HEADER2 )
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER3;
            } else
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_HEADER3:

            if( revByte == FINGERPRINTF_HEADER3 )
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER4;
            } else 
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_HEADER4:

            if( revByte == FINGERPRINTF_HEADER4 )
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER5;
            } else 
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_HEADER5:

            if( revByte == FINGERPRINTF_HEADER5 )
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER6;
            } else 
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_HEADER6:

            if( revByte == FINGERPRINTF_HEADER6 )
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER7;
            } else
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_HEADER7:

            if( revByte == FINGERPRINTF_HEADER7 )
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER8;
            } else 
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_HEADER8:

            if( revByte == FINGERPRINTF_HEADER8 )
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_LENGTH1;

            } else 
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_LENGTH1:
            {
                revBuff[revByteCount++] = revByte;
                lenRecv = (revByte << 8)&0xFF00;
                stepRecv = FINGERPRINTF_STEP_HANDLE_LENGTH2;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_LENGTH2:

            lenRecv |= revByte;
            if( lenRecv > FINGERPRINTF_MAX_LENGTH_UART_PACKET)
            {
                //Length of message is overflow
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
            } else 
            {
                revBuff[revByteCount++] = revByte;
                stepRecv = FINGERPRINTF_STEP_HANDLE_FRAME_HEAD_CHECKING;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_FRAME_HEAD_CHECKING:

            checkSumHead = FINGERPRINTF_HEAD_SUM + (lenRecv >> 8) + (lenRecv&0xFF);
            checkSumHead = (~checkSumHead) + 1;
            if( checkSumHead != revByte)
            {
                //Check sum wrong
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
            } else 
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_DATA;
            }
        break;

        case FINGERPRINTF_STEP_HANDLE_DATA:

            if(revByteCount < lenRecv + 1)
            {
                revBuff[revByteCount++] = revByte;

            } else 
            {
                stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
                if( revByte == SUM_Caculator(&revBuff[2], 0, lenRecv - 1)) //-1 because ignore checksum byte
                { 
                    // QUEUE_Push(&fpCommandQueue, &revBuff[0]);
                    // isNewFp = 1;
                }
            }
            
        break;
        default:
            stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
        break;
    }
}


uint8_t g_FN_1 = 0;// hoc van tay
bool g_FN_2 = false;
bool g_KEY_1 = false;
bool g_KEY_2 = false;

void MAIN_HandleButtonConfig(){
    if(g_KEY_1==true){
        g_FN_1 = 1;
    }else g_FN_1=0;

}
void check_flag(){
    MAIN_HandleButtonConfig();

}

void process_main(){
    if(g_FN_1==0){
        MAIN_HandleAlreadyHasData(1);
    }else if (g_FN_1==1){
        create_task_FN_Task_Manager();
        task_RegisterId();
    }else if(g_FN_1==2){
        //clear fn
    }   
}


void log_key(uint8_t index, uint8_t *data){
    for(uint8_t i; i <=index; i++){
        printf("%s",data[i] );
    }
    printf("\n");

}

uint8_t convert_key_to_number(uint8_t key_pad) {
    if (key_pad >= 0x30 && key_pad <= 0x39) {
        return key_pad - 0x30;
    }
    // return 0xFF; // Giá trị không hợp lệ
}

uint8_t convert_two_digits(uint8_t high, uint8_t low) {
    uint8_t num1 = convert_key_to_number(high);
    uint8_t num2 = convert_key_to_number(low);

    if (num1 == 0xFF || num2 == 0xFF) {
        return 0xFF; // Trả về lỗi nếu có ký tự không hợp lệ
    }


    return num1 * 10 + num2; // Ghép thành số hai chữ số
}