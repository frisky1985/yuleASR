/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP S32K312
* Dependencies         : Port_Hw.h, S32K312.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Port_Hw.c
 * @brief Port hardware backend for NXP S32K312 (SIUL2).
 *
 * Pin mux, pad and GPIO direction control live in SIUL2 on S32K3:
 *   - MSCR[n]  : mux select (SSS) + pad settings, one register per pin
 *   - PDDR     : per-port data direction
 *   - PSOR/PCOR: atomic per-bit output set/clear
 *
 * This file is the only place in the Port module that knows these addresses.
 */

#include "Port_Hw.h"
#include "S32K312.h"

#define PORT_HW_PIN_MASK        31U
#define PORT_HW_PIN_INDEX(port, pin)   (((uint32)(port) * 32U) + (uint32)(pin))

/**
 * @brief Decodes and validates an encoded pin identifier.
 * @param[in]  Pin     Encoded pin identifier
 * @param[out] Port    Port index
 * @param[out] PinNum  Pin index within the port
 * @return TRUE when the pin is routed on this chip
 */
static boolean Port_Hw_DecodePin(Port_PinType Pin, uint8* Port, uint8* PinNum)
{
    *Port = (uint8)(Pin >> 8);
    *PinNum = (uint8)(Pin & 0xFFU);

    if ((*PinNum > PORT_HW_PIN_MASK) || (*Port > (uint8)PORT_E))
    {
        return FALSE;
    }

    return TRUE;
}

static uint32 Port_Hw_MscrAddr(uint8 Port, uint8 PinNum)
{
    return S32K312_SIUL2_BASE + SIUL2_MSCR0_OFF +
           (PORT_HW_PIN_INDEX(Port, PinNum) * SIUL2_MSCR_SIZE);
}

static uint32 Port_Hw_GpioBase(uint8 Port)
{
    return S32K312_SIUL2_GPIO_BASE + ((uint32)Port * 0x1000U);
}

/**
 * @brief Maps an AUTOSAR pin mode to the SIUL2 source-signal-select value.
 */
static uint32 Port_Hw_ModeToSss(Port_PinModeType Mode)
{
    uint32 sss;

    switch (Mode)
    {
        case PORT_PIN_MODE_CAN:  sss = 2U; break;
        case PORT_PIN_MODE_SPI:  sss = 3U; break;
        case PORT_PIN_MODE_PWM:  sss = 4U; break;
        case PORT_PIN_MODE_ADC:  sss = 5U; break;
        case PORT_PIN_MODE_ETH:  sss = 6U; break;
        case PORT_PIN_MODE_UART:
        case PORT_PIN_MODE_GPIO:
        default:                 sss = 1U; break; /* GPIO */
    }

    return sss;
}

void Port_Hw_Init(void)
{
    /* SIUL2 is clocked by the MCU driver; nothing global to do here. */
}

boolean Port_Hw_IsPinAvailable(Port_PinType Pin)
{
    uint8 port;
    uint8 pinNum;

    return Port_Hw_DecodePin(Pin, &port, &pinNum);
}

void Port_Hw_SetPinMode(Port_PinType Pin, Port_PinModeType Mode)
{
    uint8 port;
    uint8 pinNum;
    uint32 regAddr;
    uint32 value;

    if (Port_Hw_DecodePin(Pin, &port, &pinNum) == FALSE)
    {
        return;
    }

    regAddr = Port_Hw_MscrAddr(port, pinNum);
    value = REG_READ32(regAddr);
    value &= ~SIUL2_MSCR_SSS_MASK;
    value |= (Port_Hw_ModeToSss(Mode) << SIUL2_MSCR_SSS_SHIFT) & SIUL2_MSCR_SSS_MASK;
    REG_WRITE32(regAddr, value);
}

void Port_Hw_ConfigurePinPad(Port_PinType Pin, const Port_PinConfigType* Config)
{
    uint8 port;
    uint8 pinNum;
    uint32 regAddr;
    uint32 value;

    if ((Config == NULL_PTR) || (Port_Hw_DecodePin(Pin, &port, &pinNum) == FALSE))
    {
        return;
    }

    regAddr = Port_Hw_MscrAddr(port, pinNum);
    value = REG_READ32(regAddr);

    value &= ~(SIUL2_MSCR_PU | SIUL2_MSCR_PD | SIUL2_MSCR_PKE |
               SIUL2_MSCR_OBE | SIUL2_MSCR_IBE | SIUL2_MSCR_ODE);

    if (Config->PullUpEnable != FALSE)
    {
        value |= SIUL2_MSCR_PU;
    }
    else if (Config->PullDownEnable != FALSE)
    {
        value |= SIUL2_MSCR_PD;
    }
    else
    {
        value |= SIUL2_MSCR_PKE;
    }

    value |= (Config->Direction == PORT_PIN_OUT) ? SIUL2_MSCR_OBE : SIUL2_MSCR_IBE;

    REG_WRITE32(regAddr, value);
}

void Port_Hw_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction)
{
    uint8 port;
    uint8 pinNum;
    uint32 gpioBase;
    uint32 pddr;

    if (Port_Hw_DecodePin(Pin, &port, &pinNum) == FALSE)
    {
        return;
    }

    gpioBase = Port_Hw_GpioBase(port);
    pddr = REG_READ32(gpioBase + SIUL2_GPIO_PDDR_OFF);

    if (Direction == PORT_PIN_OUT)
    {
        pddr |= (1UL << pinNum);
    }
    else
    {
        pddr &= (uint32)(~(1UL << pinNum));
    }

    REG_WRITE32(gpioBase + SIUL2_GPIO_PDDR_OFF, pddr);
}

void Port_Hw_WritePin(Port_PinType Pin, Port_PinLevelType Level)
{
    uint8 port;
    uint8 pinNum;
    uint32 gpioBase;

    if (Port_Hw_DecodePin(Pin, &port, &pinNum) == FALSE)
    {
        return;
    }

    gpioBase = Port_Hw_GpioBase(port);

    if (Level == PORT_PIN_LEVEL_HIGH)
    {
        REG_WRITE32(gpioBase + SIUL2_GPIO_PSOR_OFF, (1UL << pinNum));
    }
    else
    {
        REG_WRITE32(gpioBase + SIUL2_GPIO_PCOR_OFF, (1UL << pinNum));
    }
}
