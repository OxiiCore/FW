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
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include "lwip/err.h"
#include "lwip/apps/sntp.h"
#include "Wifi_handler.h"
#include "MqttHandler.h"
#include "HttpHandler.h"
#include "esp_vfs.h"
#include "esp_vfs_fat.h"
#include "MKP_W_Protocol.h"
#include "cJSON.h"
#include "OutputControl.h"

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
 * Variables
 ******************************************************************************/
// const char *base_path = "/spiflash";
// static wl_handle_t s_wl_handle = WL_INVALID_HANDLE;

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
void time_logDateTime(time_t now)
{
    char strftime_buf[64];
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    strftime(strftime_buf, sizeof(strftime_buf), "%c", &timeinfo);
    log_info("The time log is: %s", strftime_buf);
}

void setTimeZone()
{
    time_t now;
    struct tm timeinfo;
    time(&now);

    char strftime_buf[64];
    // Set timezone e
    setenv("TZ", "UTC-07:00", 1);
    tzset();
    localtime_r(&now, &timeinfo);
    strftime(strftime_buf, sizeof(strftime_buf), "%c", &timeinfo);
    log_info("The current date/time in VN is: %s", strftime_buf);
}

void time_sync_notification_cb(struct timeval *tv)
{
    printf("sntp syn status: %d\n", sntp_get_sync_status()); //status compltete
    log_info("Notification of a time synchronization event");
    time_logDateTime(tv->tv_sec);
}

static void initialize_sntp(void)
{
    log_info("Initializing SNTP");
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    //sntp_set_sync_interval(15000);      //interval shorter here, default 1hour, min 15s
    // sntp_setservername(0, "pool.ntp.org");
    sntp_setservername(0, "time.google.com");
    sntp_set_time_sync_notification_cb(time_sync_notification_cb);
    sntp_init();
}

static void obtain_time(void)
{
    initialize_sntp();
    // wait for time to be set
    // time_t now = 0;
    // struct tm timeinfo = {0};
    // int retry = 0;
    // const int retry_count = 10;
    // while (timeinfo.tm_year < (2016 - 1900) && ++retry < retry_count)
    // {
    //     log_info("Waiting for system time to be set... (%d/%d)", retry, retry_count);
    //     vTaskDelay(2000 / portTICK_PERIOD_MS);
    //     time(&now);
    //     localtime_r(&now, &timeinfo);
    // }
}

/*RTC timer: Allows keeping the system time during any resets and sleep modes, only the power-up reset leads to resetting the RTC timer
    The settings for the system time source are as follows:
    RTC and high-resolution timer (default)
    RTC Clock Source: Internal 150kHz RC oscillator (default)
*/

void dateTime_init()
{
    setTimeZone();
    time_t now;
    struct tm timeinfo;
    time(&now);

    localtime_r(&now, &timeinfo);
    // Is time set? If not, tm_year will be (1970 - 1900).
    if (timeinfo.tm_year < (2016 - 1900))   //power on reset
    {
        log_info("Time is not set yet. Connecting to WiFi and getting time over NTP.");
        // WIFI_HANDLER_WAIT_CONECTED_NOMAL_FOREVER;
    }
    obtain_time();          //init one time ke ca co wifi hay k va co thoi gian, mat wifi co wifi lai auto poll sntp
  
}

void initDateTime()
{
    dateTime_init();
}

// void mount_fs()
// {
//     log_info("Mounting FAT filesystem");
//     // To mount device we need name of device partition, define base_path
//     // and allow format partition in case if it is new one and was not formated before
//     const esp_vfs_fat_mount_config_t mount_config = {
//         format_if_mount_failed : true,
//         max_files : 4,
//     };
//     esp_err_t err = esp_vfs_fat_spiflash_mount(base_path, "storage", &mount_config, &s_wl_handle);
//     if (err != ESP_OK)
//     {
//         log_error("=====================");
//         log_error("Failed to mount FATFS (0x%x)", err);
//         log_error("=====================\r\n");
//         return;
//     }
//     log_info("FATFS mounted.");
// }

/***********************************************/