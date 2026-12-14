/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Mcu mock backend control interface
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/
#ifndef MCU_HW_MOCK_H
#define MCU_HW_MOCK_H

#include "Mcu_Hw.h"

void Mcu_Hw_MockReset(void);

void Mcu_Hw_MockSetCapabilities(boolean SupportsClock, boolean SupportsMode, boolean SupportsRam);
void Mcu_Hw_MockSetInitResult(Std_ReturnType Result);
void Mcu_Hw_MockSetClockResult(Std_ReturnType Result);
void Mcu_Hw_MockSetDistributeResult(Std_ReturnType Result);
void Mcu_Hw_MockSetPllStatus(Mcu_PllStatusType Status);
void Mcu_Hw_MockSetModeResult(Std_ReturnType Result);
void Mcu_Hw_MockSetResetReason(Mcu_ResetType Reason);
void Mcu_Hw_MockSetResetRawValue(Mcu_RawResetType RawValue);
void Mcu_Hw_MockSetResetResult(Std_ReturnType Result);
void Mcu_Hw_MockSetRamInitResult(Std_ReturnType Result);

uint32 Mcu_Hw_MockGetInitCount(void);
uint32 Mcu_Hw_MockGetClockCount(void);
uint32 Mcu_Hw_MockGetDistributeCount(void);
uint32 Mcu_Hw_MockGetModeCount(void);
uint32 Mcu_Hw_MockGetResetCount(void);
uint32 Mcu_Hw_MockGetRamInitCount(void);
uint32 Mcu_Hw_MockGetLastArmDiv(void);
Mcu_ModeType Mcu_Hw_MockGetLastMode(void);
uint32 Mcu_Hw_MockGetLastRamBaseAddr(void);
uint32 Mcu_Hw_MockGetLastRamSize(void);

#endif /* MCU_HW_MOCK_H */
