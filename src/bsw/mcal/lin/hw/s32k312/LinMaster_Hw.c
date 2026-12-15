/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : LinMaster S32K312 backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "LinMaster_Hw.h"

/*
 * S32K312.h exposes the LPUART register block only. The in-tree Uart driver
 * does not provide LIN break generation, bus-level monitoring or the
 * millisecond time base the LinMaster state machine needs, and no vendor
 * LPUART-LIN driver is bound. The provider therefore claims nothing: every
 * capability is FALSE so LinMaster_Init() fails instead of reporting an
 * initialized master on a port that can never emit a header.
 *
 * Adding LIN support later means: bind the vendor driver, flip the
 * capabilities, implement the functions below against it - LinMaster_Hal.c
 * and the stack stay untouched.
 */
static LinMaster_Hw_CapabilitiesType LinMaster_Hw_S32K312Capabilities =
{
    FALSE,
    FALSE,
    FALSE,
    FALSE,
    FALSE
};

const LinMaster_Hw_CapabilitiesType* LinMaster_Hw_GetCapabilities(void)
{
    return &LinMaster_Hw_S32K312Capabilities;
}

Std_ReturnType LinMaster_Hw_UartInit(uint16 BaudRate)
{
    (void)BaudRate;

    return E_NOT_OK;
}

Std_ReturnType LinMaster_Hw_SendByte(uint8 Byte)
{
    (void)Byte;

    return E_NOT_OK;
}

Std_ReturnType LinMaster_Hw_SendBreak(void)
{
    return E_NOT_OK;
}

void LinMaster_Hw_EnableRxInterrupt(void)
{
}

void LinMaster_Hw_DisableRxInterrupt(void)
{
}

void LinMaster_Hw_EnableTxInterrupt(void)
{
}

void LinMaster_Hw_DisableTxInterrupt(void)
{
}

uint32 LinMaster_Hw_GetCurrentTimeMs(void)
{
    return 0U;
}

void LinMaster_Hw_DelayMs(uint16 DelayMs)
{
    (void)DelayMs;
}

uint8 LinMaster_Hw_GetBusState(void)
{
    /* Unknown: no bus-level input is routed to this backend. */
    return 0xFFU;
}
