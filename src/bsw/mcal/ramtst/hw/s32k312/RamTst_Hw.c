/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : RamTst S32K312 backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "RamTst_Hw.h"
#include "S32K312.h"

/*
 * A RAM test is destructive, so the only thing a provider has to guarantee is
 * that every write lands in RAM. On S32K3 the testable windows are the two
 * SRAM blocks documented in S32K312.h; flash and peripheral space are never
 * legal targets. Address qualification is therefore the whole chip-specific
 * part here: the March/checkerboard/GALPAT/walkpath algorithms are software
 * and live in the generic layer, and no vendor RAM-test driver is involved.
 */
typedef struct
{
    uint32 Start;
    uint32 End;
} RamTst_S32K312WindowType;

static const RamTst_S32K312WindowType RamTst_S32K312Windows[] =
{
    { S32K312_SRAM_L_BASE, S32K312_SRAM_L_BASE + S32K312_SRAM_L_SIZE },
    { S32K312_SRAM_U_BASE, S32K312_SRAM_U_BASE + S32K312_SRAM_U_SIZE }
};

#define RAMTST_S32K312_WINDOW_COUNT (sizeof(RamTst_S32K312Windows) / sizeof(RamTst_S32K312Windows[0]))

static RamTst_Hw_CapabilitiesType RamTst_S32K312Capabilities =
{
    TRUE
};

/**
 * @brief Checks that a word range lies completely inside one SRAM window
 * @param Address Word-aligned start address
 * @param SizeBytes Range length in bytes
 * @return TRUE when the range may be read and written destructively
 */
static boolean RamTst_S32K312_IsTestableRange(uint32 Address, uint32 SizeBytes)
{
    uint32 endAddress;
    uint32 index;

    if ((Address & 0x03U) != 0U)
    {
        return FALSE;
    }
    if ((SizeBytes == 0U) || ((SizeBytes & 0x03U) != 0U))
    {
        return FALSE;
    }

    endAddress = Address + SizeBytes;
    if (endAddress < Address)
    {
        return FALSE;
    }

    for (index = 0U; index < (uint32)RAMTST_S32K312_WINDOW_COUNT; index++)
    {
        if ((Address >= RamTst_S32K312Windows[index].Start) &&
            (endAddress <= RamTst_S32K312Windows[index].End))
        {
            return TRUE;
        }
    }

    return FALSE;
}

Std_ReturnType RamTst_Hw_Init(const RamTst_ConfigType* ConfigPtr)
{
    if (ConfigPtr == NULL_PTR)
    {
        return E_NOT_OK;
    }

    if (RamTst_S32K312_IsTestableRange(ConfigPtr->StartAddress, ConfigPtr->Size) == FALSE)
    {
        return E_NOT_OK;
    }

    return E_OK;
}

const RamTst_Hw_CapabilitiesType* RamTst_Hw_GetCapabilities(void)
{
    return &RamTst_S32K312Capabilities;
}

Std_ReturnType RamTst_Hw_Read32(uint32 Address, uint32* ValuePtr)
{
    if (ValuePtr == NULL_PTR)
    {
        return E_NOT_OK;
    }
    if (RamTst_S32K312_IsTestableRange(Address, 4U) == FALSE)
    {
        return E_NOT_OK;
    }

    *ValuePtr = *(volatile const uint32*)Address;
    return E_OK;
}

Std_ReturnType RamTst_Hw_Write32(uint32 Address, uint32 Value)
{
    if (RamTst_S32K312_IsTestableRange(Address, 4U) == FALSE)
    {
        return E_NOT_OK;
    }

    *(volatile uint32*)Address = Value;
    return E_OK;
}
