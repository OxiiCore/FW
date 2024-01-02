/* ========================================
 *
 * Copyright YOUR COMPANY, THE YEAR
 * All Rights Reserved
 * UNPUBLISHED, LICENSED SOFTWARE.
 *
 * CONFIDENTIAL AND PROPRIETARY INFORMATION
 * WHICH IS THE PROPERTY OF your company.
 *
 * ========================================
*/
#include "softDebug.h"
#include "stdarg.h"
#include "stdio.h"
/* ---- DEBUG ----- */

//static uint8_t stringDebug[100];
//void DEBUG_UC(const char *format, ...)
//{
//	va_list arg;
//	va_start(arg, format);
//	vsprintf((char*)stringDebug, format, arg); 
//	va_end(arg);
//}
static char bufferDebug[1024];
void DEBUG_SW_UART(const char *format, ...)
{
   	va_list arg;
	va_start(arg, format);
	vsprintf((char*)bufferDebug, format, arg);
//	R_SCI_UART_Write(&MCU_UART_ctrl, (uint8_t const*)bufferDebug, strlen(bufferDebug));
	va_end(arg); 
}

/* [] END OF FILE */
