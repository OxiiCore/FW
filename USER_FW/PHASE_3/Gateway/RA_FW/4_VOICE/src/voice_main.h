/**
 ******************************************************************************
 * @file    voice_main.h
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
* DISCLAIMER
* This software is supplied by Renesas Electronics Corporation and is only
* intended for use with Renesas products. No other uses are authorized. This
* software is owned by Renesas Electronics Corporation and is protected under
* all applicable laws, including copyright laws.
* THIS SOFTWARE IS PROVIDED "AS IS" AND RENESAS MAKES NO WARRANTIES REGARDING
* THIS SOFTWARE, WHETHER EXPRESS, IMPLIED OR STATUTORY, INCLUDING BUT NOT
* LIMITED TO WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE
* AND NON-INFRINGEMENT. ALL SUCH WARRANTIES ARE EXPRESSLY DISCLAIMED.
* TO THE MAXIMUM EXTENT PERMITTED NOT PROHIBITED BY LAW, NEITHER RENESAS
* ELECTRONICS CORPORATION NOR ANY OF ITS AFFILIATED COMPANIES SHALL BE LIABLE
* FOR ANY DIRECT, INDIRECT, SPECIAL, INCIDENTAL OR CONSEQUENTIAL DAMAGES FOR
* ANY REASON RELATED TO THIS SOFTWARE, EVEN IF RENESAS OR ITS AFFILIATES HAVE
* BEEN ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.
* Renesas reserves the right, without notice, to make changes to this software
* and to discontinue the availability of this software. By using this software,
* you agree to the additional terms and conditions found by accessing the
* following link:
* http://www.renesas.com/disclaimer *
* Copyright (C) 2019 Renesas Electronics Corporation. All rights reserved.
*******************************************************************************/

#ifndef __VOICE_MAIN_H
#define __VOICE_MAIN_H

/*******************************************************************************
 Include
*******************************************************************************/

/*******************************************************************************
 Macro definitions
*******************************************************************************/
#define RECOG_FLOW_ONE_STAGE     1                       // Only recognize one group, please define ONE_STAGE_GROUP_INDEX.
#define RECOG_FLOW_TWO_STAGE     2                       // To recognize trigger word first, then recognize command word.

#define RECOG_FLOW               RECOG_FLOW_TWO_STAGE
//#define SUPPORT_SPEEX_PLAY
//#define SUPPORT_RECOG_TWO_MODEL                          // Recognize two model by two DSpotter instance at the same time, the CPU/RAM/Model_ROM usage will double.
//#define SUPPORT_VOICE_TAG
//#define SUPPORT_VAD
#define ALWAYS_TRIGGER_MODE        //RESG  (Define if selecting Always Return to Trigger Mode after every Command)

#if RECOG_FLOW == RECOG_FLOW_ONE_STAGE
//RESG    #define ONE_STAGE_GROUP_INDEX       GROUP_INDEX_COMMAND   // The index of recognition group(A packed model file may have many groups).
    #define ONE_STAGE_GROUP_INDEX       GROUP_INDEX_TRIGGER   //RESG The index of recognition group(A packed model file may have many groups).
#endif

enum
{
    VOICE_MAP_ID_TRIGGER = -1,  // trigger: ô xi, ô xy...

    VOICE_MAP_ID_MO_TAT_CA = 39,
    VOICE_MAP_ID_DONG_TAT_CA = 40,
    VOICE_MAP_ID_MO_CUA_HAT_LEN = 41,
    VOICE_MAP_ID_MO_CUA_HAT_RA = 42,
    VOICE_MAP_ID_DUNG_CUA_HAT = 43,
    VOICE_MAP_ID_DONG_CUA_HAT = 44,
    VOICE_MAP_ID_MO_CUA_LAT_VAO = 45,
    VOICE_MAP_ID_MO_CUA_LAT_SANG = 46,
    VOICE_MAP_ID_DUNG_CUA_LAT = 47,
    VOICE_MAP_ID_DONG_CUA_LAT = 48,
    VOICE_MAP_ID_MO_CUA_QUAY = 49,
    VOICE_MAP_ID_DUNG_CUA_QUAY = 50,
    VOICE_MAP_ID_DONG_CUA_QUAY = 51,
    VOICE_MAP_ID_MO_CUA_GO = 52,
    VOICE_MAP_ID_BAT_KINH_DIEN_HAI = 53,
    VOICE_MAP_ID_TAT_KINH_DIEN_HAI = 54,
    VOICE_MAP_ID_MO_CUA_SONG_SONG = 55,
    VOICE_MAP_ID_DUNG_CUA_SONG_SONG = 56,
    VOICE_MAP_ID_DONG_CUA_SONG_SONG = 57,
    VOICE_MAP_ID_MO_CUA_GAP = 58,
    VOICE_MAP_ID_DUNG_CUA_GAP = 59,
    VOICE_MAP_ID_DONG_CUA_GAP = 60,
};
/*******************************************************************************
 Exported global variables
*******************************************************************************/

/*******************************************************************************
 Exported global functions
*******************************************************************************/

void voice_main(void);
void voice_task(void);
void voice_init(void);
void voice_commandCallback(int mapId);
// void voice_ledStart();

#endif /* __VOICE_MAIN_H */

/*******************************************************************************
 End Of File
*******************************************************************************/
