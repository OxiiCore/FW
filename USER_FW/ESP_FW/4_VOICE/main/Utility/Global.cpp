/**
 ******************************************************************************
 * @file    Global.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "Global.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Global"

#ifndef DISABLE_LOG_ALL
#define GLOBAL_LOG_INFO_ON
#endif

#ifdef GLOBAL_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

/*******************************************************************************
 * Variables
 ******************************************************************************/


/***********************************************/