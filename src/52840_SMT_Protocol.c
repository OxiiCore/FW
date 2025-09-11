#include <zephyr/kernel.h>

#include <cJSON.h>
#include "52840_SMT_Protocol.h"
#include "52840_timer.h"
#include "52840_nvs.h"
#include "52840_mesh.h"
#include <stdio.h>
#include <stdlib.h>  // Để sử dụng hàm malloc

#include <string.h>
#define MAX_STRING_LENGTH 100
uint8_t tid_json=0;
uint8_t level_json=0;
uint16_t u_json=0xFFFF;
extern uint64_t time_mesh_test;
myCronjobCountDown_t cronjobCountDown_setting;

schedule_t myCronjob;
schedule_t mySchedule;
struct CharArray {
    char data[MAX_STRING_LENGTH];
};

void PROTO_processCmd(char *data)
{ 
     uint8_t data_1day[8] ;
    uint8_t check_size;
    cJSON *msgObject = cJSON_Parse(data);
    printk("data Json %s\n", data);
    if(cJSON_HasObjectItem(msgObject,"d"))
    {
        cJSON* cronJobList = cJSON_GetObjectItem(msgObject,"d");
        uint8_t check_size = cJSON_GetArraySize(cronJobList);
        printk("data size Json D %d\n", check_size);
    if(check_size >= 0){
        for (int i =0; i <check_size; i++){
            cJSON* check_item_CountDown = cJSON_GetArrayItem(cronJobList, i);
            if(cJSON_HasObjectItem(check_item_CountDown,"r") && cJSON_HasObjectItem(check_item_CountDown,"v")&& cJSON_HasObjectItem(check_item_CountDown,"t")){
                printk("tim thay gia tri của irvt %d\n",i);
                uint8_t check_oji_r = cJSON_GetObjectItem(check_item_CountDown,"r")->valueint;
                // cronjobCountDown_setting.countDown_setting[i].state = check_oji_r;
                uint32_t check_oji_t = cJSON_GetObjectItem(check_item_CountDown,"t")->valueint;
                cronjobCountDown_setting.countDown_setting[i].time_run=check_oji_t;

                  cJSON* check_oji_v = cJSON_GetObjectItem(check_item_CountDown,"v");

                                if(!cJSON_IsArray(check_oji_v))
                    {
                        printk("V khong phai là 1 array");
                        return false;
                    }
                else
                {
                    uint8_t check_size_v = cJSON_GetArraySize(check_oji_v);
                    if(check_size_v != NUM_SIZE_ARRAY_VALUE)
                    {
                        printk("so luong phan tu khong du trong V");
                        return false;
                    }
                }

                for (uint8_t j = 0; j < NUM_SIZE_ARRAY_VALUE; j++)
                {
                 data_1day[j]= cJSON_GetArrayItem(check_oji_v, j)->valueint;
                 cronjobCountDown_setting.countDown_setting[i].data_setting.value[j] = data_1day[j];
                } 
                printk("gia tri den gio thu i %d state  %d , %d, %d, %d, %d\n",i, cronjobCountDown_setting.countDown_setting[i].state
                                                    , cronjobCountDown_setting.countDown_setting[i].time_run
                                                    ,cronjobCountDown_setting.countDown_setting[i].data_setting.value[0]
                                                    ,cronjobCountDown_setting.countDown_setting[i].data_setting.value[1]
                                                    ,cronjobCountDown_setting.countDown_setting[i].data_setting.value[2]
                                                   );
            }
        }

    }
}
    cJSON_Delete(msgObject);

}
void printByteArray(const uint8_t *byteArray, int length) {
    for (int i = 0; i < length; i++) {
        printf("%u ", byteArray[i]);
    }
    printf("\n");
}

void extractCharacters(const char *input, struct CharArray *result) {
    int i;
    
    
    for (i = 0; i < MAX_STRING_LENGTH && input[i] != '\0'; ++i) {
        result->data[i] = input[i];
    }

    result->data[i] = '\0';
}
bool processString(const char *input, int *result) {
    // Kiểm tra xem chuỗi có bắt đầu bằng '{' và kết thúc bằng '}' hay không
    struct CharArray charArray;
    memset(charArray.data, 0, sizeof(charArray.data));
    if (input[0] == '{' && input[strlen(input) - 1] == '}') {
        // Bỏ qua ký tự '{' ở đầu và '}' ở cuối
        char *substring = strndup(input + 1, strlen(input) - 2);
        // Chuyển đổi chuỗi thành giá trị int
        time_mesh_test = atoi(substring);
        // Giải phóng bộ nhớ đã cấp phát cho substring
        free(substring);
        return true;
    } 
    
    else if(input[0] == '[' && input[strlen(input) - 1] == ']') {
        char *sub_data_string = strndup(input + 1, strlen(input) - 2);
            PROTO_processCmd(sub_data_string);
        free(sub_data_string);
        // Trả về false nếu chuỗi không hợp lệ
        return true;
    }
        else if(input[0] == '(' && input[strlen(input) - 1] == ')') {
        char *sub_data_string_job = strndup(input + 1, strlen(input) - 2);
            // PROTO_processCmd_job(sub_data_string_job);
        free(sub_data_string_job);
        // Trả về false nếu chuỗi không hợp lệ
        return true;
    }
}
bool myCronJob_checkSchNoRepeat(char *timeMday, char *timeMonth, char *timeWday)
{
    if ((strcmp(timeMday, "?") == 0) || (strcmp(timeMday, "*") == 0)) return false;
    else if ((strcmp(timeMonth, "?") == 0) || (strcmp(timeMonth, "*") == 0)) return false;
    else if (strcmp(timeWday, "?") != 0) return false;
    else return true;
}

bool myCronJob_checkAlwayRepeat(char *timeMday, char *timeMonth, char *timeWday)
{
    if ((strcmp(timeMday, "*") == 0) && (strcmp(timeMonth, "*") == 0) && (strcmp(timeWday, "*") == 0)) return true;
    else return false;
}

bool myCronJob_checkWeekDayRepeat(char *timeMday, char *timeMonth, char *timeWday)
{
    if (strcmp(timeMday, "?") != 0) return false;
    else if (strcmp(timeMonth, "*") != 0) return false;
    else if ((strcmp(timeWday, "?") == 0) || (strcmp(timeWday, "*") == 0)) return false;
    else return true;
}


// void mySheduleExecute(void* arg){
//     for (uint8_t sch_count = 0; sch_count < mySchedule.totalJob; sch_count++){
//         // if ((mySchedule.myTimeSetting[sch_count].hour == timeLocal.tm_hour) && (mySchedule.myTimeSetting[sch_count].minute == timeLocal.tm_min) && (timeLocal.tm_sec < 10))

//     }

// }

int getBitValue(unsigned char byte, int k) {
    // Sử dụng toán tử bitwise để trích xuất giá trị của bit thứ k
    return (byte >> k) & 1;
}

void tach_mang(const uint8_t *data, size_t do_dai) {
    // Số lượng mảng con cần tạo
    size_t so_luong_mang_con = (do_dai + 9) / 10;
    uint8_t mang_con[10];
    printk("so luong mang con: %d\n", so_luong_mang_con);

    for (size_t i = 0; i < so_luong_mang_con; i++) {
        // Tính độ dài thực sự của mảng con
        size_t do_dai_mang_con = (i == so_luong_mang_con - 1) ? (do_dai % 10) : 10;
         printk("do_dai_job :%d , mang con [%d]\n",do_dai_mang_con, i);

        // Sao chép dữ liệu từ mảng data vào mảng con
        for (size_t j = 0; j < 10; j++) {
            mang_con[j] = data[i * 10 + j];
            
            mySchedule.myTimeSetting[i].stateActive = mang_con[2];// active
            mySchedule.myTimeSetting[i].numCommand = mang_con[3];
            mySchedule.myTimeSetting[i].minute = mang_con[4]; //phut
            mySchedule.myTimeSetting[i].hour = mang_con[5]; //gio
            mySchedule.myTimeSetting[i].dayOfMonth = mang_con[6]; //ngay trong thang
            mySchedule.myTimeSetting[i].dayOfWeek = mang_con[7]; //ngay trong tuan
            mySchedule.myTimeSetting[i].month = mang_con[8]; //thang
            printk("0x%02X ", mang_con[j]);
        }
        printk("\n");
        printk("job [%d] byte [%02X]\n", i, mang_con[1]);
        
            for (uint8_t k = 0; k < MAX_SCH_IN_ONE_TIME; k++)
            {
                mySchedule.myTimeSetting[i].myListId[k].id = getBitValue(mang_con[1], k);
                mySchedule.myTimeSetting[i].myListId[k].state = getBitValue(mang_con[1], k+4);  
                printk("button [%d] [%d] - %d  \n",k, mySchedule.myTimeSetting[i].myListId[k].id, mySchedule.myTimeSetting[i].myListId[k].state);

            }
        printk("job: [%d] act: [%d] number: [%d]\n \
                        phut: [%d] gio: [%d] DayofMon: [%d] DayofW: [%d] Month: [%d]"
                                                    ,i ,mang_con[2], mang_con[3]
                                                    ,mySchedule.myTimeSetting[i].minute //0x34 = 52
                                                    ,mySchedule.myTimeSetting[i].hour // 0x0A =10
                                                    ,mySchedule.myTimeSetting[i].dayOfMonth // 0x05 =5
                                                    ,mySchedule.myTimeSetting[i].dayOfWeek //0x02
                                                    ,mySchedule.myTimeSetting[i].month      // 0                               
                                                    );
        printk("\n");
    }
}

void processByteArray(uint8_t *byteArray, uint8_t length, char *additionalInfo) {
    uint8_t len_hexstring = length ;
    uint8_t byteArray_job;
    for (int i = 0; i < length; i++) {
        printk("0x%02X ", byteArray[i]);
    }
    printk("\n");
    if (byteArray[0] == 0x02 && byteArray[length-1] == 0x04){
        if(len_hexstring %10 ==0){
            mySchedule.totalJob=len_hexstring/10;
        }
        tach_mang(byteArray,len_hexstring);
    }
}

void processe_Cmd_data_json_Ir(uint8_t t_json, uint16_t u_json ){ 
    uint16_t u_value = u_json;
     printk("u_value %02X", u_value); 
    switch(t_json){
        case 44:
                uint8_t data_send[10] = {0};
                data_send[0] = t_json;
                for(uint8_t i =1; i<=10; i++){
                    
                }
                 printk("44");      
        break;
                case 42:
                 printk("42");      
        break;
                case 60:
                 printk("60");      
        break;

    }

}
extern bool send_app;
extern uint16_t adrr_gw;
void PROTO_processCmd_mesh(char *data)
{ 
    uint8_t check_size;
    char *newData = &data[1];  // Trỏ tới data[1]
    printk("Chuỗi bắt đầu từ data[0]\n");

   
    cJSON *msgObject = cJSON_Parse(data);
       if (msgObject == NULL) {
        printk("Error before:\n");
        return;
        }
    if(cJSON_HasObjectItem(msgObject, "d")) {
        cJSON* cronJobList = cJSON_GetObjectItem(msgObject, "d");
        uint8_t check_size = cJSON_GetArraySize(cronJobList);
        printk("data Json 2 \n");
        
        if (cronJobList) {
            // Extract the values
            cJSON* t_item = cJSON_GetObjectItem(cronJobList, "t");
            cJSON* u_item = cJSON_GetObjectItem(cronJobList, "u");
            cJSON* v_item = cJSON_GetObjectItem(cronJobList, "v");
            uint8_t  array_size_v = cJSON_GetArraySize(v_item);
            
            // Print the values App gửi xuong
            printk("data Json TID %d , addr 0x%04x, value %d \n", t_item->valueint, u_item->valueint, v_item->valueint );


            if (t_item && cJSON_IsNumber(t_item)) {
                if(t_item->valueint==44||t_item->valueint==42||t_item->valueint==60||t_item->valueint==9){
                    switch(t_item->valueint){
                        case 9:
                        tid_json = t_item->valueint;
                        level_json = v_item->valueint;
                        u_json = u_item->valueint;
                    send_data_to_server_on_off_server_8203(9, level_json,u_json);
                    // k_msleep(50);
                    // send_data_to_level_mobile_new(9, level_json, 0x0001);
                    // k_msleep(50);
                    send_app=1;

                        break;
                        case 44:
                         uint8_t data_send[10] = {0};
                         data_send[0]=t_item->valueint;
                        printk("array_size_v %d\n",array_size_v);
                        printk("v: ");
                        for (int i = 3; i < array_size_v; i++) {
                        cJSON *v_element = cJSON_GetArrayItem(v_item, i);
                        if (v_element != NULL) {
                        printk("%d ", v_element->valueint);
                            }
                        }

                         int16_t Vendor_t = cJSON_GetArrayItem(v_item,0)->valueint;
                            data_send[1] = (Vendor_t) & 0xff;
                            data_send[2] = (Vendor_t>>8) & 0xff;
                            // power
                            data_send[3] = cJSON_GetArrayItem(v_item,1)->valueint;
                            // mode
                            data_send[4] = cJSON_GetArrayItem(v_item,2)->valueint;
                            // temperature
                            data_send[5] = cJSON_GetArrayItem(v_item,3)->valueint;
                            // fan
                            data_send[6] = cJSON_GetArrayItem(v_item,4)->valueint;
                            // swingH 
                            data_send[7] = cJSON_GetArrayItem(v_item,5)->valueint;
                            // swingV
                            data_send[8] = cJSON_GetArrayItem(v_item,6)->valueint;
                            // add adr mobile
                            data_send[9] = 0x0001;
                            // send ow day
                            send_to_node_cli_array_0x4D(adrr_gw,data_send,10 );

                        printk("\n");

                        break;
                        case 42:
                        cJSON* meshValueDetail = cJSON_GetObjectItem(cronJobList,"v");
                         cJSON* meshValueMainDetail = cJSON_GetObjectItem(meshValueDetail,"m");
                        uint8_t size_main_value = cJSON_GetArraySize(meshValueMainDetail);


                        int16_t Protocol_t = cJSON_GetArrayItem(meshValueMainDetail,0)->valueint;
                        uint8_t Bits_t = cJSON_GetArrayItem(meshValueMainDetail,1)->valueint;
                        uint64_t Data_t = strtoull(cJSON_GetObjectItem(meshValueDetail,"s")->valuestring, NULL, 0);
                        
                        uint8_t Repeat_t = cJSON_GetArrayItem(meshValueMainDetail,2)->valueint;
                        uint8_t data_send_42[14] = {0};
                                  // tid
                                data_send_42[0] = 42;
                                // protocol
                                data_send_42[1] = Protocol_t & 0xff;
                                data_send_42[2] = Protocol_t>>8 & 0xff;
                                // bit
                                data_send_42[3] = Bits_t;
                                // data
                                data_send_42[4] = Data_t & 0xff;
                                data_send_42[5] = (Data_t>>8) & 0xff;
                                data_send_42[6] = (Data_t>>16) & 0xff;
                                data_send_42[7] = (Data_t>>24) & 0xff;
                                data_send_42[8] = (Data_t>>32) & 0xff;
                                data_send_42[9] = (Data_t>>40) & 0xff;
                                data_send_42[10] = (Data_t>>48) & 0xff;
                                data_send_42[11] = (Data_t>>56) & 0xff;
                                // repeat
                                data_send_42[12] = Repeat_t;
                                data_send_42[13]=0x0001;
                                // send o day
                                send_to_node_cli_array_0x4D(adrr_gw,data_send,12 );
                        break;
                        case 60:
                        // send 
                        uint8_t data_send_60[2] = {60, 1};
                        send_to_node_cli_array_0x4D(adrr_gw,data_send_60,3);
                        break;
                        case 64:

                        break;

                    }
                    return;
                }

                
            }
            if (u_item && cJSON_IsNumber(u_item)) {
                // printk("u: %d\n", u_item->valueint);
            }
            if (v_item && cJSON_IsNumber(v_item)) {
                // printk("v: %d\n", v_item->valueint);
                
            }
        } else {
            printk("Failed to get 'd' object.\n");
        }
    }

    cJSON_Delete(msgObject);

}
void printAllJobs(uint8_t count_job) {
    for (int job = 0; job < count_job; job++) {
        printk("Job %d\n", job + 1);
        printk("  Enable: 1 %d, 2 %d, 3 %d, 4 %d\n", cronjobCountDown_setting.countDown_setting[job].state.number[0],cronjobCountDown_setting.countDown_setting[job].state.number[1] , cronjobCountDown_setting.countDown_setting[job].state.number[2], cronjobCountDown_setting.countDown_setting[job].state.number[3]);
        printk("  Data Value: 1 %d, 2 %d, 3 %d, 4 %d \n", cronjobCountDown_setting.countDown_setting[job].data_setting.value[0],cronjobCountDown_setting.countDown_setting[job].data_setting.value[1] , cronjobCountDown_setting.countDown_setting[job].data_setting.value[2],cronjobCountDown_setting.countDown_setting[job].data_setting.value[3]);
        printk("  Time Run: %d minutes (0x%04X)\n", cronjobCountDown_setting.countDown_setting[job].time_run, cronjobCountDown_setting.countDown_setting[job].time_run);
    }
}
void printBits(uint8_t enable, uint8_t job) {
    printk("Enable bits:0x%02X \n", enable);
    uint8_t bitValue = 0; 
    for (int i = 0; i <=7 ; i++) {  // Duyệt qua từ bit cao nhất (bit 7) đến bit thấp nhất (bit 0)
         bitValue = (enable >> i) & 1;
        if (i < 4) {
            // Bit 0 đến bit 3 lưu vào state
            cronjobCountDown_setting.countDown_setting[job].state.number[i] = bitValue;  // enble
            // printk("Enable on off:[%d] - %d \n",i, bitValue );
        } else {
            // Bit 4 đến bit 7 lưu vào data_setting.value[i-4]
            cronjobCountDown_setting.countDown_setting[job].data_setting.value[i - 4] = bitValue;  // on off
            // printk("value on off:[%d] - %d \n",i, bitValue );
        }
        // printk("bitValue:[%d] - %d \n",i, bitValue );
    }
}
uint16_t combineBytes( uint8_t enable,uint8_t highByte, uint8_t lowByte, uint8_t job) {
    // Ghép hai byte thành một uint16_t
    uint16_t value_minus = (uint16_t)((highByte  << 8) | lowByte);

    printk("value_minus 0x%04X - ", value_minus);
    printBits(enable,job );
    return value_minus;
}
void PROTO_processCmd_Countdown(const char *data,  uint16_t len) {
    int index = 0; // Khởi tạo biến index để theo dõi vị trí
    uint8_t dataArray[40] = {0};
     
    
    // while (*data != '\0') { // Dừng lại khi gặp ký tự kết thúc chuỗi '\0'
    while (index<len){
        
         printk("CD Index: %d, Byte: %02X\n", index, (unsigned char)data[index]);
        data++; // Tăng con trỏ để chuyển sang ký tự tiếp theo
        index++; // Tăng index
        dataArray[index] = (unsigned char)*data;
    }
    

    cronjobCountDown_setting.total= index/3 -1;
     printk("so luong Job CD %d \n", cronjobCountDown_setting.total);
        for (int job = 0; job < cronjobCountDown_setting.total; job++) {
            
        uint16_t jobTime = combineBytes(dataArray[3 + job * 3], dataArray[4 + job * 3], dataArray[5 + job * 3], job);  // Lấy số phút cho job
        cronjobCountDown_setting.countDown_setting[job].time_run=jobTime;
      
        printk("Job %d e 0x%02X - H 0x%02X - L 0x%02X minutes\n",job,dataArray[3 + job * 3], dataArray[4 + job * 3], dataArray[5 + job * 3]);
    }
    printAllJobs(cronjobCountDown_setting.total);
    // write_data_timer();
}


bool processString_timer(const char *input, size_t input_len) {
    // Kiểm tra xem chuỗi có bắt đầu bằng '{' và kết thúc bằng '}' hay không
    if (input[0] == '{' && input[input_len - 1] == '}') {
        // Tạo một bản sao của chuỗi từ vị trí 1 đến vị trí input_len - 2
        char *substring = (char *)malloc(input_len - 2 + 1);
        if (substring == NULL) {
            return false; // Xử lý lỗi cấp phát bộ nhớ
        }
        memcpy(substring, input + 1, input_len - 2);
        substring[input_len - 2] = '\0';  // Kết thúc chuỗi

        // Chuyển đổi chuỗi thành giá trị int
        time_mesh_test = atoi(substring);

        // Giải phóng bộ nhớ đã cấp phát cho substring
        free(substring);
        return true;
    }
    else if (input[0] == '[' && input[input_len - 1] == ']') {
        char *sub_data_string = (char *)malloc(input_len - 2 + 1);
        if (sub_data_string == NULL) {
            return false; // Xử lý lỗi cấp phát bộ nhớ
        }
        memcpy(sub_data_string, input + 1, input_len - 2);
        // sub_data_string[input_len - 2] = '\0';

        PROTO_processCmd_Countdown(sub_data_string,input_len-2 );

        free(sub_data_string);
        return true;
    }
    else if (input[0] == '(' && input[input_len - 1] == ')') {
        uint8_t minute, hour, day_of_month, month, day_of_week;
        char *sub_data_string_job = (char *)malloc(input_len - 2 + 1);
        if (sub_data_string_job == NULL) {
            return false; // Xử lý lỗi cấp phát bộ nhớ
        }
        memcpy(sub_data_string_job, input + 1, input_len - 2);
        sub_data_string_job[input_len - 2] = '\0';

        // PROTO_processCmd_job(sub_data_string_job);
    

        free(sub_data_string_job);
        return true;
    }

    return false; // Trả về false nếu chuỗi không hợp lệ
}



uint32_t get2Bits(uint8_t data1, uint8_t data2, int startBit, int numBits) {
    uint8_t data[] = {data1, data2};  // Gộp 2 byte thành mảng dữ liệu

    if (startBit + numBits > 16) {  // Thay numBytes * 8 bằng 16 (2 byte = 16 bit)
        printf("Lỗi: Vị trí bit và số lượng bit vượt quá kích thước dữ liệu.\n");
        return 0;
    }

    uint32_t result = 0;  // Biến lưu giá trị của các bit
    for (int i = 0; i < numBits; i++) {
        int bitPosition = startBit + i;
        int byteIndex = bitPosition / 8;          // Tính chỉ số byte
        int bitIndex = 7 - (bitPosition % 8);     // Tính vị trí bit trong byte (từ trái sang phải)

        uint8_t bitValue = (data[byteIndex] >> bitIndex) & 1;  // Lấy giá trị của bit
        result = (result << 1) | bitValue;  // Thêm bit vào kết quả
    }
    printk(" 1 byte gia tri bit %d \n", result);

    return result;
}

uint32_t get1Bits(uint8_t data, int startBit, int numBits) {
    if (startBit + numBits > 8) {  // Thay 16 bằng 8 vì chỉ có 1 byte
        printf("Lỗi: Vị trí bit và số lượng bit vượt quá kích thước dữ liệu.\n");
        return 0;
    }

    uint32_t result = 0;  // Biến lưu giá trị của các bit
    for (int i = 0; i < numBits; i++) {
        int bitPosition = startBit + i;
        int bitIndex = 7 - bitPosition;  // Tính vị trí bit trong byte (từ trái sang phải)

        uint8_t bitValue = (data >> bitIndex) & 1;  // Lấy giá trị của bit
        result = (result << 1) | bitValue;  // Thêm bit vào kết quả
    }
    printk(" 2 byte gia tri bit %d \n", result);

    return result;
}

void printBits_cronjob(uint8_t enable, uint8_t ID_job) {
    printk("Enable bits:0x%02X \n", enable);
    uint8_t bitValue = 0; 
    for (int i = 0; i <=7 ; i++) {  // Duyệt qua từ bit cao nhất (bit 7) đến bit thấp nhất (bit 0)
         bitValue = (enable >> i) & 1;
        if (i < 4) {
            // Bit 0 đến bit 3 lưu vào state
            myCronjob.myTimeSetting[ID_job].stateActive = bitValue;  // enble
            printk("Enable on off:[%d] - %d \n",i, bitValue );
        } else {
            // Bit 4 đến bit 7 lưu vào data_setting.value[i-4]
            myCronjob.myTimeSetting[ID_job].numCommand = bitValue;  // on off
            printk("value on off:[%d] - %d \n",i, bitValue );
        }
        // printk("bitValue:[%d] - %d \n",i, bitValue );
    }
}

void PROTO_processCmd_cronjob(const char *data,  uint16_t len){
    static int index = 0; // Khởi tạo biến index để theo dõi vị trí
    static uint8_t dataArray[40] = {0};
        while (index<len){
        printk("CD Index: %d, Byte: %02X\n", index, (unsigned char)data[index]);
        data++; // Tăng con trỏ để chuyển sang ký tự tiếp theo
        index++; // Tăng index
        dataArray[index] = (unsigned char)*data;
    }
    myCronjob.Id_Job = dataArray[1]; // byte 1 job ID
    myCronjob.myTimeSetting[myCronjob.Id_Job].stateActive = dataArray[2];// byte 2 active
    myCronjob.myTimeSetting[myCronjob.Id_Job].dayOfWeek = dataArray[3]; // byte 4 thu trong tuan
    myCronjob.myTimeSetting[myCronjob.Id_Job].month = dataArray[4]; // byte 5 gia tri thang
    myCronjob.myTimeSetting[myCronjob.Id_Job].dayOfMonth = dataArray[5]; // byte 6 ngay trong thang
    myCronjob.myTimeSetting[myCronjob.Id_Job].hour =  dataArray[6]; // byte 7 gia tri gio
    myCronjob.myTimeSetting[myCronjob.Id_Job].minute =  dataArray[7]; // byte 8 gia tri gio
    myCronjob.myTimeSetting[myCronjob.Id_Job].numCommand =  dataArray[8]; // byte 9 tong hop cac nut bam
    write_data_myCronjob();
}

void printCronJobs() {
    for (int i = 0; i < 10; i++) {
        // Check if the job is active
        if (myCronjob.myTimeSetting[i].stateActive) {
            printk("Job ID: %d\n", i);
            printk("Active: %d\n", myCronjob.myTimeSetting[i].stateActive);
            printk("Day of Week: %d\n", myCronjob.myTimeSetting[i].dayOfWeek);
            printk("Month: %d\n", myCronjob.myTimeSetting[i].month);
            printk("Day of Month: %d\n", myCronjob.myTimeSetting[i].dayOfMonth);
            printk("Hour: %d\n", myCronjob.myTimeSetting[i].hour);
            printk("Minute: %d\n", myCronjob.myTimeSetting[i].minute);
            printk("Number of Commands: %d\n", myCronjob.myTimeSetting[i].numCommand);
            printk("--------------------------\n");
        }
    }
}