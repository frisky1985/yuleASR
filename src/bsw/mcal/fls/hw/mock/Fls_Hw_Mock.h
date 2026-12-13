/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Fls mock backend control interface
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/
#ifndef FLS_HW_MOCK_H
#define FLS_HW_MOCK_H

#include "Fls_Hw.h"

void Fls_Hw_MockReset(void);
void Fls_Hw_MockSetInitResult(Std_ReturnType Result);
void Fls_Hw_MockSetEraseResult(Std_ReturnType Result);
void Fls_Hw_MockSetWriteResult(Std_ReturnType Result);
void Fls_Hw_MockSetReadResult(Std_ReturnType Result);
uint32 Fls_Hw_MockGetInitCount(void);
uint32 Fls_Hw_MockGetEraseCount(void);
uint32 Fls_Hw_MockGetWriteCount(void);
uint32 Fls_Hw_MockGetReadCount(void);
Fls_AddressType Fls_Hw_MockGetLastEraseAddress(void);
Fls_LengthType Fls_Hw_MockGetLastEraseLength(void);
Fls_AddressType Fls_Hw_MockGetLastWriteAddress(void);
Fls_LengthType Fls_Hw_MockGetLastWriteLength(void);

#endif /* FLS_HW_MOCK_H */
