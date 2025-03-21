/**
 ******************************************************************************
 * @file    scenario.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#ifndef __SCENARIO_H
#define __SCENARIO_H

/* Includes ------------------------------------------------------------------*/
#include "Global.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported types ------------------------------------------------------------*/
#define MAX_NUM_TIME_RUN    2

typedef enum
{
    SCENARIO_NONE = 0,
    SCENARIO_MAIN = 1,
    SCENARIO_SUB = 2,
    MAX_SCENARIO,
} scenarioEuroWindow;

typedef enum
{
    KINH_DIEN = 0,
    CUA_DOC = 1,
    CUA_NGANG = 2,
    CUA_HAT = 3,
    REM_1 = 4,
    REM_2 = 5,

    CUA_LAT = 6,
    CUA_BAN_LE = 7,
    KINH_DIEN_MOT = 8,
    KINH_DIEN_HAI = 9,
    CUA_MAI = 10,

    MAX_SETTING_EW,
} nameSwitchEuroWindow;

typedef enum
{
    STEP_1 = 1,
    STEP_2,
    STEP_3,
    STEP_4,
    STEP_5,
    STEP_6,
    MAX_STEP,
} stepRunScenario;

typedef struct 
{
    uint8_t number;
	uint32_t time_run[MAX_NUM_TIME_RUN];
    uint32_t time_sleep;
} timeSinglePeriol;

typedef struct 
{
    bool state;
	uint32_t time_sleep;
} timePeriolFinal;

typedef struct 
{
	timeSinglePeriol oneSinglePeriol[MAX_SETTING_EW];
    uint32_t time_sleep;
    timePeriolFinal periol_final;
} timePeriolExecute;

/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
#define NAMESPACE_SCENARIO      "scenario"
#define KEY_SCENARIO_DATA       "scen_data"

#define ADR_KINH_DIEN       0x0100
#define ADR_TRUOT_DOC       0x0102
#define ADR_TRUOT_NGANG     0x0104
// #define ADR_CUA_HAT         0x0106
#define ADR_REM_1           0x0108
#define ADR_REM_2           0x010A

#define ADR_CUA_HAT         0x0200
#define ADR_CUA_LAT         0x0202
#define ADR_CUA_BAN_LE      0x0106
#define ADR_KINH_DIEN_MOT   0x0206
#define ADR_KINH_DIEN_HAI   0x0208
#define ADR_CUA_TRUOT_NGANG 0x020A
#define ADR_CUA_MAI         0x020C



#define ADR_BEGIN_SW_EW     ADR_KINH_DIEN



#include "driver/gpio.h"
#include <inttypes.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/portmacro.h>

#include <esp_clk.h>
#include <driver/gpio.h>
#include <soc/cpu.h>
// #include  "ngoai_vi.h"
// #include "gateway_config.h"

// #define GPIO_OUTPUT_IO32_SW1    GPIO_NUM_32
// #define GPIO_OUTPUT_IO33_SW2    GPIO_NUM_33
// #define GPIO_OUTPUT_IO25_SW3    GPIO_NUM_25
// #define GPIO_OUTPUT_IO26_SW4    GPIO_NUM_26

// #define GPIO_OUTPUT_IO27_DC1    GPIO_NUM_27
// #define GPIO_OUTPUT_IO14_DC2    GPIO_NUM_14
// #define GPIO_OUTPUT_IO13_DC3    GPIO_NUM_13
// #define GPIO_OUTPUT_IO18_DC4    GPIO_NUM_18

// #define GPIO_OUTPUT_IO4_RLY1    GPIO_NUM_4


/* Exported functions ------------------------------------------------------- */
void Scenario_reportStateEwToMobile();
void Scenario_processVoiceCommand(int16_t mapId);
void Scenario_initialize();
void Scenario_loadDataInStore();
void Scenario_settingSubScenario(uint8_t state, uint32_t time_sleep);
void Scenario_settingScenarioData(uint8_t id, uint32_t time_periol, uint32_t time_sleep);
void Scenario_settingNoNumberScenario(uint8_t id_1, uint8_t id_2, uint8_t id_3, uint8_t id_4, uint8_t id_5);
void Scenario_startPeriol(bool state);
bool Flash_saveScenarioData();
bool Flash_loadScenarioData();

#ifdef __cplusplus
}
#endif

#endif /*__SCENARIO_H*/
