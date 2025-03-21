#include <zephyr/zephyr.h>
#include <zephyr/kernel.h>
#include <cJSON.h>
#include "52840_SMT_Protocol.h"
#include "52840_timer.h"
#include <stdio.h>
#include <stdlib.h>  // Để sử dụng hàm malloc

#include <string.h>
#define MAX_STRING_LENGTH 100
extern uint64_t time_mesh_test;
myCronjobCountDown_t cronjobCountDown_setting;
// extern schedule_t myCronjob;
extern schedule_t mySchedule;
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
                cronjobCountDown_setting.countDown_setting[i].state = check_oji_r;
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



