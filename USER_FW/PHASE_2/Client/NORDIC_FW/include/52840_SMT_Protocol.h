
#ifndef _52840_SMT_Protocol_H_
#define _52840_SMT_Protocol_H_

#include <zephyr/bluetooth/mesh.h>
#include <zephyr/zephyr.h>
#include <cJSON.h>

#ifdef __cplusplus
extern "C" {
#endif


#define MAX_LEN_CHAR_JOB 30

#define MAX_SCHEDULE_SETTING 10
#define NUM_SIZE_ARRAY_VALUE 3
#define NUM_SIZE_ARRAY_JOB 2

#define MIN_CHAR_IN_TIME 3
#define MAX_CHAR_IN_TIME 12
typedef struct 
{
	uint8_t value[NUM_SIZE_ARRAY_VALUE];
} myData_t;
//count_down
typedef struct 
{
	uint8_t state;
	uint64_t timestamp;
	uint32_t time_run;
	myData_t data_setting;
} myJobCountDown_t;
typedef struct 
{
	uint8_t total; 
	myJobCountDown_t countDown_setting[MAX_SCHEDULE_SETTING];
} myCronjobCountDown_t;

//cronjob
#define MAX_SCHEDULE_SETTING 10
#define MIN_CHAR_IN_TIME 3
#define MAX_CHAR_IN_TIME 12
#define MAX_SCH_IN_ONE_TIME 4

typedef struct 
{
	uint8_t second;
	uint8_t minute;
	uint32_t hour;
} infoDataActiveDevice_t;

typedef struct 
{
	uint8_t id;
	uint8_t state;
} listId_t;

typedef struct 
{
	uint8_t second;
	uint8_t minute;
	uint8_t hour;
	// char dayOfMonth[MIN_CHAR_IN_TIME];
	// char dayOfWeek[MAX_CHAR_IN_TIME];
	// char month[MIN_CHAR_IN_TIME];
	uint8_t dayOfMonth;
	uint8_t dayOfWeek;
	uint8_t month;
	uint8_t stateActive;
	uint8_t numCommand;
	listId_t myListId[MAX_SCH_IN_ONE_TIME];
} timeSetting_t;

typedef struct 
{
	uint8_t totalJob;
	timeSetting_t myTimeSetting[MAX_SCHEDULE_SETTING];
} schedule_t;

void PROTO_processCmd(char *data);
bool processString(const char *input, int *result);
void processByteArray(uint8_t *byteArray, uint8_t length, char *additionalInfo);


bool myCronJob_checkSchNoRepeat(char *timeMday, char *timeMonth, char *timeWday);


bool myCronJob_checkAlwayRepeat(char *timeMday, char *timeMonth, char *timeWday);


bool myCronJob_checkWeekDayRepeat(char *timeMday, char *timeMonth, char *timeWday);

// bool BLE_Mesh_auto_config_bind_key(uint16_t app_index);

#ifdef __cplusplus
}
#endif

#endif /* _52833_MESH_H_ */