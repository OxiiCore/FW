/**
 ******************************************************************************
 * @file    irDecode.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "irDecode.h"
// #include "UartVoice.h"
// #include "FlashHandler.h"

/*******************************************************************************
 * Variables
 ******************************************************************************/
// irDecodeData_t irDecodeData[IR_DECODE_ID_MAX] = {
//     {UNKNOWN, {0,0,0},0, false, false},     //nut1
//     {UNKNOWN, {0,0,0},0, false, false},     //nut2
//     {UNKNOWN, {0,0,0},0, false, false},     //nut3
//     {UNKNOWN, {0,0,0},0, false, false},     //nut4    
//     {UNKNOWN, {0,0,0},0, false, false},     //on all
//     {UNKNOWN, {0,0,0},0, false, false}      //off all  
// };

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
// void irDecode_logIrSetting()
// {
//     for(uint8_t i = 0; i < IR_DECODE_ID_MAX; i++)
//     {
//         printf("ir setting id: %d: enable: %d, decodeType: %d, value:",i + 1, 
//         irDecodeData[i].isEnable,irDecodeData[i].decode_type);
//         uint16_t nbytes = irDecodeData[i].bits / 8;
//         for (uint16_t j = 0; j < nbytes; j++) {
//             printf("%02X",irDecodeData[i].state[j]);
//         }
//         printf("\n");
//     }
// }
// void irDecode_Init()
// {
//     printf("IR DECODE size off * %d: %d\n",IR_DECODE_ID_MAX,sizeof(irDecodeData_t) * IR_DECODE_ID_MAX);
//     if(!FlashHandler_getIrSettingInStore())
//     {
//         FlashHandler_saveIrSettingInStore();
//     }
//     irDecode_logIrSetting();
// }

/*luu y co the check: 1 decode co the match voi nhieu idx */
// bool irDecode_checkMatchData(irDecodeData_t decode)
// {
//     bool ret = false;
//     for(uint8_t i = 0; i < IR_DECODE_ID_MAX; i++)
//     {
//         if(irDecodeData[i].decode_type == decode.decode_type)
//         {
//             const bool hasState = hasACState(decode.decode_type);
//             if(!hasState)
//             {
//                 if(irDecodeData[i].value == decode.value)
//                 {
//                     printf("IR DECODE: match-id [%d]\n",i+1);
//                     //co the dung cho nhieu index nen van check tiep ma k return
//                     if(i <= IR_DECODE_ID_4)
//                     {
//                         uartVoice_sendToggleSwitchState(i+1);
//                     }
//                     else  if(i == IR_DECODE_ID_ON_ALL)
//                     {
//                         uartVoice_sendAllSwitchState(1);
//                     }
//                     else  if(i == IR_DECODE_ID_OFF_ALL)
//                     {
//                         uartVoice_sendAllSwitchState(0);
//                     }
//                     ret = true;
//                     // return true;
//                 }
//             }
//             else
//             {
//                 uint16_t nbytes = decode.bits / 8;
//                 bool isMatchAll = true;
//                 for (uint16_t j = 0; j < nbytes; j++) {
//                     if (irDecodeData[i].state[j]  != decode.state[j]) 
//                     {
//                         isMatchAll = false;
//                         break;
//                     }
//                 }
//                 if(isMatchAll)
//                 {
//                      printf("IR DECODE: match-id [%d]\n",i+1);
//                     //co the dung cho nhieu index nen van check tiep ma k return
//                     if(i <= IR_DECODE_ID_4)
//                     {
//                         uartVoice_sendToggleSwitchState(i+1);
//                     }
//                     else  if(i == IR_DECODE_ID_ON_ALL)
//                     {
//                         uartVoice_sendAllSwitchState(1);
//                     }
//                     else  if(i == IR_DECODE_ID_OFF_ALL)
//                     {
//                         uartVoice_sendAllSwitchState(0);
//                     }
//                     ret = true;
//                     // return true;
//                 }
//                 else
//                 {
//                     continue;
//                 }
//             }

//         }
//     }
//     return ret;
// }
// void irDecode_setEnableId(ir_decode_id_t id, bool isEnable)
// {
//     irDecodeData[id].isEnable = isEnable;
// }
// void irDecode_setDecode(irDecodeData_t decode, ir_decode_id_t id)
// {
//     irDecodeData[id] = decode;
//     irDecode_setEnableId(id, true);
//     FlashHandler_saveIrSettingInStore();
// }

const char* convertDecodeTypeToString(uint8_t decodeType) 
{
    switch (decodeType) 
    {
	    case -1:
		    return "UNKNOWN";
        case 0:
		    return "UNUSED";
        case 1:
		    return "RC5";
        case 2:
		    return "RC6";
        case 3:
		    return "NEC";
        case 4:
		    return "SONY";
        case 5:
		    return "PANASONIC";
        case 6:
	        return "JVC";
        case 7:
		    return "SAMSUNG";
        case 8:
		    return "WHYNTER";
        case 9:
		    return "AIWA_RC_T501";
        case 10:
		    return "LG";
        case 11:
		    return "SANYO";
        case 12:
		    return "MITSUBISHI";
        case 13:
		    return "DISH";
        case 14:
		    return "SHARP";
        case 15:
		    return "COOLIX";
        case 16:
	        return "DAIKIN";
        case 17:
		    return "DENON";
        case 18:
		    return "KELVINATOR";
        case 19:
		    return "SHERWOOD";
        case 20:
		    return "MITSUBISHI_AC";
        case 21:
		    return "RCMM";
        case 22:
		    return "SANYO_LC7461";
        case 23:
		    return "RC5X";
        case 24:
		    return "GREE";
        case 25:
		    return "PRONTO";
        case 26:
	        return "NEC_LIKE";
        case 27:
		    return "ARGO";
        case 28:
		    return "TROTEC";
        case 29:
		    return "NIKAI";
        case 30:
		    return "RAW";
        case 31:
		    return "GLOBALCACHE";
        case 32:
		    return "TOSHIBA_AC";
        case 33:
		    return "FUJITSU_AC";
        case 34:
		    return "MIDEA";
        case 35:
		    return "MAGIQUEST";
        case 36:
	        return "LASERTAG";
        case 37:
		    return "CARRIER_AC";
        case 38:
		    return "HAIER_AC";
        case 39:
		    return "MITSUBISHI2";
        case 40:
		    return "HITACHI_AC";
        case 41:
		    return "HITACHI_AC1";
        case 42:
		    return "HITACHI_AC2";
        case 43:
		    return "GICABLE";
        case 44:
		    return "HAIER_AC_YRW02";
        case 45:
		    return "WHIRLPOOL_AC";
        case 46:
	        return "SAMSUNG_AC";
        case 47:
		    return "LUTRON";
        case 48:
		    return "ELECTRA_AC";
        case 49:
		    return "PANASONIC_AC";
        case 50:
		    return "PIONEER";
        case 51:
		    return "LG2";
        case 52:
		    return "MWM";
        case 53:
		    return "DAIKIN2";
        case 54:
		    return "VESTEL_AC";
        case 55:
		    return "TECO";
        case 56:
	        return "SAMSUNG36";
        case 57:
		    return "TCL112AC";
        case 58:
		    return "LEGOPF";
        case 59:
		    return "MITSUBISHI_HEAVY_88";
        case 60:
		    return "MITSUBISHI_HEAVY_152";
        case 61:
		    return "DAIKIN216";
        case 62:
		    return "SHARP_AC";
        case 63:
		    return "GOODWEATHER";
        case 64:
		    return "INAX";
        case 65:
		    return "DAIKIN160";
        case 66:
	        return "NEOCLIMA";
        case 67:
		    return "DAIKIN176";
        case 68:
		    return "DAIKIN128";
        case 69:
		    return "AMCOR";
        case 70:
		    return "DAIKIN152";
        case 71:
		    return "MITSUBISHI136";
        case 72:
		    return "MITSUBISHI112";
        case 73:
		    return "HITACHI_AC424";
        case 74:
		    return "SONY_38K";
        case 75:
		    return "EPSON";
        case 76:
	        return "SYMPHONY";
        case 77:
		    return "HITACHI_AC3";
        case 78:
		    return "DAIKIN64";
        case 79:
		    return "AIRWELL";
        case 80:
		    return "DELONGHI_AC";
        case 81:
		    return "DOSHISHA";
        case 82:
		    return "MULTIBRACKETS";
        case 83:
		    return "CARRIER_AC40";
        case 84:
		    return "CARRIER_AC64";
        case 85:
		    return "HITACHI_AC344";
        case 86:
	        return "CORONA_AC";
        case 87:
		    return "MIDEA24";
        case 88:
		    return "ZEPEAL";
        case 89:
		    return "SANYO_AC";
        case 90:
		    return "VOLTAS";
        case 91:
		    return "METZ";
        case 92:
		    return "TRANSCOLD";
        case 93:
		    return "TECHNIBEL_AC";
        case 94:
		    return "MIRAGE";
        case 95:
		    return "ELITESCREENS";
        case 96:
	        return "PANASONIC_AC32";
        case 97:
		    return "MILESTAG2";
        case 98:
		    return "ECOCLIM";
        case 99:
		    return "XMP";
        case 100:
		    return "TRUMA";
        case 101:
		    return "HAIER_AC176";
        case 102:
		    return "TEKNOPOINT";
        case 103:
		    return "KELON";
        case 104:
	        return "TROTEC_3550";
        case 105:
		    return "SANYO_AC88";
        case 106:
		    return "BOSE";
        case 107:
		    return "ARRIS";
        case 108:
		    return "RHOSS";
        case 109:
		    return "AIRTON";
        case 110:
		    return "COOLIX48";
        case 111:
		    return "HITACHI_AC264";
        case 112:
		    return "KELON168";
        case 113:
		    return "HITACHI_AC296";
        default:
            return "OTHER";
    }
}

/***********************************************/