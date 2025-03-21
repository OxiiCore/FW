#ifndef _SUM_H_
#define _SUM_H_

#ifdef __cplusplus
extern "C" {
#endif


#include "door.h"

#define delay_ms(ms) k_sleep(K_MSEC(ms));

#define FP_COMMAND_QUEUE_SIZE               10
#define BUFF_MAX                            49
#define FINGERPRINT_FRAME                   41

#define FINGERPRINTF_HEADER1    0xF1
#define FINGERPRINTF_HEADER2    0x1F
#define FINGERPRINTF_HEADER3    0xE2
#define FINGERPRINTF_HEADER4    0x2E
#define FINGERPRINTF_HEADER5    0xB6
#define FINGERPRINTF_HEADER6    0x6B
#define FINGERPRINTF_HEADER7    0xA8
#define FINGERPRINTF_HEADER8    0x8A
#define FINGERPRINTF_HEAD_SUM   (   FINGERPRINTF_HEADER1 + FINGERPRINTF_HEADER2 + \
                                    FINGERPRINTF_HEADER3 + FINGERPRINTF_HEADER4 + \
                                    FINGERPRINTF_HEADER5 + FINGERPRINTF_HEADER6 + \
                                    FINGERPRINTF_HEADER7 + FINGERPRINTF_HEADER8)
#define FINGERPRINTF_MAX_LENGTH_UART_PACKET BUFF_MAX
enum{
    FINGERPRINTF_STEP_HANDLE_HEADER1,
    FINGERPRINTF_STEP_HANDLE_HEADER2,
    FINGERPRINTF_STEP_HANDLE_HEADER3,
    FINGERPRINTF_STEP_HANDLE_HEADER4,
    FINGERPRINTF_STEP_HANDLE_HEADER5,
    FINGERPRINTF_STEP_HANDLE_HEADER6,
    FINGERPRINTF_STEP_HANDLE_HEADER7,
    FINGERPRINTF_STEP_HANDLE_HEADER8,
    FINGERPRINTF_STEP_HANDLE_LENGTH1,
    FINGERPRINTF_STEP_HANDLE_LENGTH2,
    FINGERPRINTF_STEP_HANDLE_FRAME_HEAD_CHECKING,
    FINGERPRINTF_STEP_HANDLE_DATA,
};



extern uint8_t FP_DisplayFlag;
extern uint8_t FP_InquireMatchingSuccessFlag;
extern uint8_t FP_InquireStateFlag;
extern uint8_t FP_MatchingSuccessFlag;
extern uint16_t ID_Result;
extern uint8_t valid_length;




typedef enum{
    Step_1 = 1,
    Step_2 = 2,
    Step_3 = 3,
    Step_4 = 4,
    Step_5 = 5,
    Step_6 = 6,
}TableStep;

enum{
    Failure = 0,
    Success = 1,
};

uint8_t SUM_Caculator(uint8_t* data, uint8_t ofset, uint16_t length);
uint8_t SUM_Caculator_F1(uint8_t* data, uint8_t ofset, uint16_t length);
uint8_t check_FN(uint8_t index, uint8_t value_fn,uint8_t SUM_check);
bool check_data(const uint8_t *data, uint16_t length);
uint8_t FP_process_5_byte(uint8_t* data);

typedef void (*FingerPrint_CallBack_Typedef)(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Lenght, uint8_t* buff);
void FINGERPRINT_CallBack_Init(FingerPrint_CallBack_Typedef FingerPrint_CallBack);
void FINGERPRINT_AppHandle(uint8_t Cmd_H, uint8_t Cmd_L, uint8_t Length, uint8_t* buff);
void check_flag();
void log_key(uint8_t index, uint8_t *data);
uint8_t convert_key_to_number(uint8_t key_pad);
uint8_t convert_two_digits(uint8_t high, uint8_t low);
#ifdef __cplusplus  
}
#endif

#endif /* _SUM_H_ */