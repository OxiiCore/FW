/**
 ******************************************************************************
 * @file    BleControl.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __BLE_CONTROL_H
#define __BLE_CONTROL_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

extern "C" {

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
void BLEC_processMess(char * mes);
void BLEC_sendPropertyToMobile(char *localId, char *value_iro, char* pcode);

}

#endif /*__BLE_CONTROL_H*/
