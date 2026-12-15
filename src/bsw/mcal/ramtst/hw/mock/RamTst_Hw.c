/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : RamTst in-memory backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "RamTst_Hw.h"
#include "RamTst_Hw_Mock.h"

#define RAMTST_MOCK_WORDS           (64U)
#define RAMTST_MOCK_DEFAULT_BASE    (0x20000000U)

static uint32 RamTst_MockStore[RAMTST_MOCK_WORDS];
static uint32 RamTst_MockBase;
static uint32 RamTst_MockWords;
static Std_ReturnType RamTst_MockInitResult;
static boolean RamTst_MockReadFailure;
static boolean RamTst_MockWriteFailure;
static uint32 RamTst_MockReadCount;
static uint32 RamTst_MockWriteCount;

static RamTst_Hw_CapabilitiesType RamTst_MockCapabilities =
{
    TRUE
};

/**
 * @brief Translates a simulated address into a store index
 * @param Address Address to resolve
 * @param IndexPtr Receives the store index
 * @return FALSE when the address is unaligned or outside the simulated store
 */
static boolean RamTst_MockResolve(uint32 Address, uint32* IndexPtr)
{
    uint32 offset;

    if ((Address & 0x03U) != 0U)
    {
        return FALSE;
    }
    if (Address < RamTst_MockBase)
    {
        return FALSE;
    }

    offset = (Address - RamTst_MockBase) / 4U;
    if (offset >= RamTst_MockWords)
    {
        return FALSE;
    }

    *IndexPtr = offset;
    return TRUE;
}

void RamTst_Hw_MockReset(void)
{
    uint32 index;

    RamTst_MockCapabilities.SupportsMemoryAccess = TRUE;
    RamTst_MockInitResult = E_OK;
    RamTst_MockReadFailure = FALSE;
    RamTst_MockWriteFailure = FALSE;
    RamTst_MockReadCount = 0U;
    RamTst_MockWriteCount = 0U;

    RamTst_MockBase = RAMTST_MOCK_DEFAULT_BASE;
    RamTst_MockWords = RAMTST_MOCK_WORDS;

    for (index = 0U; index < RAMTST_MOCK_WORDS; index++)
    {
        RamTst_MockStore[index] = 0U;
    }
}

Std_ReturnType RamTst_Hw_Init(const RamTst_ConfigType* ConfigPtr)
{
    uint32 endAddress;
    uint32 regionEnd;

    if (ConfigPtr == NULL_PTR)
    {
        return E_NOT_OK;
    }
    if (RamTst_MockInitResult != E_OK)
    {
        return RamTst_MockInitResult;
    }
    if ((ConfigPtr->Size == 0U) || ((ConfigPtr->Size & 0x03U) != 0U))
    {
        return E_NOT_OK;
    }
    if ((ConfigPtr->StartAddress & 0x03U) != 0U)
    {
        return E_NOT_OK;
    }

    regionEnd = RamTst_MockBase + (RamTst_MockWords * 4U);
    endAddress = ConfigPtr->StartAddress + ConfigPtr->Size;
    if ((ConfigPtr->StartAddress < RamTst_MockBase) || (endAddress < ConfigPtr->StartAddress))
    {
        return E_NOT_OK;
    }
    if (endAddress > regionEnd)
    {
        return E_NOT_OK;
    }

    return E_OK;
}

const RamTst_Hw_CapabilitiesType* RamTst_Hw_GetCapabilities(void)
{
    return &RamTst_MockCapabilities;
}

Std_ReturnType RamTst_Hw_Read32(uint32 Address, uint32* ValuePtr)
{
    uint32 index;

    if (ValuePtr == NULL_PTR)
    {
        return E_NOT_OK;
    }
    if (RamTst_MockResolve(Address, &index) == FALSE)
    {
        return E_NOT_OK;
    }

    RamTst_MockReadCount++;
    if (RamTst_MockReadFailure == TRUE)
    {
        return E_NOT_OK;
    }

    *ValuePtr = RamTst_MockStore[index];
    return E_OK;
}

Std_ReturnType RamTst_Hw_Write32(uint32 Address, uint32 Value)
{
    uint32 index;

    if (RamTst_MockResolve(Address, &index) == FALSE)
    {
        return E_NOT_OK;
    }

    RamTst_MockWriteCount++;
    if (RamTst_MockWriteFailure == TRUE)
    {
        return E_NOT_OK;
    }

    RamTst_MockStore[index] = Value;
    return E_OK;
}

void RamTst_Hw_MockSetCapabilities(boolean SupportsMemoryAccess)
{
    RamTst_MockCapabilities.SupportsMemoryAccess = SupportsMemoryAccess;
}

void RamTst_Hw_MockSetInitResult(Std_ReturnType Result)
{
    RamTst_MockInitResult = Result;
}

void RamTst_Hw_MockSetRegion(uint32 BaseAddress, uint32 SizeWords)
{
    RamTst_MockBase = BaseAddress;
    RamTst_MockWords = (SizeWords > RAMTST_MOCK_WORDS) ? RAMTST_MOCK_WORDS : SizeWords;
}

void RamTst_Hw_MockSetReadFailure(boolean Enabled)
{
    RamTst_MockReadFailure = Enabled;
}

void RamTst_Hw_MockSetWriteFailure(boolean Enabled)
{
    RamTst_MockWriteFailure = Enabled;
}

void RamTst_Hw_MockWriteDirect(uint32 Address, uint32 Value)
{
    uint32 index;

    if (RamTst_MockResolve(Address, &index) == TRUE)
    {
        RamTst_MockStore[index] = Value;
    }
}

uint32 RamTst_Hw_MockReadDirect(uint32 Address)
{
    uint32 index;

    if (RamTst_MockResolve(Address, &index) == FALSE)
    {
        return 0U;
    }
    return RamTst_MockStore[index];
}

uint32 RamTst_Hw_MockGetReadCount(void)
{
    return RamTst_MockReadCount;
}

uint32 RamTst_Hw_MockGetWriteCount(void)
{
    return RamTst_MockWriteCount;
}
