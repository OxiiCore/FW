/**
 ******************************************************************************
 * @file    DateTime.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "DateTime.h"
#include "Wifi_handler.h"
#include "MqttHandler.h"
#include "HttpHandler.h"
#include "SMT_Protocol.h"
#include "OutputControl.h"
#include "timeCheck.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern struct tm timeLocal;
extern time_t time_now;

/*******************************************************************************
 * Definitions
 ******************************************************************************/
#define TAG "Date_Time"

#ifndef DISABLE_LOG_ALL
#define DATE_TIME_LOG_INFO_ON
#endif

#ifdef DATE_TIME_LOG_INFO_ON
#define log_info(format, ...) ESP_LOGI(TAG, format, ##__VA_ARGS__)
#define log_error(format, ...) ESP_LOGE(TAG, format, ##__VA_ARGS__)
#define log_warning(format, ...) ESP_LOGW(TAG, format, ##__VA_ARGS__)
#else
#define log_info(format, ...)
#define log_error(format, ...)
#define log_warning(format, ...)
#endif

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void Date_Time_with_timestamp(time_t timestamp) 
{
    struct timeval now = {
        .tv_sec = timestamp,
        .tv_usec = 0
    };
    settimeofday(&now, NULL);
    log_warning("Time synchronized to timestamp: %lld", timestamp);

    time(&time_now);
    localtime_r(&time_now, &timeLocal);
    log_warning("Current time: %s", asctime(&timeLocal));
}

void time_logDateTime(time_t now)
{
    char strftime_buf[64];
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    strftime(strftime_buf, sizeof(strftime_buf), "%c", &timeinfo);
    log_warning("The time log is: %s", strftime_buf);
}

void setTimeZone()
{
    time_t now;
    struct tm timeinfo;
    time(&now);
    char strftime_buf[64];
    setenv("TZ", "UTC-07:00", 1);
    tzset();
    localtime_r(&now, &timeinfo);
    strftime(strftime_buf, sizeof(strftime_buf), "%c", &timeinfo);
    log_warning("The current date/time in VN is: %s", strftime_buf);
}

void time_sync_notification_cb(struct timeval *tv)
{
    printf(" -> sntp syn status: %lu\n", sntp_get_sync_interval());
    log_info("Notification of a time synchronization event");
    time_logDateTime(tv->tv_sec);
}

static void initialize_sntp(void)
{
    log_info("Initializing SNTP");
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, "time.google.com");
    // sntp_set_time_sync_notification_cb(time_sync_notification_cb); // Deprecated in ESP-IDF 5.x
    sntp_init();
}

static void obtain_time(void)
{
    initialize_sntp();
}

void Date_Time_Initialize()
{
    setTimeZone();
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    if (checkRealTimeLocal() == false)
    {
        log_warning("Time is not set yet.");
    }
    obtain_time();
}

/***********************************************/