#ifndef _QUEUE_H_
#define _QUEUE_H_

#include "door.h"

typedef struct QUEUEx_t
{
    uint8_t *p;
    uint8_t  element_size;
    uint8_t  queue_size;
    uint8_t  count;
    uint8_t in;
    uint8_t out;
}QUEUEx_t;
void  QUEUE_Init(QUEUEx_t *q,uint8_t* buffer,uint8_t queue_size, uint8_t element_size);
uint8_t    QUEUE_Push(QUEUEx_t *q,uint8_t* data);
uint8_t    QUEUE_Get(QUEUEx_t *q, uint8_t* buffer);
uint8_t    QUEUE_Empty(QUEUEx_t *q);
uint8_t    QUEUE_Delete(QUEUEx_t *q);
uint8_t    QUEUE_Full(QUEUEx_t *q);
uint8_t    QUEUE_Count(QUEUEx_t *q);
void setup_workqueue();

#endif