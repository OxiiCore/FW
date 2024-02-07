/**
 ******************************************************************************
 * @file    espUart.c
 * @author  Sharitek Co.,LTD.
 * @date    January 1, 2023
 ******************************************************************************/
/*******************************************************************************
 * Include
 ******************************************************************************/
#include "espUart.h"
#include "control.h"
#include "stdlib.h"
#include "string.h"
#include "stdio.h"
#include "button.h"
#include "userGpio.h"
#include "eusci_a_uart.h"
#include "hlw8012.h"
#include "config.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
/*Hardware design by MKP*/
#define HARD_VER_NUM "2"
#define VERSION_SOFTWARE "6"
#define MODEL_NUM "2"       //MODEL_MSP_1_NUT

/*******************************************************************************
 * Extern Variables
 ******************************************************************************/
extern bool needUpdateEnergy;
extern bool _enable_threshold;
extern uint8_t mode_switch;
extern volatile uint32_t _threshold_detect;

/*******************************************************************************
 * Variables
 ******************************************************************************/
bool call_switch = false;
char bufTrim[MAX_NUM_DATA];
volatile static uint8_t rx_char;
uint8_t wifiState = WIFI_STATE_TO_MCU_DISCONNECT;
buffer_t g_espUart;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void uart_handle_Version(char* data_in, char* data_out);
void uart_handle_ControlProperty(char* data_in, char* data_out);
void uart_handle_GetIo(char* data_in, char* data_out);
void uart_handle_wifiState(char* data_in, char* data_out);
void uart_handle_handleBslPassword(char* data_in, char* data_out);

/*******************************************************************************
 * Code
 ******************************************************************************/
void espUart_transmitData(uint8_t* data, uint16_t len)
{
    uint16_t i= 0;
    for(i = 0; i< len; i++)
    {
        EUSCI_A_UART_transmitData(EUSCI_A0_BASE, data[i]);
        // while(!EUSCI_A_UART_getInterruptStatus(EUSCI_A0_BASE, EUSCI_A_UART_TRANSMIT_INTERRUPT_FLAG); //trong ham transmit da check roi
    }
}

void espUart_sendMeassage(char* str)
{
    espUart_transmitData((uint8_t*)str, strlen(str));
}

void uart_handle_Version(char* data_in, char* data_out)
{
    char buf[50] = "[MCU2_INFO,HW-"HARD_VER_NUM",FW-"VERSION_SOFTWARE",MD-"MODEL_NUM"]";     //chuyen define thanh chuoi
    espUart_sendMeassage(buf);
}

void uart_handle_ControlProperty(char* data_in, char* data_out)
{
    char* property = NULL;
    char* data = NULL;
    char* ptok = strtok(data_in,",");
    if(ptok == NULL)
    {
        return;
    }
    property = ptok;
    ptok = strtok(NULL, ",");
    if(ptok == NULL)
    {
        return;
    }
    data = ptok;

    if(strcmp(property, PRO_CALL_SWITCH) == 0)
    {
        call_switch = true;
        espUart_sendLocateSwitch(1, 1);
        control_callSwitchFromEsp();
    }
    else if(strcmp(property, PRO_SWITCH) == 0)
    {
        char *id = NULL;
        char* state = NULL;
        ptok = strtok(data,":");
        if(ptok == NULL) return;
        id = ptok;
        ptok = strtok(NULL, ":");
        if(ptok == NULL) return;
        state = ptok;
        uint8_t id_int = (uint8_t)atoi(id);
        uint8_t state_int = (uint8_t)atoi(state);
        control_espSetSwitchState(id_int, state_int);
    }
    else if(strcmp(property, PRO_LOCK_TOUCH) == 0)
    {
        btn_setLockTouch((bool)atoi(data));
    }
    else if(strcmp(property, PRO_SET_THRESHOLD) == 0)
    {
        char *state = NULL;
        char* threshold = NULL;
        ptok = strtok(data,":");
        if(ptok == NULL) return;
        state = ptok;
        ptok = strtok(NULL, ":");
        if(ptok == NULL) return;
        threshold = ptok;
        bool state_temp = (bool)atoi(state);
        uint32_t threshold_temp = (uint32_t)atoi(threshold);
        Flash_setStateThreshold(state_temp);
        Flash_setThreshold(threshold_temp);
        espUart_sendInfoThreshold(_enable_threshold, _threshold_detect);
    }
    else if(strcmp(property, PRO_ENERGY_CONFIRM) == 0)
    {
        hlw8012_resetEnergy();
    }
    // else if(strcmp(property, PRO_ERR_BLINK) == 0)
    // {
    //     char *state = NULL;
    //     char *blueOn = NULL;
    //     ptok = strtok(data,":");
    //     if(ptok == NULL) return;
    //     state = ptok;
    //     ptok = strtok(NULL, ":");
    //     if(ptok == NULL) return;
    //     blueOn = ptok;
    //     uint8_t state_int = (uint8_t)atoi(state);
    //     uint8_t blueOn_int = (uint8_t)atoi(blueOn);
    //     control_setErrorBlink((bool)state_int,(bool)blueOn_int);
    // }
    else if(strcmp(property, PRO_GET_ENERGY) == 0)
    {
        needUpdateEnergy = true;
    }
    else if(strcmp(property, PRO_STATE_MODE) == 0)
    {
        Flash_setStateMode(atoi(data));
        espUart_sendStateMode(mode_switch);
    }
}

void uart_handle_GetIo(char* data_in, char* data_out)
{
    espUart_sendStateMode(mode_switch);
    btn_setUpLockTouch();
    control_setNeedUpAllSwitch();
    espUart_sendInfoThreshold(_enable_threshold, _threshold_detect);
}

//[WIFI_STATE,%d]
void uart_handle_wifiState(char* data_in, char* data_out)
{
    wifiState = atoi(data_in);
}

uint8_t tools_decodeCheckSum(uint8_t high, uint8_t low)
{
    if (high > 0x40)
        high = high - 0x37;
    else
        high = high - 0x30;
    if (low > 0x40)
        low = low - 0x37;
    else
        low = low - 0x30;
    return ((high << 4) + low); // ket qua tra ve khac voi return (high <<4+low)
}

void tools_encodeCheckSum(uint8_t checksum, char *high, char *low)
{

    *high = (checksum & 0xF0) >> 4;
    *low = checksum & 0x0F;
    if ( *high < 0x0A)
        *high = *high + 0x30;
    else
        *high = *high + 0x37;
    if ( *low < 0x0A)
        *low = *low + 0x30;
    else
        *low = *low + 0x37;

}

void uart_handle_handleBslPassword(char* data_in, char* data_out)
{
    char buf[80] = ""; uint16_t len = 0;uint8_t i;
    uint8_t bslPw[32];
    memcpy(bslPw,(uint8_t*)0xFFE0,32);
    strcpy((char*)buf, "[BSL_PW,");
    len = strlen((char*)buf);

    for(i = 0; i < 32; i++)
    {
        uint8_t byte_H, byte_L;
        tools_encodeCheckSum(bslPw[i], (char*)&byte_H, (char*)&byte_L);
        buf[len++] = byte_H;
        buf[len++] = byte_L;
    }
    buf[len++] = ']';
    buf[len++] = '\0';
    espUart_sendMeassage((char*)buf);
}

void espUart_ProcessFrame(uint8_t* data_in, uint16_t length)
{
    data_in[length - 1] = '\0';
    char* ptrCmd = strtok(((char*)data_in+1),",");
    if(ptrCmd == NULL)
    {
        return;
    }
    char* ptrData = ptrCmd + strlen(ptrCmd) + 1;
    if(ptrData == NULL)
    {
        return;
    }

    if(strcmp((const char*)ptrCmd, PRO_MCU_INFO) ==0)
    {
        uart_handle_Version(ptrData, NULL);
    }
    else if(strcmp((const char*)ptrCmd, PRO_CONTROL_PROPERTIES) ==0)
    {
        uart_handle_ControlProperty(ptrData, NULL);
    }
    else if(strcmp((const char*)ptrCmd, PRO_GET_IO) ==0)
    {
        uart_handle_GetIo(ptrData, NULL);
    }
    else if(strcmp((const char*)ptrCmd, PRO_WIFI_STATE) ==0)
    {
        uart_handle_wifiState(ptrData, NULL);
    }
    else if(strcmp((const char*)ptrCmd, PRO_BSL_PASSWORD) ==0)
    {
        uart_handle_handleBslPassword(ptrData, NULL);
    }
}

void espUart_sendResetToEsp()
{
    espUart_sendMeassage("["PRO_MCU_RESET",0]");
}
void espUart_sendWifiConfigToEsp()
{
    espUart_sendMeassage("["PRO_WIFI_CONFIG",1]");
}

void espUart_sendSwitchState(uint8_t id, uint8_t state)
{
    char buf[100] = "[UP,"PRO_SWITCH",";
    int len = strlen(buf);
    buf[len++] = id+0x30;
    buf[len++] = ':';
    buf[len++] = state+0x30;
    buf[len++] = ']';
    buf[len] = '\0';
    espUart_sendMeassage(buf);
}

void espUart_sendLocateSwitch(uint8_t id, uint8_t state)
{
    char buf[100] = "[UP,"PRO_CALL_SWITCH",";
    int len = strlen(buf);
    buf[len++] = id+0x30;
    buf[len++] = ':';
    buf[len++] = state+0x30;
    buf[len++] = ']';
    buf[len] = '\0';
    espUart_sendMeassage(buf);
}

void espUart_sendButtonTouch(uint8_t id, uint8_t state)
{
    char buf[100] = "[UP,"PRO_BUTTON_TOUCH",";
    int len = strlen(buf);
    buf[len++] = id+0x30;
    buf[len++] = ':';
    buf[len++] = state+0x30;
    buf[len++] = ']';
    buf[len] = '\0';
    espUart_sendMeassage(buf);
}

void espUart_sendLockTouch(uint8_t state)
{
    char buf[100] = "[UP,"PRO_LOCK_TOUCH",";
    int len = strlen(buf);
    buf[len++] = state+0x30;
    buf[len++] = ']';
    buf[len] = '\0';
    espUart_sendMeassage(buf);
}

void espUart_sendStateMode(uint8_t state)
{
    char buf[100] = "[UP,"PRO_STATE_MODE",";
    int len = strlen(buf);
    buf[len++] = state+0x30;
    buf[len++] = ']';
    buf[len] = '\0';
    espUart_sendMeassage(buf);
}

void my_u32itoa(uint32_t u32, char* buf)
{
    uint8_t i = 0;
    char buf1[10];
    if(u32 == 0)
    {
        buf[0] = '0'; buf[1] = '\0';
        return;
    }
    while(u32)
    {
        buf1[i++] = 0x30 + (u32%10);
        u32 /=10;
    }
    buf1[i] = '\0';
    uint8_t k;
    for(k = 0; k < i; k++)
    {
        buf[k] = buf1[i - k - 1];
    }
    buf[i] = '\0';
}

void espUart_sendInfoThreshold(uint8_t state, uint32_t info_threshold)
{
    char buf[100] = "[UP,"PRO_INFO_THRESHOLD",";
    int len = strlen(buf);
    buf[len++] = state+0x30;
    buf[len++] = ':';
    char bufU32[10];
    my_u32itoa(info_threshold,bufU32);
    strcat(buf, bufU32);
    strcat(buf, "]");
    espUart_sendMeassage(buf);
}

void espUart_sendEnergyRaw(uint32_t pulse_cnt)
{
    char buf[100] = "[UP,"PRO_ENERGY",";
    char bufU32[10];
    my_u32itoa(pulse_cnt,bufU32);
    strcat(buf, bufU32);
    strcat(buf, "]");
    espUart_sendMeassage(buf);
}

uint16_t espUart_trimFrame(char* bufOrigin, char* bufTem)
{
    uint16_t idxStart = 0, idxEnd = 0;
    bool hasStart = false;
    uint16_t i = 0;
    for(i = 0; i < strlen(bufOrigin); i++)
    {
        if(bufOrigin[i] == '[')
        {
            idxStart = i;
            hasStart = true;
        }
        if(hasStart && bufOrigin[i] == ']')
        {
            idxEnd = i;
            break;
        }
    }
    if(idxEnd != 0)
    {
        memcpy(bufTem, bufOrigin, (idxEnd - idxStart + 1));
        bufTem[idxEnd - idxStart + 1] = '\0';
    }
    return idxEnd;
}

void espUart_Task(void)
{
    if(g_espUart.State > 0)
    {
        if(--g_espUart.State == 0)
        {
            g_espUart.Data[g_espUart.Index] = '\0';
            uint16_t offset = 0;
            uint16_t idxEnd = espUart_trimFrame((char*)&(g_espUart.Data[0]) + offset, bufTrim);
            while(idxEnd)
            {
                espUart_ProcessFrame((uint8_t*)bufTrim, (uint16_t)strlen(bufTrim));
                offset += (idxEnd + 1);
                if(offset == g_espUart.Index)
                {
                    break;
                }
                idxEnd = espUart_trimFrame((char*)&(g_espUart.Data[0]) + offset, bufTrim);
            }
            g_espUart.Index = 0;
        }
    }
}

void espUart_Init(void)
{
    //Configure UART pins
    // GPIO_setAsPeripheralModuleFunctionOutputPin(
    //     GPIO_PORT_UCA0TXD,
    //     GPIO_PIN_UCA0TXD,
    //     GPIO_FUNCTION_UCA0TXD
    // );
    // GPIO_setAsPeripheralModuleFunctionInputPin(
    //     GPIO_PORT_UCA0RXD,
    //     GPIO_PIN_UCA0RXD,
    //     GPIO_FUNCTION_UCA0RXD
    // );

    //Configure UART pins
    P2SEL0 |= BIT0;
    P2SEL1 &= ~BIT0;

    P2SEL0 |= BIT1;
    P2SEL1 &= ~BIT1;

    //Configure UART
    //SMCLK = 16MHz, Baudrate = 115200
    //UCBRx = 8, UCBRFx = 0, UCBRSx = 0xD6, UCOS16 = 0      //xem manual "setting a baurate" de config dung theo bclk va baudrate
    EUSCI_A_UART_initParam param = {0};
    param.selectClockSource = EUSCI_A_UART_CLOCKSOURCE_SMCLK;
    param.clockPrescalar = 8;
    param.firstModReg = 10;
    param.secondModReg = 0xF7;
    param.parity = EUSCI_A_UART_NO_PARITY;
    param.msborLsbFirst = EUSCI_A_UART_LSB_FIRST;
    param.numberofStopBits = EUSCI_A_UART_ONE_STOP_BIT;
    param.uartMode = EUSCI_A_UART_MODE;
    param.overSampling = EUSCI_A_UART_OVERSAMPLING_BAUDRATE_GENERATION;

    if (STATUS_FAIL == EUSCI_A_UART_init(EUSCI_A0_BASE, &param)) 
    {
        return;
    }

    EUSCI_A_UART_enable(EUSCI_A0_BASE);

    EUSCI_A_UART_clearInterrupt(EUSCI_A0_BASE, EUSCI_A_UART_RECEIVE_INTERRUPT);

    // Enable USCI_A0 RX interrupt
    EUSCI_A_UART_enableInterrupt(EUSCI_A0_BASE, EUSCI_A_UART_RECEIVE_INTERRUPT);
}

#ifndef DEBUG_TOUCH
//******************************************************************************
//
//This is the USCI_A0 interrupt vector service routine.
//
//******************************************************************************
#if defined(__TI_COMPILER_VERSION__) || defined(__IAR_SYSTEMS_ICC__)
#pragma vector=USCI_A0_VECTOR
__interrupt
#elif defined(__GNUC__)
__attribute__((interrupt(USCI_A0_VECTOR)))
#endif

void EUSCI_A0_ISR(void)
{
    switch(__even_in_range(UCA0IV,USCI_UART_UCTXCPTIFG))
    {
        case USCI_NONE: break;
        case USCI_UART_UCRXIFG:
            rx_char =  UCA0RXBUF;//EUSCI_A_UART_receiveData(EUSCI_A0_BASE);
            if(g_espUart.Index < MAX_NUM_DATA)
            {
               g_espUart.Data[g_espUart.Index++] = rx_char;
            }
            g_espUart.State = 3;
            break;
        case USCI_UART_UCTXIFG: break;
        case USCI_UART_UCSTTIFG: break;
        case USCI_UART_UCTXCPTIFG: break;
    }
}

#endif

/***********************************************/
