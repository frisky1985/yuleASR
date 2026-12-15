/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : LinSlave in-memory backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "LinSlave_Hw.h"
#include "LinSlave_Hw_Mock.h"

/* Defaults are valid so a host test that never calls LinSlave_Hw_MockReset()
 * still gets a working provider (same rule as the other mock backends). */
static LinSlave_Hw_CapabilitiesType LinSlave_Hw_MockCapabilities =
{
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    TRUE
};

/* Simulated serial port state. */
static uint32 LinSlave_Hw_MockBaudRate = 19200U;
static uint32 LinSlave_Hw_MockTimeMs;

/* Failure injection. */
static Std_ReturnType LinSlave_Hw_MockInitResult = E_OK;
static Std_ReturnType LinSlave_Hw_MockSendResult = E_OK;

/* Call counters. */
static uint32 LinSlave_Hw_MockInitCount;
static uint32 LinSlave_Hw_MockTxCount;
static uint32 LinSlave_Hw_MockRxEnableCount;
static uint32 LinSlave_Hw_MockRxDisableCount;
static uint32 LinSlave_Hw_MockBreakEnableCount;
static uint32 LinSlave_Hw_MockBreakDisableCount;
static uint32 LinSlave_Hw_MockDelayCount;

static uint8 LinSlave_Hw_MockLastByte;

void LinSlave_Hw_MockReset(void)
{
    LinSlave_Hw_MockCapabilities.SupportsUartInit = TRUE;
    LinSlave_Hw_MockCapabilities.SupportsByteTransmission = TRUE;
    LinSlave_Hw_MockCapabilities.SupportsInterruptControl = TRUE;
    LinSlave_Hw_MockCapabilities.SupportsBreakDetection = TRUE;
    LinSlave_Hw_MockCapabilities.SupportsTimebase = TRUE;

    LinSlave_Hw_MockBaudRate = 19200U;
    LinSlave_Hw_MockTimeMs = 0U;

    LinSlave_Hw_MockInitResult = E_OK;
    LinSlave_Hw_MockSendResult = E_OK;

    LinSlave_Hw_MockInitCount = 0U;
    LinSlave_Hw_MockTxCount = 0U;
    LinSlave_Hw_MockRxEnableCount = 0U;
    LinSlave_Hw_MockRxDisableCount = 0U;
    LinSlave_Hw_MockBreakEnableCount = 0U;
    LinSlave_Hw_MockBreakDisableCount = 0U;
    LinSlave_Hw_MockDelayCount = 0U;

    LinSlave_Hw_MockLastByte = 0U;
}

const LinSlave_Hw_CapabilitiesType* LinSlave_Hw_GetCapabilities(void)
{
    return &LinSlave_Hw_MockCapabilities;
}

Std_ReturnType LinSlave_Hw_UartInit(uint32 BaudRate)
{
    LinSlave_Hw_MockInitCount++;

    if (LinSlave_Hw_MockInitResult != E_OK)
    {
        return LinSlave_Hw_MockInitResult;
    }

    LinSlave_Hw_MockBaudRate = BaudRate;

    return E_OK;
}

Std_ReturnType LinSlave_Hw_SendByte(uint8 Data)
{
    LinSlave_Hw_MockTxCount++;

    if (LinSlave_Hw_MockSendResult != E_OK)
    {
        return LinSlave_Hw_MockSendResult;
    }

    LinSlave_Hw_MockLastByte = Data;

    return E_OK;
}

void LinSlave_Hw_EnableRxInterrupt(void)
{
    LinSlave_Hw_MockRxEnableCount++;
}

void LinSlave_Hw_DisableRxInterrupt(void)
{
    LinSlave_Hw_MockRxDisableCount++;
}

void LinSlave_Hw_EnableBreakDetection(void)
{
    LinSlave_Hw_MockBreakEnableCount++;
}

void LinSlave_Hw_DisableBreakDetection(void)
{
    LinSlave_Hw_MockBreakDisableCount++;
}

uint32 LinSlave_Hw_GetTimestampMs(void)
{
    /* One tick per call keeps the host protocol stack deterministic. */
    LinSlave_Hw_MockTimeMs++;
    return LinSlave_Hw_MockTimeMs;
}

void LinSlave_Hw_DelayUs(uint16 Microseconds)
{
    (void)Microseconds;
    LinSlave_Hw_MockDelayCount++;
}

void LinSlave_Hw_MockSetCapabilities(boolean SupportsUartInit, boolean SupportsByteTransmission,
                                     boolean SupportsInterruptControl,
                                     boolean SupportsBreakDetection, boolean SupportsTimebase)
{
    LinSlave_Hw_MockCapabilities.SupportsUartInit = SupportsUartInit;
    LinSlave_Hw_MockCapabilities.SupportsByteTransmission = SupportsByteTransmission;
    LinSlave_Hw_MockCapabilities.SupportsInterruptControl = SupportsInterruptControl;
    LinSlave_Hw_MockCapabilities.SupportsBreakDetection = SupportsBreakDetection;
    LinSlave_Hw_MockCapabilities.SupportsTimebase = SupportsTimebase;
}

void LinSlave_Hw_MockSetInitResult(Std_ReturnType Result)
{
    LinSlave_Hw_MockInitResult = Result;
}

void LinSlave_Hw_MockSetSendResult(Std_ReturnType Result)
{
    LinSlave_Hw_MockSendResult = Result;
}

uint32 LinSlave_Hw_MockGetBaudRate(void)
{
    return LinSlave_Hw_MockBaudRate;
}

uint32 LinSlave_Hw_MockGetInitCount(void)
{
    return LinSlave_Hw_MockInitCount;
}

uint32 LinSlave_Hw_MockGetTxCount(void)
{
    return LinSlave_Hw_MockTxCount;
}

uint32 LinSlave_Hw_MockGetRxEnableCount(void)
{
    return LinSlave_Hw_MockRxEnableCount;
}

uint32 LinSlave_Hw_MockGetRxDisableCount(void)
{
    return LinSlave_Hw_MockRxDisableCount;
}

uint32 LinSlave_Hw_MockGetBreakEnableCount(void)
{
    return LinSlave_Hw_MockBreakEnableCount;
}

uint32 LinSlave_Hw_MockGetBreakDisableCount(void)
{
    return LinSlave_Hw_MockBreakDisableCount;
}

uint32 LinSlave_Hw_MockGetDelayCount(void)
{
    return LinSlave_Hw_MockDelayCount;
}

uint8 LinSlave_Hw_MockGetLastByte(void)
{
    return LinSlave_Hw_MockLastByte;
}
