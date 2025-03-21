/**
 ******************************************************************************
 * @file    WatchDog.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/

#if !defined(WATCH_DOG_H)
#define WATCH_DOG_H

extern "C" {
   
/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
void ESP_resetChip();
void ESP_resetChipWithMcu();

}

#endif /*WATCH_DOG_H*/
