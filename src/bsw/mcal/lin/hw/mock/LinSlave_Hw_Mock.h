/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : LinSlave mock backend control interface
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/
#ifndef LINSLAVE_HW_MOCK_H
#define LINSLAVE_HW_MOCK_H

#include "LinSlave_Hw.h"

/** Restores capabilities, simulated port state and counters to defaults. */
void LinSlave_Hw_MockReset(void);

void LinSlave_Hw_MockSetCapabilities(boolean SupportsUartInit, boolean SupportsByteTransmission,
                                     boolean SupportsInterruptControl,
                                     boolean SupportsBreakDetection, boolean SupportsTimebase);

/** Makes the corresponding backend operation fail. */
void LinSlave_Hw_MockSetInitResult(Std_ReturnType Result);
void LinSlave_Hw_MockSetSendResult(Std_ReturnType Result);

uint32 LinSlave_Hw_MockGetBaudRate(void);

uint32 LinSlave_Hw_MockGetInitCount(void);
uint32 LinSlave_Hw_MockGetTxCount(void);
uint32 LinSlave_Hw_MockGetRxEnableCount(void);
uint32 LinSlave_Hw_MockGetRxDisableCount(void);
uint32 LinSlave_Hw_MockGetBreakEnableCount(void);
uint32 LinSlave_Hw_MockGetBreakDisableCount(void);
uint32 LinSlave_Hw_MockGetDelayCount(void);

uint8 LinSlave_Hw_MockGetLastByte(void);

#endif /* LINSLAVE_HW_MOCK_H */
