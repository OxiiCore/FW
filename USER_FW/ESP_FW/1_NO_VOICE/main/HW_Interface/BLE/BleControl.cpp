/**
 ******************************************************************************
 * @file    BleControl.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "BleControl.h"
#include "BLE_handler.h"
#include "cJSON.h"
#include "MqttHandler.h"
#include "MKP_W_Protocol.h"
#include "HTG_Utility.h"
#include "UartVoice.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "BLE_CONTROL"

#ifndef DISABLE_LOG_ALL
#define BLE_CONTROL_LOG_INFO_ON
#endif

#ifdef BLE_CONTROL_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#endif

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void BLEC_sendPropertyToMobile(char *localId, char *value_iro, char* pcode)
{
    // không xử lý
}

void BLEC_processMess(char *mes)
{
    // không xử lý
}

/***********************************************/