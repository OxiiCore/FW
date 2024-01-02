#include "irDecode.h"
#include "UartVoice.h"
#include "FlashHandler.h"
irDecodeData_t irDecodeData[IR_DECODE_ID_MAX] = {
    {UNKNOWN, {0,0,0},0, false, false},     //nut1
    {UNKNOWN, {0,0,0},0, false, false},     //nut2
    {UNKNOWN, {0,0,0},0, false, false},     //nut3
    {UNKNOWN, {0,0,0},0, false, false},     //nut4    
    {UNKNOWN, {0,0,0},0, false, false},     //on all
    {UNKNOWN, {0,0,0},0, false, false}      //off all  
};

void irDecode_logIrSetting()
{
    for(uint8_t i = 0; i < IR_DECODE_ID_MAX; i++)
    {
        printf("ir setting id: %d: enable: %d, decodeType: %d, value:",i + 1, 
        irDecodeData[i].isEnable,irDecodeData[i].decode_type);
        uint16_t nbytes = irDecodeData[i].bits / 8;
        for (uint16_t j = 0; j < nbytes; j++) {
            printf("%02X",irDecodeData[i].state[j]);
        }
        printf("\n");
    }
}
void irDecode_Init()
{
    printf("IR DECODE size off * %d: %d\n",IR_DECODE_ID_MAX,sizeof(irDecodeData_t) * IR_DECODE_ID_MAX);
    if(!FlashHandler_getIrSettingInStore())
    {
        FlashHandler_saveIrSettingInStore();
    }
    irDecode_logIrSetting();
}

/*luu y co the check: 1 decode co the match voi nhieu idx */
bool irDecode_checkMatchData(irDecodeData_t decode)
{
    bool ret = false;
    for(uint8_t i = 0; i < IR_DECODE_ID_MAX; i++)
    {
        if(irDecodeData[i].decode_type == decode.decode_type)
        {
            const bool hasState = hasACState(decode.decode_type);
            if(!hasState)
            {
                if(irDecodeData[i].value == decode.value)
                {
                    printf("IR DECODE: match-id [%d]\n",i+1);
                    //co the dung cho nhieu index nen van check tiep ma k return
                    if(i <= IR_DECODE_ID_4)
                    {
                        uartVoice_sendToggleSwitchState(i+1);
                    }
                    else  if(i == IR_DECODE_ID_ON_ALL)
                    {
                        uartVoice_sendAllSwitchState(1);
                    }
                    else  if(i == IR_DECODE_ID_OFF_ALL)
                    {
                        uartVoice_sendAllSwitchState(0);
                    }
                    ret = true;
                    // return true;
                }
            }
            else
            {
                uint16_t nbytes = decode.bits / 8;
                bool isMatchAll = true;
                for (uint16_t j = 0; j < nbytes; j++) {
                    if (irDecodeData[i].state[j]  != decode.state[j]) 
                    {
                        isMatchAll = false;
                        break;
                    }
                }
                if(isMatchAll)
                {
                     printf("IR DECODE: match-id [%d]\n",i+1);
                    //co the dung cho nhieu index nen van check tiep ma k return
                    if(i <= IR_DECODE_ID_4)
                    {
                        uartVoice_sendToggleSwitchState(i+1);
                    }
                    else  if(i == IR_DECODE_ID_ON_ALL)
                    {
                        uartVoice_sendAllSwitchState(1);
                    }
                    else  if(i == IR_DECODE_ID_OFF_ALL)
                    {
                        uartVoice_sendAllSwitchState(0);
                    }
                    ret = true;
                    // return true;
                }
                else
                {
                    continue;
                }
            }

        }
    }
    return ret;
}
void irDecode_setEnableId(ir_decode_id_t id, bool isEnable)
{
    irDecodeData[id].isEnable = isEnable;
}
void irDecode_setDecode(irDecodeData_t decode, ir_decode_id_t id)
{
    irDecodeData[id] = decode;
    irDecode_setEnableId(id, true);
    FlashHandler_saveIrSettingInStore();
}