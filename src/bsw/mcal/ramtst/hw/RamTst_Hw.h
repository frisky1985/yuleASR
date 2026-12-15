/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Platform             : chip-independent
 * Dependencies         : RamTst.h
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

/**
 * @file RamTst_Hw.h
 * @brief RAM Test driver backend contract.
 *
 * The generic RamTst module owns AUTOSAR validation, module state, the test
 * algorithms (March-C, checkerboard, GALPAT, walkpath) and error recording.
 * A provider owns only the raw word access to the RAM region under test and
 * decides whether that region is a legal test target on the selected chip
 * (a destructive algorithm must never reach flash or peripheral space).
 *
 * The algorithms themselves are chip-independent software; only the address
 * window validation belongs to the provider.
 */
#ifndef RAMTST_HW_H
#define RAMTST_HW_H

#include "Std_Types.h"
#include "RamTst.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    boolean SupportsMemoryAccess;
} RamTst_Hw_CapabilitiesType;

/**
 * @brief Validates the configured test region for the selected provider
 * @param ConfigPtr RamTst configuration holding StartAddress and Size
 * @return E_OK when every address of the region is readable and writable
 */
Std_ReturnType RamTst_Hw_Init(const RamTst_ConfigType* ConfigPtr);

/** Returns the static capability descriptor of the selected provider. */
const RamTst_Hw_CapabilitiesType* RamTst_Hw_GetCapabilities(void);

/**
 * @brief Reads one 32-bit word from the tested region
 * @param Address Word-aligned address inside the configured region
 * @param ValuePtr Receives the value read
 * @return E_NOT_OK when the address is outside the testable region
 */
Std_ReturnType RamTst_Hw_Read32(uint32 Address, uint32* ValuePtr);

/**
 * @brief Writes one 32-bit word to the tested region
 * @param Address Word-aligned address inside the configured region
 * @param Value Value to write
 * @return E_NOT_OK when the address is outside the testable region
 */
Std_ReturnType RamTst_Hw_Write32(uint32 Address, uint32 Value);

#ifdef __cplusplus
}
#endif

#endif /* RAMTST_HW_H */
