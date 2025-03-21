#include <zephyr/drivers/uart.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include "door.h"

#define UART_DEVICE_NODE DT_CHOSEN(zephyr_shell_uart)
#define MSG_SIZE 128
#define FRAME_START '['
#define FRAME_END ']'
extern QUEUEx_t fpCommandQueue;
extern FP_Command_t FP_CommandBuff[FP_COMMAND_QUEUE_SIZE];


static struct k_thread uart_process_thread_data;
K_THREAD_STACK_DEFINE(uart_process_stack, 1024);
K_MSGQ_DEFINE(uart_msgq, MSG_SIZE, 30, 4);

static const struct device *const uart_dev = DEVICE_DT_GET(UART_DEVICE_NODE);
static char rx_buf[MSG_SIZE];
static int rx_buf_pos;
static void FINGERPRINT_Revcommand_Handle(uint8_t rec);

void print_uart_send(char *buf) {
    int msg_len = strlen(buf);
    for (int i = 0; i < msg_len; i++) {
        uart_poll_out(uart_dev, buf[i]);
    }
}
void serial_cb(const struct device *dev, void *user_data)
{
    uint8_t c;
    //  printf("xua hien gia tri\n");
    while (uart_fifo_read(uart_dev, &c, 1) == 1) {

        if ((c == '\n' || c == '\r') && rx_buf_pos > 0) {
			/* terminate string */
			rx_buf[rx_buf_pos] = '\0';
			/* if queue is full, message is silently dropped */
			k_msgq_put(&uart_msgq, &rx_buf, K_NO_WAIT);
			/* reset the buffer (it was copied to the msgq) */
			rx_buf_pos = 0;
		} else if (rx_buf_pos < (sizeof(rx_buf) - 1)) {
			rx_buf[rx_buf_pos++] = c;
		}
    }
}

void uart_process_task(void *arg) {
    char tx_buf[MSG_SIZE];
    while (1) {
        if (k_msgq_get(&uart_msgq, &tx_buf, K_FOREVER) == 0) {
            printf("debug %s", tx_buf);
        }
    }
}

void main_uart_rec(void) {
    if (!device_is_ready(uart_dev)) {
        printk("UART device not ready!\n");
        return;
    }
    uart_irq_callback_user_data_set(uart_dev, serial_cb, NULL);
    uart_irq_rx_enable(uart_dev);
    printf("Starting UART reception...\n");
    k_thread_create(&uart_process_thread_data, uart_process_stack,
                    K_THREAD_STACK_SIZEOF(uart_process_stack),
                    uart_process_task, NULL, NULL, NULL,
                    K_PRIO_COOP(7), 0, K_NO_WAIT);
    k_thread_name_set(&uart_process_thread_data, "UART_Process_Thread");
}

#define UART_DEVICE_NODE_UART1 DT_NODELABEL(uart1)
#define MSG_SIZE 32
static struct k_thread uart_process_thread_data_1;
K_THREAD_STACK_DEFINE(uart_process_stack_1, 1024);
K_MSGQ_DEFINE(uart_msgq_1, MSG_SIZE, 300, 4);
static const struct device *const uart_dev_uart1 = DEVICE_DT_GET(UART_DEVICE_NODE_UART1);
static char rx_buf_1[MSG_SIZE];
uint8_t  rx_buf_pos_1;
uint8_t check_sum;

static uint32_t total_data_count = 0;

#define UART_BUFFER_SIZE 30  // Kích thước buffer cho dữ liệu UART

static uint8_t uart_buffer[UART_BUFFER_SIZE];
static uint32_t buffer_index = 0;
static bool start_detected = false;

void serial_cb_1(const struct device *dev, void *user_data)
{
    uint8_t c;
    while (uart_fifo_read(uart_dev_uart1, &c, 1) == 1) {
        FINGERPRINT_Revcommand_Handle(c);
    }
}
// void serial_cb_1(const struct device *dev, void *user_data)
// {
//     uint8_t c;
//     uint8_t count;
//     while (uart_fifo_read(uart_dev_uart1, &c, 1) == 1) {
//         if (((c==0xD0||c == '\n' || c == '\r'||c==0xF1)) && rx_buf_pos_1 > 0) {
// 			/* terminate string */
//             rx_buf_1[rx_buf_pos_1++] = c; 
//             rx_buf_1[rx_buf_pos_1] = '\0'; // Kết thúc chuỗi bằng '\0'			
//             rx_buf_pos_1 = 0;
// 			/* if queue is full, message is silently dropped */
// 			k_msgq_put(&uart_msgq_1, &rx_buf_1, K_NO_WAIT);
// 			/* reset the buffer (it was copied to the msgq) */
// 		} else if (rx_buf_pos_1 < (sizeof(rx_buf_1) - 1)) { 
// 			rx_buf_1[rx_buf_pos_1++] = c;
// 		}
//     }
// }
//uint16_t FINGERPRINT_ShearchID(void)   -- ham chẹck van tay khi co ngắtngắt
uint8_t valid_length = 0;    // Độ dài dữ liệu hợp lệ
void uart_process_task_1(void *arg) {
    char tx_buf[MSG_SIZE];
    uint8_t valid_data[MSG_SIZE]; // Mảng lưu dữ liệu hợp lệ
    uint8_t sum2 = 0;
    // while (1) {
    //     if (k_msgq_get(&uart_msgq_1, &tx_buf, K_FOREVER) == 0) {
    //         uint16_t length = strlen(tx_buf);
    //         if ((unsigned char)rx_buf_1[0] == 0xF1) { // Kiểm tra byte đầu tiên
    //             // printf("Rec [%02X] [%02X]\n", (unsigned char)rx_buf_1[0], rx_buf_1[1]);
               
    //             // Bắt đầu xử lý từ byte thứ 2 trong chuỗi
    //             for (int i = 0; i < 32; i++) {
    //                 // printf(" i %d - 0x%02X ",i, rx_buf_1[i]); // In giá trị từng byte
                    
    //                 // Tính checksum từ byte đầu tiên đến byte thứ i
    //                 sum2 = SUM_Caculator((uint8_t *)rx_buf_1, 0, i);
    //                 if (sum2 == rx_buf_1[i] && sum2 != 0x00 && i > 15) {
    //                     valid_length = i + 1; // Độ dài dữ liệu hợp lệ
    //                     memcpy(valid_data, rx_buf_1, valid_length);
    //                     FINGERPRINT_AppHandle(rx_buf_1[15],rx_buf_1[16], 30,rx_buf_1);

    //                     for (int j = 0; j < valid_length; j++) {
    //                         // printf("0x%02X ", valid_data[j]);
    //                     }

    //                     break; // Dừng kiểm tra nếu tìm thấy dữ liệu hợp lệ
    //                 }
    //             }
    //         }
    //         // printf("\n");
    //     }
    // }
}

// void uart_process_task_1(void *arg) {
//     char tx_buf[MSG_SIZE];
//     char tx_buf_new[MSG_SIZE];
//     uint8_t sum2=0;
//     uint8_t sum3=0;
//     uint8_t count=0;
//     while (1) {
//         if (k_msgq_get(&uart_msgq_1, &tx_buf, K_FOREVER) == 0) {
//              uint16_t length = strlen(tx_buf);
//             if ((unsigned char)rx_buf_1[0] == 0xF1) {
//                 printf("Received data\n");
//                 // Bắt đầu xử lý từ byte thứ 2 trong chuỗi
//                 for (int i = 0; i < 28; i++) {
//                 // Xử lý dữ liệu tại vị trí i
//                 printf("0x%02X", rx_buf_1[i]);
//                 sum2 = SUM_Caculator((uint8_t *)rx_buf_1, 0, i);
//                 printf("Calculated SUM: 0x%02X\n", sum2);
//                     if(sum2==rx_buf_1[i]&&(sum2!=0x00)&&(i>15)){
//                         printf("SUM = 0x%02X", sum2);
//                     }
//                 }
//             }
//             printf("\n");
//         }
//     }
// }



// void uart_process_task_1(void *arg) {
//     char tx_buf[MSG_SIZE];
//     char tx_buf_new[MSG_SIZE];
//     uint8_t sum2=0;
//     uint8_t sum3=0;
//     uint8_t count=0;
//     while (1) {
//         if (k_msgq_get(&uart_msgq_1, &tx_buf, K_FOREVER) == 0) {
//              uint16_t length = strlen(tx_buf);
//              printf("UART 1 len  %d: \n", length);
//             // for (size_t i = 0; i < strlen(tx_buf)+20; i++) {
//             //     tx_buf[0] = 0xF1;
//             //     if(i>=1){
//             //         tx_buf_new[i+1]= tx_buf[i];
//             //     }
                
//             //     sum2 = SUM_Caculator(tx_buf,0,i+1);
//             //     if(sum2 ==tx_buf[i+1]){
//             //         if((sum2!=0) &&(i>12)){
//             //             printf("SU1 \n ");
//             //             check_sum= sum2;
//             //             rx_buf_pos_1=0;
//             //         }
//             //     }
//             // printf("c: %d i:%d [%02X]-  - SUM-2- %02X \n",i,i , (unsigned char)tx_buf[i],sum2);
//             // }
//             printf("Calculated SUM: 0x%02X\n", sum2);
//             if ((unsigned char)rx_buf_1[0] == 0xF1) {
//                 printf("Received data\n");
//                 // Bắt đầu xử lý từ byte thứ 2 trong chuỗi
//                 for (int i = 0; i < 25; i++) {
//                 // Xử lý dữ liệu tại vị trí i
//                 printf("Received data: 0x%02X\n", rx_buf_1[i]);
//                 sum2 = SUM_Caculator((uint8_t *)rx_buf_1, 0, i);
//                  printf("Calculated SUM: 0x%02X\n", sum2);
                
//                 }
//             }
//             printf("\n");
//         }
//     }
// }



volatile uint8_t fingerprintTaskCheck = 0;
volatile uint8_t fpPowerState = 0;
volatile uint8_t spkPowerState = 0;
volatile uint8_t ledPowerState = 0;

void FINGERPRINT_App_Handle_Setting(uint8_t* Buff)
{
    /* Reload watchdog timer */


    fingerprintTaskCheck = 1;

    // /* Power on the Led, speaker, fingerprint module */
    // if(fpPowerState == RESET){
    //     Power_Active(PWR_FINGERPRINT_EN, PWR_ON);
    //     delay_ms(40);
    //     fpPowerState = SET;
    // }
    // if(ledPowerState == RESET){
    //     Power_Active(PWR_LED_EN, PWR_ON);
    //     ledPowerState = SET;   
    // }

    // /* Wakeup Keypad, Led module */
    // LED_SleepMode(LED_WAKEUP_FROM_SLEEP_MODE);
    // KEYPAD_SleepMode(KEYPAD_WAKEUP_FROM_SLEEP_MODE);

    // /* Check data and processing */
    // CheckByteInEeprom =  MAIN_CheckEepromIsEmpty();

    // switch (CheckByteInEeprom)
    // {
    // case MainHasData:
    // {
        MAIN_HandleAlreadyHasData(MainFpSource);
        delay_ms(20);
        // FINGERPRINT_DisPlay(Blue);
    //     break;
    // }
    // case MainError:
    // {
    //     FINGERPRINT_DisPlay(Blue);
    //     delay_ms(15);
    //     MAIN_HandleError(MainEepromError);
    //     break;
    // }
    // case MainEmptyData:
    // {
    //     FINGERPRINT_DisPlay(Blue);
    //     delay_ms(15);
    //     MAIN_HandleEmptyData();
    //     break;
    // }
    // default:
    //     break;
    // }

}

typedef void (*FingerPrint_App_CallBack_Typedef)(uint8_t* Buff);
FingerPrint_App_CallBack_Typedef p_FingerPrint_App_CallBack = 0;
static void FINGERPRINT_App_CallBack_Init(FingerPrint_App_CallBack_Typedef
                                        Fp_App_CallBack)
{
    
    if(Fp_App_CallBack != 0)
    {
        printf(" 123123 \n");
        p_FingerPrint_App_CallBack = Fp_App_CallBack;
    }
}
void main_uart_rec_1(void){
    
    uart_irq_callback_user_data_set(uart_dev_uart1, serial_cb_1, NULL);
    uart_irq_rx_enable(uart_dev_uart1);
    QUEUE_Init(&fpCommandQueue, (u8*)FP_CommandBuff, 
            FP_COMMAND_QUEUE_SIZE, sizeof(FP_Command_t));
    k_thread_create(&uart_process_thread_data_1, uart_process_stack_1, K_THREAD_STACK_SIZEOF(uart_process_stack_1),
    uart_process_task_1, NULL, NULL, NULL, K_PRIO_COOP(7), 0, K_NO_WAIT);
    FINGERPRINT_CallBack_Init(FINGERPRINT_AppHandle);
    // FINGERPRINT_App_CallBack_Init(FINGERPRINT_App_Handle_Setting);
    // MAIN_HandleAlreadyHasData(1);
}

void UART_Send_String(uint8_t *str, uint8_t length)
{
    for (uint8_t i = 0; i < length; i++) {
        uart_poll_out(uart_dev_uart1, str[i]);
    }
}



// Tan nhan du lieu  tu van tay
static void FINGERPRINT_Revcommand_Handle(uint8_t rec)
{
    uint8_t revByte = 0;
    static uint16_t lenRecv = 0;
    static uint8_t stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
    static uint8_t revByteCount = 0;
    static uint8_t revBuff[BUFF_MAX + 2];

    uint8_t checkSumHead = 0;
    revByte = rec ;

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
                    QUEUE_Push(&fpCommandQueue, &revBuff[0]);
                    // isNewFp = 1;
                    // printf("SUM [0x%02X]\n", revByte);
                }
            }
            
        break;
        default:
            stepRecv = FINGERPRINTF_STEP_HANDLE_HEADER1;
        break;
    }
}
