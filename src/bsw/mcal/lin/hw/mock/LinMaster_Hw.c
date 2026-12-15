/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : LinMaster in-memory backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "LinMaster_Hw.h"
#include "LinMaster_Hw_Mock.h"

/* Defaults are valid so a host test that never calls
 * LinMaster_Hw_MockReset() still gets a working provider (same rule as the
 * Lin/Eth/RamTst mock backends). */
static LinMaster_Hw_CapabilitiesType LinMaster_Hw_MockCapabilities =
{
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    TRUE
};

/* Simulated serial port state. */
static uint8 LinMaster_Hw_MockDataReg;
static uint8 LinMaster_Hw_MockStatusReg;
static uint8 LinMaster_Hw_MockBusState = 1U;   /* recessive after reset */
static uint16 LinMaster_Hw_MockBaudRate = 9600U;
static uint32 LinMaster_Hw_MockTimeMs;

/* Failure injection. */
static Std_ReturnType LinMaster_Hw_MockInitResult = E_OK;
static Std_ReturnType LinMaster_Hw_MockSendResult = E_OK;
static Std_ReturnType LinMaster_Hw_MockBreakResult = E_OK;

/* Call counters. */
static uint32 LinMaster_Hw_MockInitCount;
static uint32 LinMaster_Hw_MockByteCount;
static uint32 LinMaster_Hw_MockBreakCount;
static uint32 LinMaster_Hw_MockRxEnableCount;
static uint32 LinMaster_Hw_MockRxDisableCount;
static uint32 LinMaster_Hw_MockTxEnableCount;
static uint32 LinMaster_Hw_MockTxDisableCount;

static uint8 LinMaster_Hw_MockLastByte;

void LinMaster_Hw_MockReset(void)
{
    LinMaster_Hw_MockCapabilities.SupportsUartInit = TRUE;
    LinMaster_Hw_MockCapabilities.SupportsByteTransmission = TRUE;
    LinMaster_Hw_MockCapabilities.SupportsBreakGeneration = TRUE;
    LinMaster_Hw_MockCapabilities.SupportsInterruptControl = TRUE;
    LinMaster_Hw_MockCapabilities.SupportsBusStateMonitoring = TRUE;

    LinMaster_Hw_MockDataReg = 0U;
    LinMaster_Hw_MockStatusReg = 0U;
    LinMaster_Hw_MockBusState = 1U;
    LinMaster_Hw_MockBaudRate = 9600U;
    LinMaster_Hw_MockTimeMs = 0U;

    LinMaster_Hw_MockInitResult = E_OK;
    LinMaster_Hw_MockSendResult = E_OK;
    LinMaster_Hw_MockBreakResult = E_OK;

    LinMaster_Hw_MockInitCount = 0U;
    LinMaster_Hw_MockByteCount = 0U;
    LinMaster_Hw_MockBreakCount = 0U;
    LinMaster_Hw_MockRxEnableCount = 0U;
    LinMaster_Hw_MockRxDisableCount = 0U;
    LinMaster_Hw_MockTxEnableCount = 0U;
    LinMaster_Hw_MockTxDisableCount = 0U;

    LinMaster_Hw_MockLastByte = 0U;
}

const LinMaster_Hw_CapabilitiesType* LinMaster_Hw_GetCapabilities(void)
{
    return &LinMaster_Hw_MockCapabilities;
}

Std_ReturnType LinMaster_Hw_UartInit(uint16 BaudRate)
{
    LinMaster_Hw_MockInitCount++;

    if (LinMaster_Hw_MockInitResult != E_OK)
    {
        return LinMaster_Hw_MockInitResult;
    }

    LinMaster_Hw_MockBaudRate = BaudRate;
    LinMaster_Hw_MockDataReg = 0U;
    LinMaster_Hw_MockStatusReg = 0U;
    LinMaster_Hw_MockBusState = 1U;   /* idle bus is recessive */

    return E_OK;
}

Std_ReturnType LinMaster_Hw_SendByte(uint8 Byte)
{
    LinMaster_Hw_MockByteCount++;

    if (LinMaster_Hw_MockSendResult != E_OK)
    {
        return LinMaster_Hw_MockSendResult;
    }

    LinMaster_Hw_MockDataReg = Byte;
    LinMaster_Hw_MockLastByte = Byte;

    return E_OK;
}

Std_ReturnType LinMaster_Hw_SendBreak(void)
{
    LinMaster_Hw_MockBreakCount++;

    if (LinMaster_Hw_MockBreakResult != E_OK)
    {
        return LinMaster_Hw_MockBreakResult;
    }

    /* Break is a dominant pulse that ends recessive. */
    LinMaster_Hw_MockBusState = 0U;
    LinMaster_Hw_MockBusState = 1U;

    return E_OK;
}

void LinMaster_Hw_EnableRxInterrupt(void)
{
    LinMaster_Hw_MockRxEnableCount++;
    LinMaster_Hw_MockStatusReg |= 0x20U;
}

void LinMaster_Hw_DisableRxInterrupt(void)
{
    LinMaster_Hw_MockRxDisableCount++;
    LinMaster_Hw_MockStatusReg &= (uint8)~0x20U;
}

void LinMaster_Hw_EnableTxInterrupt(void)
{
    LinMaster_Hw_MockTxEnableCount++;
    LinMaster_Hw_MockStatusReg |= 0x40U;
}

void LinMaster_Hw_DisableTxInterrupt(void)
{
    LinMaster_Hw_MockTxDisableCount++;
    LinMaster_Hw_MockStatusReg &= (uint8)~0x40U;
}

uint32 LinMaster_Hw_GetCurrentTimeMs(void)
{
    /* One tick per call keeps the host state machine deterministic. */
    LinMaster_Hw_MockTimeMs++;
    return LinMaster_Hw_MockTimeMs;
}

void LinMaster_Hw_DelayMs(uint16 DelayMs)
{
    (void)DelayMs;
}

uint8 LinMaster_Hw_GetBusState(void)
{
    return LinMaster_Hw_MockBusState;
}

void LinMaster_Hw_MockSetCapabilities(boolean SupportsUartInit, boolean SupportsByteTransmission,
                                      boolean SupportsBreakGeneration,
                                      boolean SupportsInterruptControl,
                                      boolean SupportsBusStateMonitoring)
{
    LinMaster_Hw_MockCapabilities.SupportsUartInit = SupportsUartInit;
    LinMaster_Hw_MockCapabilities.SupportsByteTransmission = SupportsByteTransmission;
    LinMaster_Hw_MockCapabilities.SupportsBreakGeneration = SupportsBreakGeneration;
    LinMaster_Hw_MockCapabilities.SupportsInterruptControl = SupportsInterruptControl;
    LinMaster_Hw_MockCapabilities.SupportsBusStateMonitoring = SupportsBusStateMonitoring;
}

void LinMaster_Hw_MockSetInitResult(Std_ReturnType Result)
{
    LinMaster_Hw_MockInitResult = Result;
}

void LinMaster_Hw_MockSetSendResult(Std_ReturnType Result)
{
    LinMaster_Hw_MockSendResult = Result;
}

void LinMaster_Hw_MockSetBreakResult(Std_ReturnType Result)
{
    LinMaster_Hw_MockBreakResult = Result;
}

uint16 LinMaster_Hw_MockGetBaudRate(void)
{
    return LinMaster_Hw_MockBaudRate;
}

uint32 LinMaster_Hw_MockGetInitCount(void)
{
    return LinMaster_Hw_MockInitCount;
}

uint32 LinMaster_Hw_MockGetByteCount(void)
{
    return LinMaster_Hw_MockByteCount;
}

uint32 LinMaster_Hw_MockGetBreakCount(void)
{
    return LinMaster_Hw_MockBreakCount;
}

uint32 LinMaster_Hw_MockGetRxEnableCount(void)
{
    return LinMaster_Hw_MockRxEnableCount;
}

uint32 LinMaster_Hw_MockGetRxDisableCount(void)
{
    return LinMaster_Hw_MockRxDisableCount;
}

uint32 LinMaster_Hw_MockGetTxEnableCount(void)
{
    return LinMaster_Hw_MockTxEnableCount;
}

uint32 LinMaster_Hw_MockGetTxDisableCount(void)
{
    return LinMaster_Hw_MockTxDisableCount;
}

uint8 LinMaster_Hw_MockGetLastByte(void)
{
    return LinMaster_Hw_MockLastByte;
}
