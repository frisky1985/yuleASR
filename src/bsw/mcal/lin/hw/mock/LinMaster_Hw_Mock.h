/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : LinMaster mock backend control interface
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/
#ifndef LINMASTER_HW_MOCK_H
#define LINMASTER_HW_MOCK_H

#include "LinMaster_Hw.h"

/** Restores capabilities, simulated port state and counters to defaults. */
void LinMaster_Hw_MockReset(void);

void LinMaster_Hw_MockSetCapabilities(boolean SupportsUartInit, boolean SupportsByteTransmission,
                                      boolean SupportsBreakGeneration,
                                      boolean SupportsInterruptControl,
                                      boolean SupportsBusStateMonitoring);

/** Makes the corresponding backend operation fail. */
void LinMaster_Hw_MockSetInitResult(Std_ReturnType Result);
void LinMaster_Hw_MockSetSendResult(Std_ReturnType Result);
void LinMaster_Hw_MockSetBreakResult(Std_ReturnType Result);

uint16 LinMaster_Hw_MockGetBaudRate(void);

uint32 LinMaster_Hw_MockGetInitCount(void);
uint32 LinMaster_Hw_MockGetByteCount(void);
uint32 LinMaster_Hw_MockGetBreakCount(void);
uint32 LinMaster_Hw_MockGetRxEnableCount(void);
uint32 LinMaster_Hw_MockGetRxDisableCount(void);
uint32 LinMaster_Hw_MockGetTxEnableCount(void);
uint32 LinMaster_Hw_MockGetTxDisableCount(void);

uint8 LinMaster_Hw_MockGetLastByte(void);

#endif /* LINMASTER_HW_MOCK_H */
