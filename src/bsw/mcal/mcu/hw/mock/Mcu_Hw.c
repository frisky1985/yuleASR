/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Mcu in-memory backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "Mcu_Hw.h"
#include "Mcu_Hw_Mock.h"

static Std_ReturnType Mcu_MockInitResult;
static Std_ReturnType Mcu_MockClockResult;
static Std_ReturnType Mcu_MockDistributeResult;
static Mcu_PllStatusType Mcu_MockPllStatus;
static Std_ReturnType Mcu_MockModeResult;
static Mcu_ResetType Mcu_MockResetReason;
static Mcu_RawResetType Mcu_MockResetRawValue;
static Std_ReturnType Mcu_MockResetResult;
static Std_ReturnType Mcu_MockRamInitResult;

static uint32 Mcu_MockInitCount;
static uint32 Mcu_MockClockCount;
static uint32 Mcu_MockDistributeCount;
static uint32 Mcu_MockModeCount;
static uint32 Mcu_MockResetCount;
static uint32 Mcu_MockRamInitCount;

static uint32 Mcu_MockLastArmDiv;
static Mcu_ModeType Mcu_MockLastMode;
static uint32 Mcu_MockLastRamBaseAddr;
static uint32 Mcu_MockLastRamSize;

static Mcu_Hw_CapabilitiesType Mcu_MockCapabilities =
{
    TRUE,
    TRUE,
    TRUE
};

void Mcu_Hw_MockReset(void)
{
    Mcu_MockCapabilities.SupportsClockConfig = TRUE;
    Mcu_MockCapabilities.SupportsModeControl = TRUE;
    Mcu_MockCapabilities.SupportsRamInit = TRUE;

    Mcu_MockInitResult = E_OK;
    Mcu_MockClockResult = E_OK;
    Mcu_MockDistributeResult = E_OK;
    Mcu_MockPllStatus = MCU_PLL_STATUS_LOCKED;
    Mcu_MockModeResult = E_OK;
    Mcu_MockResetReason = MCU_RST_UNDEFINED;
    Mcu_MockResetRawValue = 0U;
    Mcu_MockResetResult = E_OK;
    Mcu_MockRamInitResult = E_OK;

    Mcu_MockInitCount = 0U;
    Mcu_MockClockCount = 0U;
    Mcu_MockDistributeCount = 0U;
    Mcu_MockModeCount = 0U;
    Mcu_MockResetCount = 0U;
    Mcu_MockRamInitCount = 0U;

    Mcu_MockLastArmDiv = 0U;
    Mcu_MockLastMode = 0U;
    Mcu_MockLastRamBaseAddr = 0U;
    Mcu_MockLastRamSize = 0U;
}

Std_ReturnType Mcu_Hw_Init(const Mcu_ConfigType* ConfigPtr)
{
    (void)ConfigPtr;
    Mcu_MockInitCount++;
    return Mcu_MockInitResult;
}

const Mcu_Hw_CapabilitiesType* Mcu_Hw_GetCapabilities(void)
{
    return &Mcu_MockCapabilities;
}

Std_ReturnType Mcu_Hw_InitClock(const Mcu_ClockConfigType* ClockConfigPtr)
{
    Mcu_MockClockCount++;
    if (ClockConfigPtr != NULL_PTR)
    {
        Mcu_MockLastArmDiv = ClockConfigPtr->ArmDiv;
    }
    return Mcu_MockClockResult;
}

Std_ReturnType Mcu_Hw_DistributePllClock(void)
{
    Mcu_MockDistributeCount++;
    return Mcu_MockDistributeResult;
}

Mcu_PllStatusType Mcu_Hw_GetPllStatus(void)
{
    return Mcu_MockPllStatus;
}

Std_ReturnType Mcu_Hw_SetMode(Mcu_ModeType Mode)
{
    Mcu_MockModeCount++;
    Mcu_MockLastMode = Mode;
    return Mcu_MockModeResult;
}

Mcu_ResetType Mcu_Hw_GetResetReason(void)
{
    return Mcu_MockResetReason;
}

Mcu_RawResetType Mcu_Hw_GetResetRawValue(void)
{
    return Mcu_MockResetRawValue;
}

Std_ReturnType Mcu_Hw_PerformReset(void)
{
    Mcu_MockResetCount++;
    return Mcu_MockResetResult;
}

Std_ReturnType Mcu_Hw_InitRamSection(const Mcu_RamSectionType* RamSectionPtr)
{
    Mcu_MockRamInitCount++;
    if (RamSectionPtr != NULL_PTR)
    {
        Mcu_MockLastRamBaseAddr = RamSectionPtr->RamBaseAddr;
        Mcu_MockLastRamSize = RamSectionPtr->RamSize;
    }
    return Mcu_MockRamInitResult;
}

void Mcu_Hw_MockSetCapabilities(boolean SupportsClock, boolean SupportsMode, boolean SupportsRam)
{
    Mcu_MockCapabilities.SupportsClockConfig = SupportsClock;
    Mcu_MockCapabilities.SupportsModeControl = SupportsMode;
    Mcu_MockCapabilities.SupportsRamInit = SupportsRam;
}

void Mcu_Hw_MockSetInitResult(Std_ReturnType Result)
{
    Mcu_MockInitResult = Result;
}

void Mcu_Hw_MockSetClockResult(Std_ReturnType Result)
{
    Mcu_MockClockResult = Result;
}

void Mcu_Hw_MockSetDistributeResult(Std_ReturnType Result)
{
    Mcu_MockDistributeResult = Result;
}

void Mcu_Hw_MockSetPllStatus(Mcu_PllStatusType Status)
{
    Mcu_MockPllStatus = Status;
}

void Mcu_Hw_MockSetModeResult(Std_ReturnType Result)
{
    Mcu_MockModeResult = Result;
}

void Mcu_Hw_MockSetResetReason(Mcu_ResetType Reason)
{
    Mcu_MockResetReason = Reason;
}

void Mcu_Hw_MockSetResetRawValue(Mcu_RawResetType RawValue)
{
    Mcu_MockResetRawValue = RawValue;
}

void Mcu_Hw_MockSetResetResult(Std_ReturnType Result)
{
    Mcu_MockResetResult = Result;
}

void Mcu_Hw_MockSetRamInitResult(Std_ReturnType Result)
{
    Mcu_MockRamInitResult = Result;
}

uint32 Mcu_Hw_MockGetInitCount(void)
{
    return Mcu_MockInitCount;
}

uint32 Mcu_Hw_MockGetClockCount(void)
{
    return Mcu_MockClockCount;
}

uint32 Mcu_Hw_MockGetDistributeCount(void)
{
    return Mcu_MockDistributeCount;
}

uint32 Mcu_Hw_MockGetModeCount(void)
{
    return Mcu_MockModeCount;
}

uint32 Mcu_Hw_MockGetResetCount(void)
{
    return Mcu_MockResetCount;
}

uint32 Mcu_Hw_MockGetRamInitCount(void)
{
    return Mcu_MockRamInitCount;
}

uint32 Mcu_Hw_MockGetLastArmDiv(void)
{
    return Mcu_MockLastArmDiv;
}

Mcu_ModeType Mcu_Hw_MockGetLastMode(void)
{
    return Mcu_MockLastMode;
}

uint32 Mcu_Hw_MockGetLastRamBaseAddr(void)
{
    return Mcu_MockLastRamBaseAddr;
}

uint32 Mcu_Hw_MockGetLastRamSize(void)
{
    return Mcu_MockLastRamSize;
}
