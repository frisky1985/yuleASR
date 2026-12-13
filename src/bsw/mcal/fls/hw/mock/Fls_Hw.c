/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Fls in-memory backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "Fls_Hw.h"
#include "Fls_Hw_Mock.h"
#include <string.h>

static uint8 Fls_MockImage[FLS_TOTAL_SIZE];
static boolean Fls_MockInitialized;
static Std_ReturnType Fls_MockInitResult;
static Std_ReturnType Fls_MockEraseResult;
static Std_ReturnType Fls_MockWriteResult;
static Std_ReturnType Fls_MockReadResult;
static uint32 Fls_MockInitCount;
static uint32 Fls_MockEraseCount;
static uint32 Fls_MockWriteCount;
static uint32 Fls_MockReadCount;
static Fls_AddressType Fls_MockLastEraseAddress;
static Fls_LengthType Fls_MockLastEraseLength;
static Fls_AddressType Fls_MockLastWriteAddress;
static Fls_LengthType Fls_MockLastWriteLength;

static const Fls_Hw_CapabilitiesType Fls_MockCapabilities =
{
    TRUE,
    TRUE,
    TRUE
};

static boolean Fls_MockRangeIsValid(Fls_AddressType Address, Fls_LengthType Length)
{
    uint32 offset;

    if ((Fls_MockInitialized == FALSE) || (Address < FLS_BASE_ADDRESS))
    {
        return FALSE;
    }

    offset = Address - FLS_BASE_ADDRESS;
    return (boolean)((offset <= FLS_TOTAL_SIZE) && (Length <= (FLS_TOTAL_SIZE - offset)));
}

void Fls_Hw_MockReset(void)
{
    memset(Fls_MockImage, 0xFF, sizeof(Fls_MockImage));
    Fls_MockInitialized = FALSE;
    Fls_MockInitResult = E_OK;
    Fls_MockEraseResult = E_OK;
    Fls_MockWriteResult = E_OK;
    Fls_MockReadResult = E_OK;
    Fls_MockInitCount = 0U;
    Fls_MockEraseCount = 0U;
    Fls_MockWriteCount = 0U;
    Fls_MockReadCount = 0U;
    Fls_MockLastEraseAddress = 0U;
    Fls_MockLastEraseLength = 0U;
    Fls_MockLastWriteAddress = 0U;
    Fls_MockLastWriteLength = 0U;
}

Std_ReturnType Fls_Hw_Init(const Fls_ConfigType* ConfigPtr)
{
    (void)ConfigPtr;
    if (Fls_MockInitCount == 0U)
    {
        memset(Fls_MockImage, 0xFF, sizeof(Fls_MockImage));
    }
    Fls_MockInitCount++;
    Fls_MockInitialized = (Fls_MockInitResult == E_OK) ? TRUE : FALSE;
    return Fls_MockInitResult;
}

const Fls_Hw_CapabilitiesType* Fls_Hw_GetCapabilities(void)
{
    return &Fls_MockCapabilities;
}

Std_ReturnType Fls_Hw_Erase(Fls_AddressType Address, Fls_LengthType Length)
{
    Fls_MockEraseCount++;
    Fls_MockLastEraseAddress = Address;
    Fls_MockLastEraseLength = Length;

    if ((Fls_MockEraseResult != E_OK) || (Fls_MockRangeIsValid(Address, Length) == FALSE))
    {
        return E_NOT_OK;
    }

    memset(&Fls_MockImage[Address - FLS_BASE_ADDRESS], 0xFF, Length);
    return E_OK;
}

Std_ReturnType Fls_Hw_Write(Fls_AddressType Address, const uint8* DataPtr, Fls_LengthType Length)
{
    uint32 i;
    uint32 offset;

    Fls_MockWriteCount++;
    Fls_MockLastWriteAddress = Address;
    Fls_MockLastWriteLength = Length;

    if ((Fls_MockWriteResult != E_OK) || (DataPtr == NULL_PTR) ||
        (Fls_MockRangeIsValid(Address, Length) == FALSE))
    {
        return E_NOT_OK;
    }

    offset = Address - FLS_BASE_ADDRESS;
    for (i = 0U; i < Length; i++)
    {
        Fls_MockImage[offset + i] &= DataPtr[i];
    }
    return E_OK;
}

Std_ReturnType Fls_Hw_Read(Fls_AddressType Address, uint8* DataPtr, Fls_LengthType Length)
{
    Fls_MockReadCount++;

    if ((Fls_MockReadResult != E_OK) || (DataPtr == NULL_PTR) ||
        (Fls_MockRangeIsValid(Address, Length) == FALSE))
    {
        return E_NOT_OK;
    }

    memcpy(DataPtr, &Fls_MockImage[Address - FLS_BASE_ADDRESS], Length);
    return E_OK;
}

void Fls_Hw_MockSetInitResult(Std_ReturnType Result)
{
    Fls_MockInitResult = Result;
}

void Fls_Hw_MockSetEraseResult(Std_ReturnType Result)
{
    Fls_MockEraseResult = Result;
}

void Fls_Hw_MockSetWriteResult(Std_ReturnType Result)
{
    Fls_MockWriteResult = Result;
}

void Fls_Hw_MockSetReadResult(Std_ReturnType Result)
{
    Fls_MockReadResult = Result;
}

uint32 Fls_Hw_MockGetInitCount(void)
{
    return Fls_MockInitCount;
}

uint32 Fls_Hw_MockGetEraseCount(void)
{
    return Fls_MockEraseCount;
}

uint32 Fls_Hw_MockGetWriteCount(void)
{
    return Fls_MockWriteCount;
}

uint32 Fls_Hw_MockGetReadCount(void)
{
    return Fls_MockReadCount;
}

Fls_AddressType Fls_Hw_MockGetLastEraseAddress(void)
{
    return Fls_MockLastEraseAddress;
}

Fls_LengthType Fls_Hw_MockGetLastEraseLength(void)
{
    return Fls_MockLastEraseLength;
}

Fls_AddressType Fls_Hw_MockGetLastWriteAddress(void)
{
    return Fls_MockLastWriteAddress;
}

Fls_LengthType Fls_Hw_MockGetLastWriteLength(void)
{
    return Fls_MockLastWriteLength;
}
