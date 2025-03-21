#ifndef _52840_TEST_H_
#define _52840_TEST_H_




#include <zephyr/zephyr.h>
#include <zephyr/kernel.h>

#include <cJSON.h>
#include "52840_SMT_Protocol.h"
#include "52840_timer.h"
#include <stdio.h>
#include <stdlib.h>  //malloc
#include "52840_nvs.h"
#include <string.h>
#include "model_handler.h"
#include "ultis_oxii.h"


#define NUMBER_1 1
#define NUMBER_2 2
#define NUMBER_3 3

#define FAIL 0
//[CP,TEST][CP,UINT1]

//[UP,OK][UP,UINT1]
#define APP_CP "CP"
#define DEVICE_UP "UP"
#define DEVICE_OK "OK"
#define DEVICE_PASS "PASS"
#define DEVICE_TEST "TEST"
#define DEVICE_USER "USER"
#define DEVICE_UINT1 "UINT1"
#define DEVICE_UINT2 "UINT2"
#define DEVICE_UINT3 "UINT3"
#define DEVICE_UINT4 "UINT4"
#define DEVICE_UINT5 "UINT5"
#define DEVICE_UINT6 "UINT6"
#define DEVICE_UINT7 "UINT7"
#define DEVICE_UINT8 "UINT8"



#endif /* _52840_TEST_H_*/