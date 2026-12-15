/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Eth mock backend control interface
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/
#ifndef ETH_HW_MOCK_H
#define ETH_HW_MOCK_H

#include "Eth_Hw.h"

/** Restores capabilities, simulated controller state, MII registers and counters. */
void Eth_Hw_MockReset(void);

void Eth_Hw_MockSetCapabilities(boolean SupportsControllerInit, boolean SupportsModeControl,
                                boolean SupportsMiiAccess, boolean SupportsTransmit);

/** Makes the corresponding backend operation fail on the next call. */
void Eth_Hw_MockSetInitResult(Std_ReturnType Result);
void Eth_Hw_MockSetModeResult(Std_ReturnType Result);
void Eth_Hw_MockSetMiiResult(Std_ReturnType Result);
void Eth_Hw_MockSetTransmitResult(Std_ReturnType Result);

/** Preloads a simulated MII register value. */
void Eth_Hw_MockSetMiiRegister(Eth_ControllerType CtrlIdx, Eth_RegAddrType RegAddr, Eth_DataType Data);

boolean Eth_Hw_MockIsControllerInitialized(Eth_ControllerType CtrlIdx);
Eth_ModeType Eth_Hw_MockGetMode(Eth_ControllerType CtrlIdx);

uint32 Eth_Hw_MockGetInitCount(void);
uint32 Eth_Hw_MockGetDeInitCount(void);
uint32 Eth_Hw_MockGetModeCount(void);
uint32 Eth_Hw_MockGetMiiWriteCount(void);
uint32 Eth_Hw_MockGetMiiReadCount(void);
uint32 Eth_Hw_MockGetTransmitCount(void);

Eth_BufIdxType Eth_Hw_MockGetLastTransmitBufIdx(void);
uint16 Eth_Hw_MockGetLastTransmitLen(void);

#endif /* ETH_HW_MOCK_H */
