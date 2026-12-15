/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Lin mock backend control interface
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/
#ifndef LIN_HW_MOCK_H
#define LIN_HW_MOCK_H

#include "Lin_Hw.h"

/** Restores capabilities, simulated channel state and counters to defaults. */
void Lin_Hw_MockReset(void);

void Lin_Hw_MockSetCapabilities(boolean SupportsChannelInit, boolean SupportsFrameTransmission,
                                boolean SupportsWakeup, boolean SupportsSleep,
                                boolean SupportsWakeupDetection);

/** Makes the corresponding backend operation fail. */
void Lin_Hw_MockSetInitResult(Std_ReturnType Result);
void Lin_Hw_MockSetSendResult(Std_ReturnType Result);
void Lin_Hw_MockSetWakeupResult(Std_ReturnType Result);
void Lin_Hw_MockSetSleepResult(Std_ReturnType Result);
void Lin_Hw_MockSetWakeupDetectionResult(Std_ReturnType Result);

/** Simulates a bus that is stuck busy for the given channel. */
void Lin_Hw_MockSetChannelBusy(Lin_ChannelType Channel, boolean Busy);

boolean Lin_Hw_MockIsChannelInitialized(Lin_ChannelType Channel);
boolean Lin_Hw_MockIsChannelBusy(Lin_ChannelType Channel);

uint32 Lin_Hw_MockGetInitCount(void);
uint32 Lin_Hw_MockGetDeInitCount(void);
uint32 Lin_Hw_MockGetFrameCount(void);
uint32 Lin_Hw_MockGetResponseCount(void);
uint32 Lin_Hw_MockGetDisableResponseCount(void);
uint32 Lin_Hw_MockGetWakeupCount(void);
uint32 Lin_Hw_MockGetSleepCount(void);
uint32 Lin_Hw_MockGetCheckWakeupCount(void);

Lin_ChannelType Lin_Hw_MockGetLastChannel(void);
uint8 Lin_Hw_MockGetLastPid(void);
uint8 Lin_Hw_MockGetLastLength(void);

#endif /* LIN_HW_MOCK_H */
