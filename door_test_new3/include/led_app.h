#ifndef _LED_APP_H_
#define _LED_APP_H_

#include "door.h"


#define	 DEFAULT_BRIGHTNESS  0x30
#define  ALLLED				 "1234567890*#$!@()"

enum{
  Kt1   =  '1',
  Kt2   =  '2',
  Kt3   =  '3',
  Kt4   =  '4',
  Kt5   =  '5',
  Kt6   =  '6',
  Kt7   =  '7',
  Kt8   =  '8',
  Kt9   =  '9',
  Kt0   =  '0',
  KtS   =  '*',
  KtT   =  '#',
  KtKt  =  '$',    //LockLeft
  KtP   =  '!',    //Battery
  KtC   =  '@',    //Bell
};


void LED_App_Handle_Display(const uint8_t* Str, uint8_t State);

#endif /*_LED_APP_H_*/