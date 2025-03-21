#include "led.h"
#include "led_app.h"
#include "door.h"

void LED_App_Handle_Display(const uint8_t* Str, uint8_t State)
{
    // uint8_t LedNumber = 0;
    // uint8_t DefaultBrightness = 0;
    // printf("led state %d\n",State );
    // if(State == LED_ON)
    // {
    //     DefaultBrightness = DEFAULT_BRIGHTNESS;
    // }else if(State == LED_OFF)
    // {
    //     DefaultBrightness = 0;
    // }
    // for(uint8_t i = 0; Str[i] != 0; i++)
    // {
    //     #ifdef WOODEN_DOOR_LOCK
        
    //     switch (Str[i])
    //     {
    //     case Kt1:
    //         LedNumber = 2;
    //         break;
    //     case Kt2:
    //         LedNumber = 3;
    //         break;
    //     case Kt3:
    //         LedNumber = 4;
    //         break;
    //     case Kt4:
    //         LedNumber = 1;
    //         break;
    //     case Kt5:
    //         LedNumber = 0;
    //         break;
    //     case Kt6:
    //         LedNumber = 5;
    //         break;
    //     case Kt7:
    //         LedNumber = 16;
    //         break;
    //     case Kt8:
    //         LedNumber = 11;
    //         break;
    //     case Kt9:
    //         LedNumber = 7;
    //         break;
    //     case Kt0:
    //         LedNumber = 12;
    //         break;
    //     case KtS:
    //         LedNumber = 15;
    //         break;
    //     case KtT:
    //         LedNumber = 10;
    //         break;
    //     case KtKt:
    //         LedNumber = 14;
    //         break;
    //     case KtP:
    //         LedNumber = 6;
    //         break;
    //     case KtC:
    //         LedNumber = 13;
    //         break;
    //     default:
    //         LedNumber = 18;
    //         break;
    //     }

    //     #else
    //     //KCN
    //     switch (Str[i])
    //     {
    //     case Kt1:
    //         LedNumber = 3;
    //         break;
    //     case Kt2:
    //         LedNumber = 4;
    //         break;
    //     case Kt3:
    //         LedNumber = 2;
    //         break;
    //     case Kt4:
    //         LedNumber = 5;
    //         break;
    //     case Kt5:
    //         LedNumber = 1;
    //         break;
    //     case Kt6:
    //         LedNumber = 6;
    //         break;
    //     case Kt7:
    //         LedNumber = 0;
    //         break;
    //     case Kt8:
    //         LedNumber = 7;
    //         break;
    //     case Kt9:
    //         LedNumber = 16;
    //         break;
    //     case Kt0:
    //         LedNumber = 10;
    //         break;
    //     case KtS:
    //         LedNumber = 15;
    //         break;
    //     case KtT:
    //         LedNumber = 11;
    //         break;
    //     case KtKt:
    //         LedNumber = 14;
    //         break;
    //     case KtP:
    //         LedNumber = 8;
    //         break;
    //     case KtC:
    //         LedNumber = 13;
    //         break;
    //     default:
    //         LedNumber = 18;
    //         break;
    //     }

    //     #endif

    //     if(LedNumber < 18)
    //     {
    //         LED_Handle_Display(ET6034A_ADDRESS_1, LedNumber, DefaultBrightness);
    //     }
    // }
}