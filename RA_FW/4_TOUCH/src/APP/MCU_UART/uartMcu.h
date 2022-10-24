/*
 * uartMcu.h
 *
 *  Created on: Jul 5, 2022
 *      Author: tranq
 */

#ifndef UARTMCU_H_
#define UARTMCU_H_

#include <stdbool.h>
#include <stdint.h>
#include "r_sci_uart.h"


void uartMcu_Init(void);
void uartMcu_Task(void);
void uartMcu_SendFrame(uint8_t *frame, uint16_t len);
void uartMcu_SendMessage(char* str);
#endif /* UARTMCU_H_ */
