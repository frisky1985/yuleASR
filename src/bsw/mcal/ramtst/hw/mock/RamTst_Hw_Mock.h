/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : RamTst mock backend control interface
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/
#ifndef RAMTST_HW_MOCK_H
#define RAMTST_HW_MOCK_H

#include "RamTst_Hw.h"

/** Restores capabilities, the simulated store and all counters to defaults. */
void RamTst_Hw_MockReset(void);

void RamTst_Hw_MockSetCapabilities(boolean SupportsMemoryAccess);
void RamTst_Hw_MockSetInitResult(Std_ReturnType Result);

/** Defines the simulated region (base address and word count). */
void RamTst_Hw_MockSetRegion(uint32 BaseAddress, uint32 SizeWords);

/** Makes every subsequent access fail, like an unreachable RAM window. */
void RamTst_Hw_MockSetReadFailure(boolean Enabled);
void RamTst_Hw_MockSetWriteFailure(boolean Enabled);

/** Writes the simulated store without counting an access or failing. */
void RamTst_Hw_MockWriteDirect(uint32 Address, uint32 Value);
uint32 RamTst_Hw_MockReadDirect(uint32 Address);

uint32 RamTst_Hw_MockGetReadCount(void);
uint32 RamTst_Hw_MockGetWriteCount(void);

#endif /* RAMTST_HW_MOCK_H */
