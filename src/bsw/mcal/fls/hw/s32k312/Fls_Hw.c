/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Fls S32K312 vendor-driver adaptation boundary
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "Fls_Hw.h"

/*
 * The vendored S32K312 package contains register declarations only, not the
 * NXP flash driver that owns program/erase command sequencing. Until that
 * driver and its adapter are supplied, no operation may pretend to succeed.
 */
static const Fls_Hw_CapabilitiesType Fls_S32K312Capabilities =
{
    FALSE,
    FALSE,
    FALSE
};

Std_ReturnType Fls_Hw_Init(const Fls_ConfigType* ConfigPtr)
{
    (void)ConfigPtr;
    return E_NOT_OK;
}

const Fls_Hw_CapabilitiesType* Fls_Hw_GetCapabilities(void)
{
    return &Fls_S32K312Capabilities;
}

Std_ReturnType Fls_Hw_Erase(Fls_AddressType Address, Fls_LengthType Length)
{
    (void)Address;
    (void)Length;
    return E_NOT_OK;
}

Std_ReturnType Fls_Hw_Write(Fls_AddressType Address, const uint8* DataPtr, Fls_LengthType Length)
{
    (void)Address;
    (void)DataPtr;
    (void)Length;
    return E_NOT_OK;
}

Std_ReturnType Fls_Hw_Read(Fls_AddressType Address, uint8* DataPtr, Fls_LengthType Length)
{
    (void)Address;
    (void)DataPtr;
    (void)Length;
    return E_NOT_OK;
}
