/**
 ******************************************************************************
 * @file    DateTime.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __DATE_TIME_H
#define __DATE_TIME_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"
#include <time.h>
#include <sys/time.h>
#include "lwip/err.h"
#include "lwip/apps/sntp.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
void Date_Time_with_timestamp(time_t timestamp);
void Date_Time_Initialize();

}

#endif /*__DATE_TIME_H*/