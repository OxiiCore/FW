/**
 ******************************************************************************
 * @file    IRSender.cpp
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include <IRSender.h>
#include "IRrecord.h"

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool irSending;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool isRmtInTx= false;
bool needStopSendToRecord = false;

// The generic functions of the abstract IRSender class
// The Carrier IR protocol has the bits in a reverse order (compared to the other heatpumps)
// See http://www.nrtm.org/index.php/2013/07/25/reverse-bits-in-a-uint8_t/

uint8_t IRSender_bitReverse(uint8_t x)
{
    //          01010101  |         10101010
    x = ((x >> 1) & 0x55) | ((x << 1) & 0xaa);
    //          00110011  |         11001100
    x = ((x >> 2) & 0x33) | ((x << 2) & 0xcc);
    //          00001111  |         11110000
    x = ((x >> 4) & 0x0f) | ((x << 4) & 0xf0);
    return x;
}

/*******************************************************************************
 * Application Funtions
 ******************************************************************************/
/*mark truyen truoc, bit LSB truyen truoc, muon truyen bit MSB truoc thi dao lai byte bang ham IRSender_bitReverse*/
void IRSender_addByteToTemplateUs(uint16_t* template_offset, uint8_t byte, int bitMarkLength, int zeroSpaceLength, int oneSpaceLength)
{
    uint8_t offset = 0;
    uint8_t pos = 0x01;
    for(int i = 0; i < 8; i++)
    {
        if(byte & pos) // bit 1
        {
            *(template_offset + offset) = bitMarkLength;  // mark
            *(template_offset + offset + 1) = oneSpaceLength; // space
            offset += 2;
        }
        else  // bit 0
        {
            *(template_offset + offset) = bitMarkLength; // mark
            *(template_offset + offset + 1) = zeroSpaceLength;// space
            offset += 2;
        }
        pos <<= 1;
    }
}

void IRSender_sendRaw(uint16_t* buf, uint16_t len, uint32_t hz)
{
    if(!irSending)
    {
        irSending = true;
    }
    rmtDriver_tx_init(hz);
    rmtDriver_send(buf, len);
}

/***********************************************/