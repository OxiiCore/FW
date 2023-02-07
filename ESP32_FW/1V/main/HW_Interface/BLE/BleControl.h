/**
 ******************************************************************************
 * @file    Smarthome_HT_Gateway_W\main\template\header_file.h
 * @author  Makipos Co.,LTD.
 * @version 1.0
 * @date    Sep 25, 2017
 * @brief   
 * @history
 ******************************************************************************/


#ifndef __BLE_CONTROL_H
#define __BLE_CONTROL_H
#include "Global.h"
extern "C" {
/* Includes ------------------------------------------------------------------*/
/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
void BLEC_processMess(char * mes);
void BLEC_sendPropertyToMobile(char *localId, char *value_iro, char* pcode);
}
#endif /* __BLE_CONTROL_H */
