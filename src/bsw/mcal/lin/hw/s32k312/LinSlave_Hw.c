/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : LinSlave S32K312 backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "LinSlave_Hw.h"

/*
 * S32K312.h exposes the LPUART register block only. LIN break detection is
 * not provided by the in-tree Uart driver and no vendor LPUART-LIN driver is
 * bound, so the provider claims nothing: every capability is FALSE and
 * LinSlave_Init() fails instead of reporting an initialized node whose
 * responses would never reach the bus.
 *
 * Adding LIN support later means: bind the vendor driver, flip the
 * capabilities, implement the functions below against it - LinSlave_Hal.c and
 * the protocol stack stay untouched.
 */
static LinSlave_Hw_CapabilitiesType LinSlave_Hw_S32K312Capabilities =
{
    FALSE,
    FALSE,
    FALSE,
    FALSE,
    FALSE
};

const LinSlave_Hw_CapabilitiesType* LinSlave_Hw_GetCapabilities(void)
{
    return &LinSlave_Hw_S32K312Capabilities;
}

Std_ReturnType LinSlave_Hw_UartInit(uint32 BaudRate)
{
    (void)BaudRate;

    return E_NOT_OK;
}

Std_ReturnType LinSlave_Hw_SendByte(uint8 Data)
{
    (void)Data;

    return E_NOT_OK;
}

void LinSlave_Hw_EnableRxInterrupt(void)
{
}

void LinSlave_Hw_DisableRxInterrupt(void)
{
}

void LinSlave_Hw_EnableBreakDetection(void)
{
}

void LinSlave_Hw_DisableBreakDetection(void)
{
}

uint32 LinSlave_Hw_GetTimestampMs(void)
{
    return 0U;
}

void LinSlave_Hw_DelayUs(uint16 Microseconds)
{
    (void)Microseconds;
}
