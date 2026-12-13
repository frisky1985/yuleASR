/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Platform             : chip-independent
 * Dependencies         : Fls.h
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

/**
 * @file Fls_Hw.h
 * @brief Flash driver backend contract.
 *
 * The generic Fls module owns AUTOSAR validation, job scheduling and
 * notifications. A provider owns only the actual memory operations. Flash
 * command sequences, protection keys and timing loops must come from the
 * silicon vendor driver; they must not be reimplemented in the generic layer.
 */
#ifndef FLS_HW_H
#define FLS_HW_H

#include "Std_Types.h"
#include "Fls.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    boolean SupportsRead;
    boolean SupportsWrite;
    boolean SupportsErase;
} Fls_Hw_CapabilitiesType;

/** Initializes the vendor flash driver for the configured sector layout. */
Std_ReturnType Fls_Hw_Init(const Fls_ConfigType* ConfigPtr);

/** Returns the static capability descriptor of the selected provider. */
const Fls_Hw_CapabilitiesType* Fls_Hw_GetCapabilities(void);

/** Erases one configured sector through the vendor flash driver. */
Std_ReturnType Fls_Hw_Erase(Fls_AddressType Address, Fls_LengthType Length);

/** Programs one chunk through the vendor flash driver. */
Std_ReturnType Fls_Hw_Write(Fls_AddressType Address, const uint8* DataPtr, Fls_LengthType Length);

/** Reads one chunk from the flash address space. */
Std_ReturnType Fls_Hw_Read(Fls_AddressType Address, uint8* DataPtr, Fls_LengthType Length);

#ifdef __cplusplus
}
#endif

#endif /* FLS_HW_H */
