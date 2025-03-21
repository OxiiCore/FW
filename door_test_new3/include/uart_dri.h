#ifndef _UART_DRI_H_
#define _UART_DRI_H_

#ifdef __cplusplus
extern "C" {
#endif


#include "door.h"





void main_uart_rec(void);
void print_uart_send(char *buf);
void main_uart1(void);
void print_uart_send_1(char *buf);
// void main_uart_rec_1(void);
void UART_Send_String( uint8_t* str, uint8_t lenght);

#ifdef __cplusplus  
}
#endif

#endif /* _UART_DRI_H_ */